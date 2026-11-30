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
// SCADA -> алгоритм (забираем только то, что изменилось с прошлого цикла)
// =========================================================================
void ModbusMap_ReadFromTable(S_ModbusMap *map)
{
    S_ModbusHolding holding;
    S_ModbusCoil coils;

    if (map == NULL || map->table == NULL)
    {
        return;
    }

    if (ModbusTable_Lock(map->table) == false) /* Захватываем мьютекс таблицы */
    {
        return;
    }

    /* Копируем сегменты FC03 и FC01 в локальные буферы и сразу отпускаем мьютекс */
    memcpy(&holding, map->table->holding_registers, sizeof(holding));
    memcpy(&coils, map->table->coils, sizeof(coils));

    ModbusTable_Unlock(map->table); /* Освобождаем мьютекс таблицы */

    /* Уставки REAL (FC03): обновляем переменную, только если регистр изменился в сети */
#define MODBUS_APPLY_REAL(type, name, desc) \
    if (memcmp(&holding.real_regs.name, &map->prev_holding.real_regs.name, sizeof(type)) != 0) { \
        map->fc03_##name = holding.real_regs.name; \
    }
    MODBUS_HOLDING_REAL_LIST(MODBUS_APPLY_REAL)
#undef MODBUS_APPLY_REAL

    /* Уставки INT (FC03): обновляем переменную, только если регистр изменился в сети */
#define MODBUS_APPLY_INT(type, name, desc) \
    if (holding.int_regs.name != map->prev_holding.int_regs.name) { \
        map->fc03_##name = holding.int_regs.name; \
    }
    MODBUS_HOLDING_INT_LIST(MODBUS_APPLY_INT)
#undef MODBUS_APPLY_INT

    /* Команды Coils (FC01): обновляем переменную, только если бит изменился в сети */
#define MODBUS_APPLY_BIT(type, name, desc) \
    if (coils.name != map->prev_coils.name) { \
        map->fc01_##name = (coils.name != 0u); \
    }
    MODBUS_COIL_LIST(MODBUS_APPLY_BIT)
#undef MODBUS_APPLY_BIT

    map->apply_count++;
}

// =========================================================================
// Алгоритм -> SCADA (публикуем все 4 области и обновляем теневую копию)
// =========================================================================
void ModbusMap_WriteToTable(S_ModbusMap *map)
{
    S_ModbusHolding holding = {0};
    S_ModbusCoil    coils   = {0};
    S_ModbusInput   input   = {0};
    S_ModbusContact contacts = {0};
    S_ModbusHolding table_holding;
    S_ModbusCoil    table_coils;

    if (map == NULL || map->table == NULL)
    {
        return;
    }

    /* Счётчик циклов растёт — по нему в SCADA видно, что ПЛК жив и карта
     публикуется, даже пока алгоритм не написан */
    map->cycle_count++;
    map->fc04_cycle_count = (uint16_t)(map->cycle_count & 0xFFFFu);

    /* Собираем показания FC04 */
#define MODBUS_PUBLISH_REAL(type, name, desc) input.real_regs.name = map->fc04_##name;
    MODBUS_INPUT_REAL_LIST(MODBUS_PUBLISH_REAL)
#undef MODBUS_PUBLISH_REAL
#define MODBUS_PUBLISH_INT(type, name, desc) input.int_regs.name = map->fc04_##name;
    MODBUS_INPUT_INT_LIST(MODBUS_PUBLISH_INT)
#undef MODBUS_PUBLISH_INT

    /* Собираем статусы FC02 */
#define MODBUS_PUBLISH_BIT(type, name, desc) contacts.name = map->fc02_##name ? 1u : 0u;
    MODBUS_CONTACT_LIST(MODBUS_PUBLISH_BIT)
#undef MODBUS_PUBLISH_BIT

    if (ModbusTable_Lock(map->table) == false) /* Захватываем мьютекс таблицы */
    {
        return;
    }

    /* Что лежит в таблице сейчас: сюда могли попасть записи от SCADA за время цикла */
    memcpy(&table_holding, map->table->holding_registers, sizeof(table_holding));
    memcpy(&table_coils, map->table->coils, sizeof(table_coils));

    /* FC03 REAL: поле изменено в сети — забираем его в карту, а не затираем */
#define MODBUS_MERGE_HOLDING_REAL(type, name, desc)                                            \
    if (memcmp(&table_holding.real_regs.name, &map->prev_holding.real_regs.name, sizeof(type)) != 0) { \
        map->fc03_##name      = table_holding.real_regs.name;                                   \
        holding.real_regs.name = table_holding.real_regs.name;                                  \
    } else {                                                                                    \
        holding.real_regs.name = map->fc03_##name;                                              \
    }
    MODBUS_HOLDING_REAL_LIST(MODBUS_MERGE_HOLDING_REAL)
#undef MODBUS_MERGE_HOLDING_REAL

    /* FC03 INT: то же правило для 16-битных уставок */
#define MODBUS_MERGE_HOLDING_INT(type, name, desc)                        \
    if (table_holding.int_regs.name != map->prev_holding.int_regs.name) {  \
        map->fc03_##name     = table_holding.int_regs.name;                \
        holding.int_regs.name = table_holding.int_regs.name;               \
    } else {                                                               \
        holding.int_regs.name = map->fc03_##name;                          \
    }
    MODBUS_HOLDING_INT_LIST(MODBUS_MERGE_HOLDING_INT)
#undef MODBUS_MERGE_HOLDING_INT

    /* FC01: бит изменён в сети — команда важнее значения из карты */
#define MODBUS_MERGE_COIL(type, name, desc)              \
    if (table_coils.name != map->prev_coils.name) {      \
        map->fc01_##name = (table_coils.name != 0u);     \
        coils.name       = table_coils.name;             \
    } else {                                             \
        coils.name = map->fc01_##name ? 1u : 0u;         \
    }
    MODBUS_COIL_LIST(MODBUS_MERGE_COIL)
#undef MODBUS_MERGE_COIL

    /* Публикуем все 4 области из карты в общую таблицу Modbus */
    memcpy(map->table->holding_registers, &holding, sizeof(holding)); /* Копируем регистры FC03 */
    memcpy(map->table->coils, &coils, sizeof(coils));                 /* Копируем биты FC01 */
    memcpy(map->table->input_registers, &input, sizeof(input));       /* Копируем регистры FC04 */
    memcpy(map->table->discrete_inputs, &contacts, sizeof(contacts)); /* Копируем биты FC02 */

    ModbusTable_Unlock(map->table); /* Освобождаем мьютекс таблицы */

    /* Запоминаем опубликованные значения FC03 и FC01 в теневой копии */
    map->prev_holding = holding;
    map->prev_coils   = coils;
}

