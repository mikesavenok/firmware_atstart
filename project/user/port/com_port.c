/*
 * com_port.c
 *
 * Драйвер одного порта RS-485: приём через DMA + прерывание IDLE, передача через DMA.
 * Про протокол (Modbus, KBus) здесь ничего не известно — только байты.
 *
 * Приём двухступенчатый: железо пишет в dma_rx_buf, а по паузе в линии (IDLE) кадр
 * копируется в rx_buf для задачи. Пока задача не вызовет ComPort_ReleaseFrame(),
 * новые кадры отбрасываются (растёт счётчик rx_dropped) — разбираемый кадр затереть нельзя.
 */

#include "port/com_port.h"
#include "wk_dma.h"
#include "task.h"   // vTaskDelay() — ожидание передачи кадра с отдачей процессора
#include <string.h> // Для memcpy

// =========================================================================
// Внутренняя функция: записать настройки линии из структуры в железо
// =========================================================================
static void com_port_apply_line_settings(S_ComPort *port)
{
    // На время смены настроек USART выключаем, чтобы кадр не «поехал»
    usart_enable(port->usart, FALSE);

    usart_init(port->usart, port->baudrate, port->data_bits, port->stop_bits);
    usart_parity_selection_config(port->usart, port->parity);

    usart_enable(port->usart, TRUE);
}

// =========================================================================
// Внутренняя функция: взведён ли хоть один флаг ошибки приёмника UART
// =========================================================================
static bool com_port_rx_error_pending(const S_ComPort *port)
{
    const uint32_t error_flags = USART_PERR_FLAG | USART_FERR_FLAG |
                                 USART_NERR_FLAG | USART_ROERR_FLAG;
    return ((port->usart->sts & error_flags) != 0u);
}

// =========================================================================
// Внутренняя функция: посчитать статистику по «настоящим» флагам ошибок
// приёмника — PERR (чётность), FERR (сбой кадра), NERR (помеха на линии).
// Вызывается по паузе в линии (IDLE) — в этот момент в STS видно, что успела
// «поймать» линия за время кадра. На работу приёма не влияет: это диагностика.
// ROERR сюда не входит, пояснение — внутри функции.
// =========================================================================
static void com_port_count_line_errors(S_ComPort *port, uint32_t sts)
{
    bool any_error = false;

    if ((sts & USART_PERR_FLAG) != 0u)
    {
        port->rx_perr++;
        any_error = true;
    }

    if ((sts & USART_FERR_FLAG) != 0u)
    {
        port->rx_ferr++;
        any_error = true;
    }

    if ((sts & USART_NERR_FLAG) != 0u)
    {
        port->rx_nerr++;
        any_error = true;
    }

    // ROERR намеренно не считаем: на AT32 при схеме «DMA + прерывание IDLE»
    // переполнение приёмника взводится штатно один раз на кадр — на границе
    // последнего байта и паузы в линии (last_rx_sts = 0xD8). Кадр при этом
    // приходит целиком (rx_len верный, CRC сходится), и счётчик только сбивал
    // бы с толку при отладке. Как признак залипания ROERR остаётся в
    // com_port_rx_error_pending(): по нему сторож ComPort_ReArm() по-прежнему
    // перевооружает приём.

    // Ни одного флага — линия чистая, счётчики не трогаем
    if (any_error == false)
    {
        return;
    }

    port->rx_errors++;
    port->last_rx_sts = sts;
}

// =========================================================================
// Внутренняя функция: сбросить IDLEF и накопленные флаги ошибок приёмника
// (PERR/FERR/NERR/ROERR) одной аппаратной последовательностью AT32.
// Без этого приём «умирает» до перезагрузки: плату перезагрузили в середине
// посылки — на входе обрывок кадра, UART ловит сбой кадра (FERR) или
// переполнение (ROERR) и больше не запрашивает DMA.
// =========================================================================
static void com_port_clear_errors(S_ComPort *port)
{
    // По документации AT32 флаги снимаются последовательностью «чтение STS,
    // затем чтение DT». Делаем её напрямую: usart_flag_clear() из BSP для
    // аппаратных флагов ошибок такой последовательности не выполняет, и попытка
    // «снять» флаг через него оставляет его взведённым (а с включённым
    // USART_ERR_INT это даёт бесконечный шторм прерываний).
    // Заодно очищается приёмный регистр с битым байтом.
    uint32_t dummy;
    dummy = port->usart->sts;
    dummy = port->usart->dt;
    (void)dummy;
}

