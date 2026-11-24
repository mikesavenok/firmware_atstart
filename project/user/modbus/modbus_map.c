/*
 * modbus_map.c
 *
 * Перенос данных между таблицей Modbus и переменными алгоритма PLS_PRG1.
 * Транспорта и протокола здесь нет: только копирование под мьютексом таблицы
 * (её же читают задачи RTU и TCP, поэтому общий доступ обязателен).
 *
 * Шина iobus в карту не входит — алгоритм сам решает, какие из его переменных
 * должны быть видны снаружи.
 */

#include "modbus/modbus_map.h"
#include <stddef.h> // Для offsetof
#include <string.h> // Для memset/memcpy

/* Тестовое число в последнем регистре holding: по нему сразу видно, что
   связь с SCADA есть. Адрес не зависит от числа переменных в списках —
   они растут от 0, а служебные значения лежат в конце сегмента. */
#define MODBUS_MAP_TEST_VALUE 1234u
#define MODBUS_MAP_TEST_ADDR  (MODBUS_HOLDING_REGISTERS_COUNT - 1u)

// =========================================================================
// Инициализация
// =========================================================================
void ModbusMap_Init(S_ModbusMap *map, S_ModbusSlaveTable *table)
{
    if (map == NULL || table == NULL)
    {
        return;
    }

    // Обнуляем состояние карты: переменные in_*/out_* и счётчики
    memset(map, 0, sizeof(*map));

    // Данные живут в общей таблице, карта работает с её массивами напрямую
    // (memcpy в Apply/Publish), отдельной копии нет
    map->table = table;

    table->holding_registers[MODBUS_MAP_TEST_ADDR] = MODBUS_MAP_TEST_VALUE;
}

// =========================================================================
// SCADA -> алгоритм
// =========================================================================
void ModbusMap_Apply(S_ModbusMap *map)
{
    S_ModbusHoldingFields holding;
    S_ModbusCoilFields coils;

    if (map == NULL || map->table == NULL)
    {
        return;
    }

    if (ModbusTable_Lock(map->table) == false)
    {
        return;
    }

    // Копируем только начало сегментов: столько байт, сколько занимают поля.
    // Дальше работаем с локальными копиями — мьютекс держим минимальное время.
    memcpy(&holding, map->table->holding_registers, sizeof(holding));
    memcpy(&coils, map->table->coils, sizeof(coils));

    ModbusTable_Unlock(map->table);

    // Уставки и команды: holding_registers с адреса 0 -> in_*
#define MODBUS_APPLY_REAL(type, name, desc) map->in_##name = holding.real_regs.name;
    MODBUS_HOLDING_REAL_LIST(MODBUS_APPLY_REAL)
#undef MODBUS_APPLY_REAL
#define MODBUS_APPLY_INT(type, name, desc) map->in_##name = holding.int_regs.name;
    MODBUS_HOLDING_INT_LIST(MODBUS_APPLY_INT)
#undef MODBUS_APPLY_INT

    // Битовые команды: coils с адреса 0. Уровни, а не импульсы: сбрасывает
    // их сама SCADA (или алгоритм — когда отработает команду)
#define MODBUS_APPLY_BIT(type, name, desc) map->in_##name = (coils.name != 0u);
    MODBUS_COIL_LIST(MODBUS_APPLY_BIT)
#undef MODBUS_APPLY_BIT

    // Сброс счётчика циклов по команде от SCADA — так видно, что запись
    // действительно доходит (и что мьютекс не заперт)
    if (map->in_reset_request)
    {
        map->cycle_count = 0u;
    }

    map->apply_count++;
}

// =========================================================================
// Алгоритм -> SCADA
// =========================================================================
void ModbusMap_Publish(S_ModbusMap *map)
{
    /* input инициализируем нулём: у структуры 2 байта выравнивающего паддинга
       (14 -> 16), иначе в запасной регистр 7 уедет мусор со стека */
    S_ModbusInputFields input = {0};
    S_ModbusContactFields contacts;

    if (map == NULL || map->table == NULL)
    {
        return;
    }

    // Счётчик циклов растёт — по нему в SCADA видно, что ПЛК жив и карта
    // публикуется, даже пока алгоритм не написан
    map->cycle_count++;
    map->out_cycle_count = (uint16_t)(map->cycle_count & 0xFFFFu);

    // Результаты алгоритма: out_* -> input_registers (FC04) с адреса 0
#define MODBUS_PUBLISH_REAL(type, name, desc) input.real_regs.name = map->out_##name;
    MODBUS_INPUT_REAL_LIST(MODBUS_PUBLISH_REAL)
#undef MODBUS_PUBLISH_REAL
#define MODBUS_PUBLISH_INT(type, name, desc) input.int_regs.name = map->out_##name;
    MODBUS_INPUT_INT_LIST(MODBUS_PUBLISH_INT)
#undef MODBUS_PUBLISH_INT

    // Битовые статусы алгоритма: out_* -> discrete_inputs (FC02) с адреса 0
#define MODBUS_PUBLISH_BIT(type, name, desc) contacts.name = map->out_##name ? 1u : 0u;
    MODBUS_CONTACT_LIST(MODBUS_PUBLISH_BIT)
#undef MODBUS_PUBLISH_BIT

    if (ModbusTable_Lock(map->table) == false)
    {
        return;
    }

    // Копируем только поля сегментов; хвост сегмента остаётся запасом
    memcpy(map->table->input_registers, &input, sizeof(input));
    memcpy(map->table->discrete_inputs, &contacts, sizeof(contacts));

    ModbusTable_Unlock(map->table);
}