// =========================================================================
// Дескрипторы переменных: таблица для документации и devdesc
// =========================================================================

/* Адрес считает компилятор: offsetof внутри блока + смещение блока в сегменте,
   делённое на размер регистра. Поэтому список переменных и карта адресов
   физически не могут разойтись — они строятся из одного X-списка. */

static const S_ModbusRegDesc s_holding_real[] = {
#define MODBUS_DESC_HOLDING_REAL(type, name, desc) \
    { #name, desc, (uint16_t)(offsetof(S_ModbusHoldingReal, name) / 2u), 2u },
    MODBUS_HOLDING_REAL_LIST(MODBUS_DESC_HOLDING_REAL)
#undef MODBUS_DESC_HOLDING_REAL
};

static const S_ModbusRegDesc s_holding_int[] = {
#define MODBUS_DESC_HOLDING_INT(type, name, desc)                              \
    { #name, desc,                                                             \
      (uint16_t)((sizeof(S_ModbusHoldingReal) + offsetof(S_ModbusHoldingInt, name)) / 2u), 1u },
    MODBUS_HOLDING_INT_LIST(MODBUS_DESC_HOLDING_INT)
#undef MODBUS_DESC_HOLDING_INT
};

static const S_ModbusRegDesc s_input_real[] = {
#define MODBUS_DESC_INPUT_REAL(type, name, desc) \
    { #name, desc, (uint16_t)(offsetof(S_ModbusInputReal, name) / 2u), 2u },
    MODBUS_INPUT_REAL_LIST(MODBUS_DESC_INPUT_REAL)
#undef MODBUS_DESC_INPUT_REAL
};

static const S_ModbusRegDesc s_input_int[] = {
#define MODBUS_DESC_INPUT_INT(type, name, desc)                                \
    { #name, desc,                                                             \
      (uint16_t)((sizeof(S_ModbusInputReal) + offsetof(S_ModbusInputInt, name)) / 2u), 1u },
    MODBUS_INPUT_INT_LIST(MODBUS_DESC_INPUT_INT)
#undef MODBUS_DESC_INPUT_INT
};

/* Биты: адрес = номер бита (не байта), поэтому смещение берём как есть. */
static const S_ModbusRegDesc s_coils[] = {
#define MODBUS_DESC_COIL(type, name, desc) \
    { #name, desc, (uint16_t)offsetof(S_ModbusCoil, name), 1u },
    MODBUS_COIL_LIST(MODBUS_DESC_COIL)
#undef MODBUS_DESC_COIL
};

static const S_ModbusRegDesc s_contacts[] = {
#define MODBUS_DESC_CONTACT(type, name, desc) \
    { #name, desc, (uint16_t)offsetof(S_ModbusContact, name), 1u },
    MODBUS_CONTACT_LIST(MODBUS_DESC_CONTACT)
#undef MODBUS_DESC_CONTACT
};

#define MODBUS_COUNT_OF(array) ((uint16_t)(sizeof(array) / sizeof((array)[0])))

const S_ModbusRegDesc *ModbusMap_GetFields(E_ModbusFunction function, uint16_t *count)
{
    static const S_ModbusRegDesc *const lists[MODBUS_FUNCTION_COUNT] = {
        s_holding_real,
        s_holding_int,
        s_input_real,
        s_input_int,
        s_coils,
        s_contacts,
    };
    static const uint16_t sizes[MODBUS_FUNCTION_COUNT] = {
        MODBUS_COUNT_OF(s_holding_real),
        MODBUS_COUNT_OF(s_holding_int),
        MODBUS_COUNT_OF(s_input_real),
        MODBUS_COUNT_OF(s_input_int),
        MODBUS_COUNT_OF(s_coils),
        MODBUS_COUNT_OF(s_contacts),
    };

    // Номер сегмента проверяем до индексации: массив не должен выйти за границы
    if ((uint32_t)function >= (uint32_t)MODBUS_FUNCTION_COUNT)
    {
        if (count != NULL)
        {
            *count = 0u;
        }

        return NULL;
    }

    if (count != NULL)
    {
        *count = sizes[function];
    }

    return lists[function];
}