// =========================================================================
// Внутренняя функция: заново запустить приём DMA с начала dma_rx_buf
// =========================================================================
static void com_port_rx_dma_restart(S_ComPort *port)
{
    dma_channel_enable(port->dma_rx, FALSE);
    dma_data_number_set(port->dma_rx, COM_PORT_BUF_SIZE);
    dma_channel_enable(port->dma_rx, TRUE);
}

// =========================================================================
// Внутренняя функция: отдать принятый кадр задаче (копия + «будильник»)
// =========================================================================
static void com_port_publish_frame(S_ComPort *port, uint16_t frame_len)
{
    memcpy(port->rx_buf, port->dma_rx_buf, frame_len);
    port->rx_len = frame_len;
    port->rx_frame_busy = true; // буфер занят до ComPort_ReleaseFrame()

    if (port->rx_sem == NULL)
    {
        return;
    }

    BaseType_t need_switch = pdFALSE;
    // [FreeRTOS] Нажимаем "будильник" из прерывания
    xSemaphoreGiveFromISR(port->rx_sem, &need_switch);
    // [FreeRTOS] Просим сразу переключиться на проснувшуюся задачу
    portYIELD_FROM_ISR(need_switch);
}

// =========================================================================
// 1. Инициализация порта RS-485
// =========================================================================
void ComPort_Init(S_ComPort *port, usart_type *usart,
                  dma_channel_type *dma_rx, dma_channel_type *dma_tx,
                  uint32_t dma_tx_flag)
{
    // Сохраняем переданные настройки в нашу структуру
    port->usart = usart;
    port->dma_rx = dma_rx;
    port->dma_tx = dma_tx;
    port->dma_tx_flag = dma_tx_flag;
    port->rx_len = 0;
    port->rx_frame_busy = false; // готового неразобранного кадра нет
    port->rx_dropped = 0;        // счётчик потерянных кадров начинаем с нуля
    port->rx_errors = 0;         // счётчик спасений приёма после ошибки UART
    port->rx_rearms = 0;         // счётчик перезапусков приёмника сторожевым таймером
    port->tx_timeouts = 0;       // счётчик неудачных передач кадра
    port->idle_count = 0;        // счётчик пауз в линии (живость приёма)
    port->rx_perr = 0;           // диагностика по флагам ошибок: чётность
    port->rx_ferr = 0;           // ... сбой кадра
    port->rx_nerr = 0;           // ... помеха на линии
    port->last_rx_sts = 0;       // STS последней ошибки — для разбора на стенде

    // Настройки линии по умолчанию: 115200, 8 бит, 1 стоп-бит, без чётности
    port->baudrate = COM_PORT_DEFAULT_BAUDRATE;
    port->data_bits = USART_DATA_8BITS;
    port->stop_bits = USART_STOP_1_BIT;
    port->parity = USART_PARITY_NONE;

    // [FreeRTOS] Создаем "будильник" (бинарный семафор) для задачи связи
    port->rx_sem = xSemaphoreCreateBinary();

    // Подготавливаем адреса в виде простых чисел для передачи в DMA:
    uint32_t uart_data_addr = (uint32_t)&(usart->dt);              // Адрес регистра данных UART
    uint32_t rx_buffer_addr = (uint32_t)&port->dma_rx_buf[0];      // Рабочий буфер приёма DMA

    // [Artery BSP] Выключаем канал передачи DMA при старте (его включила заглушка в main.c),
    // чтобы он включался только в момент реальной отправки ответа
    dma_channel_enable(port->dma_tx, FALSE);

    // 1. Сначала приводим железо к настройкам линии, которые записали в структуру.
    //    usart_init() внутри заново включает USART, поэтому всё, что связано со
    //    сбросом флагов и запуском DMA, делаем только после него.
    com_port_apply_line_settings(port);

    // 2. Снимаем флаги, накопленные при включении/перезагрузке (ROERR/FERR/NERR/PERR
    //    от обрывка посылки на линии): иначе UART с залипшим флагом ошибки не
    //    запрашивает DMA и приём «умирает» до следующей перезагрузки.
    com_port_clear_errors(port);

    // 3. Только теперь настраиваем и запускаем канал DMA приёма
    dma_channel_enable(port->dma_rx, FALSE);
    wk_dma_channel_config(port->dma_rx, uart_data_addr, rx_buffer_addr, COM_PORT_BUF_SIZE);
    dma_channel_enable(port->dma_rx, TRUE);

    // 4. Разрешаем блоку USART работать с DMA и ловить паузу в линии (IDLE).
    //    Прерывание по ошибкам (USART_ERR_INT) намеренно НЕ включаем: в DMA-режиме
    //    ошибка кадра не блокирует приём байтов, а сбросить её в обработчике так,
    //    чтобы прерывание не повторялось, штатными средствами BSP нельзя — получаем
    //    шторм прерываний. Ошибки и IDLE снимаются чтением STS + DT по паузе в линии,
    //    целостность кадра проверяется выше по CRC16 (modbus_rtu_slave.c).
    usart_dma_receiver_enable(port->usart, TRUE);
    usart_dma_transmitter_enable(port->usart, TRUE);
    usart_interrupt_enable(port->usart, USART_IDLE_INT, TRUE);
}