// =========================================================================
// Дескрипторы переменных: таблица для документации и devdesc
// =========================================================================

/* Адрес считает компилятор: offsetof внутри блока + смещение блока в сегменте,
   делённое на размер регистра. Поэтому список переменных и карта адресов
   физически не могут разойтись — они строятся из одного X-списка. */

static const S_ModbusFieldDesc s_holding_real[] = {
#define MODBUS_DESC_HOLDING_REAL(type, name, desc) \
    { #name, desc, (uint16_t)(offsetof(S_ModbusHoldingReal, name) / 2u), 2u },
    MODBUS_HOLDING_REAL_LIST(MODBUS_DESC_HOLDING_REAL)
#undef MODBUS_DESC_HOLDING_REAL
};

static const S_ModbusFieldDesc s_holding_int[] = {
#define MODBUS_DESC_HOLDING_INT(type, name, desc)                              \
    { #name, desc,                                                             \
      (uint16_t)((sizeof(S_ModbusHoldingReal) + offsetof(S_ModbusHoldingInt, name)) / 2u), 1u },
    MODBUS_HOLDING_INT_LIST(MODBUS_DESC_HOLDING_INT)
#undef MODBUS_DESC_HOLDING_INT
};

static const S_ModbusFieldDesc s_input_real[] = {
#define MODBUS_DESC_INPUT_REAL(type, name, desc) \
    { #name, desc, (uint16_t)(offsetof(S_ModbusInputReal, name) / 2u), 2u },
    MODBUS_INPUT_REAL_LIST(MODBUS_DESC_INPUT_REAL)
#undef MODBUS_DESC_INPUT_REAL
};

static const S_ModbusFieldDesc s_input_int[] = {
#define MODBUS_DESC_INPUT_INT(type, name, desc)                                \
    { #name, desc,                                                             \
      (uint16_t)((sizeof(S_ModbusInputReal) + offsetof(S_ModbusInputInt, name)) / 2u), 1u },
    MODBUS_INPUT_INT_LIST(MODBUS_DESC_INPUT_INT)
#undef MODBUS_DESC_INPUT_INT
};

/* Биты: адрес = номер бита (не байта), поэтому смещение берём как есть. */
static const S_ModbusFieldDesc s_coils[] = {
#define MODBUS_DESC_COIL(type, name, desc) \
    { #name, desc, (uint16_t)offsetof(S_ModbusCoilFields, name), 1u },
    MODBUS_COIL_LIST(MODBUS_DESC_COIL)
#undef MODBUS_DESC_COIL
};

static const S_ModbusFieldDesc s_contacts[] = {
#define MODBUS_DESC_CONTACT(type, name, desc) \
    { #name, desc, (uint16_t)offsetof(S_ModbusContactFields, name), 1u },
    MODBUS_CONTACT_LIST(MODBUS_DESC_CONTACT)
#undef MODBUS_DESC_CONTACT
};

#define MODBUS_COUNT_OF(array) ((uint16_t)(sizeof(array) / sizeof((array)[0])))

const S_ModbusFieldDesc *ModbusMap_GetFields(E_ModbusMapSegment segment, uint16_t *count)
{
    static const S_ModbusFieldDesc *const lists[MODBUS_MAP_SEGMENTS_COUNT] = {
        s_holding_real,
        s_holding_int,
        s_input_real,
        s_input_int,
        s_coils,
        s_contacts,
    };
    static const uint16_t sizes[MODBUS_MAP_SEGMENTS_COUNT] = {
        MODBUS_COUNT_OF(s_holding_real),
        MODBUS_COUNT_OF(s_holding_int),
        MODBUS_COUNT_OF(s_input_real),
        MODBUS_COUNT_OF(s_input_int),
        MODBUS_COUNT_OF(s_coils),
        MODBUS_COUNT_OF(s_contacts),
    };

    // Номер сегмента проверяем до индексации: массив не должен выйти за границы
    if ((uint32_t)segment >= (uint32_t)MODBUS_MAP_SEGMENTS_COUNT)
    {
        if (count != NULL)
        {
            *count = 0u;
        }

        return NULL;
    }

    if (count != NULL)
    {
        *count = sizes[segment];
    }

    return lists[segment];
}
