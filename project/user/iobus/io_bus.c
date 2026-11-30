/*
 * io_bus.c
 *
 * Внутренняя шина ввода-вывода (iobus): образ процесса в слотах.
 *
 *   slot[0]     — бортовые каналы платы, за них отвечает io_board.c;
 *   slot[1..15] — модули расширения на RS-485 (драйвер шины — следующий этап).
 *
 * Файл намеренно ничего не знает про Modbus: шина наружу не выходит.
 */

#include "iobus/io_bus.h"
#include "iobus/io_board.h"
#include <string.h> // Для memset

// =========================================================================
// Вспомогательные функции
// =========================================================================

/* Проверка, что число каналов помещается в карточку слота. */
static bool io_bus_counts_valid(uint8_t di_count, uint8_t do_count, uint8_t ai_count,
                                uint8_t ao_count)
{
    if (di_count > KIOS_CHANNELS_MAX || do_count > KIOS_CHANNELS_MAX)
    {
        return false;
    }

    return (ai_count <= KIOS_CHANNELS_MAX) && (ao_count <= KIOS_CHANNELS_MAX);
}

/* Сколько слотов реально на связи: бортовой + найденные модули расширения.
   По этой цифре алгоритм видит пропажу модуля: out_online_count < count + 1. */
static uint8_t io_bus_count_online(const S_IoBus *bus)
{
    uint8_t online = bus->slots[KIOS_SLOT_BASE].is_online ? 1u : 0u;

    for (uint8_t i = 1u; i <= bus->count && i < KIOS_SLOTS_MAX; i++)
    {
        if (bus->slots[i].is_online)
        {
            online++;
        }
    }

    return online;
}

// =========================================================================
// Инициализация: порт + пустые слоты
// =========================================================================
void IoBus_Init(S_IoBus *bus, S_ComPort *port)
{
    if (bus == NULL)
    {
        return;
    }

    bus->port = port;
    bus->count = 0;
    bus->out_online_count = 0;

    /* создаём сам мьютекс */
    if (bus->mutex == NULL)
    {
        bus->mutex = xSemaphoreCreateMutex();
    }

    // Обнуляем все слоты: модулей на шине пока нет.
    // memset обнуляет и is_online (false), и module_type (KIOS_MODULE_TYPE_UNKNOWN),
    // поэтому отдельный цикл по слотам не нужен.
    memset(bus->slots, 0, sizeof(bus->slots));

    // Слот 0 — бортовые каналы платы: он «на связи» всегда, каналы задаёт
    // IoBus_ConfigureBase() (у платы без бортовых IO их будет 0)
    bus->slots[KIOS_SLOT_BASE].is_base = true;
    bus->slots[KIOS_SLOT_BASE].is_online = true;
    bus->slots[KIOS_SLOT_BASE].module_type = KIOS_MODULE_TYPE_BASE_PLC;
    bus->slots[KIOS_SLOT_BASE].address = 0u;
    (void)strncpy(bus->slots[KIOS_SLOT_BASE].name, "BASE-PLC", KIOS_NAME_MAX - 1);
}

/* Захват мьютекса шины ввода-вывода */
bool IoBus_Lock(S_IoBus *bus)
{
    if (bus == NULL || bus->mutex == NULL)
    {
        return false;
    }

    return (xSemaphoreTake(bus->mutex, portMAX_DELAY) == pdTRUE);
}

/* Освобождение мьютекса шины ввода-вывода */
void IoBus_Unlock(S_IoBus *bus)
{
    if (bus == NULL || bus->mutex == NULL)
    {
        return;
    }

    xSemaphoreGive(bus->mutex);
}

// =========================================================================
// Конфигурация бортовых каналов (исполнение платы с IO и без IO)
// =========================================================================
bool IoBus_ConfigureBase(S_IoBus *bus, uint8_t di_count, uint8_t do_count, uint8_t ai_count,
                         uint8_t ao_count)
{
    if (bus == NULL || !io_bus_counts_valid(di_count, do_count, ai_count, ao_count))
    {
        return false;
    }

    S_IoSlot *base = &bus->slots[KIOS_SLOT_BASE];

    base->in_di_count = di_count;
    base->out_do_count = do_count;
    base->in_ai_count = ai_count;
    base->out_ao_count = ao_count;

    // Старые значения каналов не должны «вылезти» в новом наборе
    memset(base->in_di, 0, sizeof(base->in_di));
    memset(base->in_ai, 0, sizeof(base->in_ai));
    memset(base->out_do, 0, sizeof(base->out_do));
    memset(base->out_ao, 0, sizeof(base->out_ao));

    return true;
}