// =========================================================================
// 2. Обработчик прерывания USART: пауза в линии (IDLE) = кадр принят
// =========================================================================
void ComPort_IRQHandler(S_ComPort *port)
{
    // Нас интересует только пауза в линии. Любое другое прерывание от этого
    // USART (например, ошибка кадра, помеха или переполнение приёмника) не
    // трогаем: байты в DMA-режиме продолжают идти, а флаги ошибок снимет
    // последовательность STS + DT при обработке очередного IDLE.
    if (usart_flag_get(port->usart, USART_IDLEF_FLAG) == RESET)
    {
        return;
    }

    // [Artery BSP] Останавливаем DMA приёма ДО чтения STS + DT: иначе байт,
    // пришедший в линию ровно в этот момент, DMA ещё положит в dma_rx_buf,
    // а счётчик канала мы сразу выключим и пересчитаем — длина кадра «поедет».
    dma_channel_enable(port->dma_rx, FALSE);

    // Диагностика: к моменту паузы в STS могут висеть флаги ошибок приёмника,
    // значит кадр шёл по «грязной» линии (обрыв, наводка, рестарт Master).
    // Считаем их по отдельным флагам — так видно, что именно портит линию,
    // а не просто «растёт счётчик ошибок». На приём это не влияет.
    port->idle_count++;
    com_port_count_line_errors(port, port->usart->sts);

    // По инструкции на AT32 IDLEF (а вместе с ним PERR/FERR/NERR/ROERR)
    // сбрасывается чтением STS, затем чтением DT.
    com_port_clear_errors(port);

    // Узнаем, сколько свободных ячеек осталось в рабочем буфере DMA из 256
    uint16_t free_bytes = dma_data_number_get(port->dma_rx);
    uint16_t frame_len = (free_bytes <= COM_PORT_BUF_SIZE)
                             ? (uint16_t)(COM_PORT_BUF_SIZE - free_bytes)
                             : 0;

    // Пауза без единого байта (помеха/шум на линии) — просто запускаем приём заново
    if (frame_len == 0)
    {
        com_port_rx_dma_restart(port);
        return;
    }

    // Предыдущий кадр ещё не разобран — новый осознанно теряем.
    // Для Modbus RTU Slave это нормально: Master ждёт ответа и повторит запрос.
    if (port->rx_frame_busy)
    {
        port->rx_dropped++;
        com_port_rx_dma_restart(port);
        return;
    }

    // Кадр копируем в отдельный буфер задачи и будим задачу. Копию делаем до
    // перезапуска DMA: так железо не затрёт принятые байты, пока задача их разбирает.
    com_port_publish_frame(port, frame_len);

    // [Artery BSP] Возвращаем счётчик на 256 и снова запускаем приём для следующего пакета
    com_port_rx_dma_restart(port);
}

// =========================================================================
// 2а. Задача сообщает, что кадр разобран и буфер rx_buf свободен
// =========================================================================
void ComPort_ReleaseFrame(S_ComPort *port)
{
    if (port != NULL)
    {
        port->rx_frame_busy = false;
    }
}

// =========================================================================
// 2б. Сторож приёма: снять «залипание» USART и заново запустить приём
// =========================================================================
bool ComPort_ReArm(S_ComPort *port)
{
    if (port == NULL || port->usart == NULL || port->dma_rx == NULL)
    {
        return false;
    }

    // Признаки залипания: в STS висят флаги ошибок UART (PERR/FERR/NERR/ROERR)
    // или принятый байт лежит в DT, а DMA его не забирает (RDBF). В обоих
    // случаях штатное прерывание IDLE может уже не сработать — тогда порт
    // «умирает» до перезагрузки платы, если его не перевооружить из задачи.
    bool error_pending = com_port_rx_error_pending(port);
    bool byte_stuck = (usart_flag_get(port->usart, USART_RDBF_FLAG) == SET);

    if (error_pending == false && byte_stuck == false)
    {
        return false; // приёмник в порядке — не мешаем идущему кадру
    }

    // Сначала останавливаем DMA: пока канал работает, чтение DT может отобрать
    // у него байт, и счётчик буфера «поедет».
    dma_channel_enable(port->dma_rx, FALSE);

    // Чтение STS + DT снимает и флаги ошибок, и RDBF
    com_port_clear_errors(port);
    port->rx_rearms++;

    // Возвращаем счётчик на 256 и снова включаем приём с начала буфера
    com_port_rx_dma_restart(port);
    return true;
}

// =========================================================================
// 3. Отправка пакета через DMA
// =========================================================================
void ComPort_Send(S_ComPort *port, const uint8_t *data, uint16_t len)
{
    if (len == 0 || len > COM_PORT_BUF_SIZE) {
        return;
    }

    // 1. Выключаем канал передачи DMA перед настройкой
    dma_channel_enable(port->dma_tx, FALSE);

    // 2. Сбрасываем старый флаг «передача DMA закончена»
    dma_flag_clear(port->dma_tx_flag);

    // 3. Копируем ответ в выходной буфер tx_buf
    memcpy(port->tx_buf, data, len);

    // 4. Настраиваем адреса и количество байт для отправки
    uint32_t uart_data_addr = (uint32_t)&(port->usart->dt);
    uint32_t tx_buffer_addr = (uint32_t)&port->tx_buf[0];
    wk_dma_channel_config(port->dma_tx, uart_data_addr, tx_buffer_addr, len);

    // 5. Запускаем отправку DMA
    dma_channel_enable(port->dma_tx, TRUE);

    // 6. Ждём окончания пересылки всех байтов из памяти в UART, но не бесконечно:
    //    если канал передачи почему-то не отработал, задача связи не должна
    //    встать навсегда — иначе Modbus RTU «умирает» до перезагрузки платы.
    uint32_t waited_ms = 0;
    while (dma_flag_get(port->dma_tx_flag) == RESET && waited_ms < COM_PORT_TX_TIMEOUT_MS)
    {
        vTaskDelay(pdMS_TO_TICKS(1)); // отдаём процессор другим задачам
        waited_ms++;
    }

    if (dma_flag_get(port->dma_tx_flag) == RESET)
    {
        port->tx_timeouts++; // кадр не ушёл — считаем потерю
    }

    dma_flag_clear(port->dma_tx_flag);

    // Ждать флаг TDC (конец передачи в линии) здесь не требуется: направление
    // DE/RE держит само железо — в wk_usart.c у USART1..3 включён RS-485 режим
    // (rs485en, DE = PA12 / PD4 / PB14), и он снимает DE только после последнего
    // стоп-бита. Если DE когда-нибудь станет обычным GPIO, то перед его снятием
    // придётся дождаться USART_TDC_FLAG.
}

// =========================================================================
// 4. Смена настроек линии на ходу (задел под сервисную утилиту)
// =========================================================================
bool ComPort_SetBaudRate(S_ComPort *port, uint32_t baudrate)
{
    if (port == NULL || port->usart == NULL || baudrate == 0) {
        return false;
    }

    port->baudrate = baudrate;          // запоминаем новую скорость
    com_port_apply_line_settings(port); // и пишем её в железо

    // Перевключение USART могло оставить «мусорный» байт и флаги ошибок —
    // снимаем их, чтобы приём не встал на первой же помехе в новой скорости.
    com_port_clear_errors(port);
    return true;
}

bool ComPort_SetParity(S_ComPort *port, usart_parity_selection_type parity)
{
    if (port == NULL || port->usart == NULL) {
        return false;
    }

    port->parity = parity;              // запоминаем новую чётность
    com_port_apply_line_settings(port); // и пишем её в железо

    // Та же причина: после перевключения USART чистим флаги ошибок и DT.
    com_port_clear_errors(port);
    return true;
}