// =========================================================================
// Опрос шины (каркас)
// =========================================================================
uint8_t IoBus_Scan(S_IoBus *bus)
{
    if (bus == NULL || bus->port == NULL)
    {
        return 0;
    }

    /*--- ЗАГОТОВКА ЭТАПА «Модули расширения» ------------------------------
      Здесь будет:
        1) опросить адреса ПОСЛЕДОВАТЕЛЬНО: 1, 2, ... KIOS_SLOTS_EXT_MAX —
           отправить запрос «кто здесь?» с очередным адресом и подождать ответ.
           Широковещательный вариант («отвечают все») на RS-485 невозможен:
           линия полудуплексная, модули начнут передавать одновременно, сигналы
           в линии сложатся и приёмник получит кашу, на которой не сойдётся CRC.
           Аппаратную линию выбора или токен-кольцо тоже не закладываем: у шины
           всего две линии A/B, отдельных проводов адресации нет;
        2) в ответе приходит паспорт модуля (тип, адрес, версия,
           количество каналов di/do/ai/ao);
        3) разложить найденные модули по слотам bus->slots[], запомнить адрес
           и тип, поставить is_online = true, bus->count = число найденных;
        4) молчание на адресе — нормальный результат, а не ошибка: таймаут
           на адрес делать коротким (10-20 мс), иначе полное сканирование
           15 адресов растянется на секунды и задержит старт ПЛК;
        5) имена и уставки каналов брать из XML-описания конфигурации.
      Пока функция ничего не опрашивает и возвращает 0 найденных модулей. */

    bus->count = 0;
    return bus->count;
}

// =========================================================================
// Циклический обмен: отдать выходы, забрать входы (каркас)
// =========================================================================
bool IoBus_Poll(S_IoBus *bus)
{
    if (bus == NULL || bus->port == NULL)
    {
        return false;
    }

    /*--- ЗАГОТОВКА ЭТАПА «Модули расширения» ------------------------------
      Здесь будет, для каждого занятого слота bus->slots[1..count]:
        1) собрать ОДИН кадр «записать выходы + прочитать входы» (аналог
           Modbus-функции 0x17 в протоколе KBus): out_do и out_ao уходят
           в модуль, in_di и in_ai приходят обратно. Один обмен на модуль вместо
           двух запросов — короче цикл ПЛК;
        2) отправить через ComPort_Send() (он сам ждёт окончания DMA),
           затем дождаться ответа: xSemaphoreTake(bus->port->rx_sem, таймаут);
        3) разобрать ответ в bus->slots[i].in_di / .in_ai, поставить is_online = true;
        4) по таймауту: is_online = false, comm_errors++; значения входов
           не трогаем — что делать с устаревшими данными, решает задача
           алгоритма, глядя на is_online (обнулять in_di внутри шины нельзя:
           пропадёт диагностика «последнее известное состояние»);
        5) ComPort_ReleaseFrame() сразу после разбора ответа, иначе следующий
           кадр уйдёт в rx_dropped (см. com_port.c).
      Возвращает true, только если ответили все модули из 1..count.
      Пока функция ничего не отправляет и возвращает false. */

    return false;
}

// =========================================================================
// Образ процесса: входы
// =========================================================================
void IoBus_UpdateInputs(S_IoBus *bus)
{
    if (bus == NULL)
    {
        return;
    }

    // 1. Бортовые каналы: читаем под мьютексом (занимает микросекунды)
    if (IoBus_Lock(bus))
    {
        IoBoard_ReadInputs(&bus->slots[KIOS_SLOT_BASE]);
        bus->out_online_count = io_bus_count_online(bus);
        IoBus_Unlock(bus); // <-- освобождаем мьютекс здесь
    }

    // 2. Модули расширения: опрос по RS-485 идёт БЕЗ мьютекса, чтобы ожидание
    //    ответа не тормозило codesys_task (внутри Poll мьютекс закроется только
    //    на момент копирования готовых данных в слот)
    if (bus->count > 0u)
    {
        (void)IoBus_Poll(bus);

        if (IoBus_Lock(bus))
        {
            bus->out_online_count = io_bus_count_online(bus);
            IoBus_Unlock(bus); // <-- и освобождаем здесь
        }
    }
}

// =========================================================================
// Образ процесса: выходы
// =========================================================================
void IoBus_WriteOutputs(S_IoBus *bus)
{
    if (bus == NULL)
    {
        return;
    }

    // Проверяем свободен ли мьютекс
    if (!IoBus_Lock(bus))
    {
        return;
    }

    // Бортовые каналы: out_do / out_ao -> пины платы (PD12, PG2..PG8, ЦАП PA4)
    IoBoard_WriteOutputs(&bus->slots[KIOS_SLOT_BASE]);

    // Слоты 1..15: отдельной отправки нет. Выходы уходят в шину кадром
    // «выходы + входы» в начале СЛЕДУЮЩЕГО цикла (IoBus_UpdateInputs):
    // RS-485 полудуплексная, один кадр на модуль дешевле двух. Задержка —
    // один цикл ПЛК (10 мс), для дискретных модулей это меньше времени
    // срабатывания выходного каскада.

    // Освобождаем мьютекс
    IoBus_Unlock(bus);
}
