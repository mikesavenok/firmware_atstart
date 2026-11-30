/*
 * modbus_map.c
 *
 * Прямой перенос данных между таблицей Modbus и переменными алгоритма (stRetain, stApp).
 * Копирование выполняется под мьютексом таблицы с отслеживанием изменений через теневую копию.
 */

#include "modbus/modbus_map.h"
#include "algorithm/app.h"
#include "algorithm/retain.h"
#include <stddef.h> /* Для макроса NULL */
#include <string.h> /* Для системных функций memset и memcpy */

extern S_App stApp; /* Главный экземпляр приложения ПЛК, определён в main.c */

/* Тестовое число в последнем регистре holding: по нему сразу видно, что
   связь со SCADA есть. Адрес не зависит от числа переменных в списках. */
#define MODBUS_MAP_TEST_VALUE 1234u
#define MODBUS_MAP_TEST_ADDR  (MODBUS_HOLDING_REGISTERS_COUNT - 1u)

// =========================================================================
// Инициализация
// =========================================================================
void ModbusMap_Init(S_ModbusMap *map, S_ModbusTable *table)
{
    if (map == NULL || table == NULL)
    {
        return;
    }

    memset(map, 0, sizeof(*map)); /* Обнуляем теневую копию и счётчики диагностики в ОЗУ */
    map->table = table;

    table->holding_registers[MODBUS_MAP_TEST_ADDR] = MODBUS_MAP_TEST_VALUE;
}

// =========================================================================
// SCADA -> алгоритм (забираем в stRetain / stApp только то, что изменилось по сети)
// =========================================================================
void ModbusMap_ReadFromTable(S_ModbusMap *map)
{
    S_ModbusHolding holding;
    S_ModbusCoil    coils;

    if (map == NULL || map->table == NULL)
    {
        return;
    }

    if (ModbusTable_Lock(map->table) == false) /* Захватываем мьютекс таблицы */
    {
        return;
    }

    /* Копируем сегменты FC03 и FC01 в локальные буферы и сразу отпускаем мьютекс */
    memcpy(&holding, map->table->holding_registers, sizeof(holding)); /* Читаем Holding из таблицы */
    memcpy(&coils, map->table->coils, sizeof(coils));                 /* Читаем Coils из таблицы */

    ModbusTable_Unlock(map->table); /* Освобождаем мьютекс таблицы */

    /* Уставки REAL (FC03): записываем в var, только если регистр изменился в сети */
#define MODBUS_APPLY_REAL(type, name, var, desc)                                              \
    if (memcmp(&holding.real_regs.name, &map->prev_holding.real_regs.name, sizeof(type)) != 0) { \
        (var) = holding.real_regs.name;                                                       \
    }
    MODBUS_HOLDING_REAL_LIST(MODBUS_APPLY_REAL)
#undef MODBUS_APPLY_REAL

    /* Уставки INT (FC03): записываем в var, только если регистр изменился в сети */
#define MODBUS_APPLY_INT(type, name, var, desc)                       \
    if (holding.int_regs.name != map->prev_holding.int_regs.name) {   \
        (var) = holding.int_regs.name;                                \
    }
    MODBUS_HOLDING_INT_LIST(MODBUS_APPLY_INT)
#undef MODBUS_APPLY_INT

    /* Команды Coils (FC01): записываем в var, только если бит изменился в сети */
#define MODBUS_APPLY_BIT(type, name, var, desc)         \
    if (coils.name != map->prev_coils.name) {           \
        (var) = (coils.name != 0u);                     \
    }
    MODBUS_COIL_LIST(MODBUS_APPLY_BIT)
#undef MODBUS_APPLY_BIT

    map->apply_count++;
}

// =========================================================================
// Алгоритм -> SCADA (публикуем все 4 области из stRetain / stApp и обновляем теневую копию)
// =========================================================================
void ModbusMap_WriteToTable(S_ModbusMap *map)
{
    S_ModbusHolding holding  = {0};
    S_ModbusCoil    coils    = {0};
    S_ModbusInput   input    = {0};
    S_ModbusContact contacts = {0};
    S_ModbusHolding table_holding;
    S_ModbusCoil    table_coils;

    if (map == NULL || map->table == NULL)
    {
        return;
    }

    /* Собираем показания FC04 напрямую из переменных алгоритма */
#define MODBUS_PUBLISH_REAL(type, name, var, desc) input.real_regs.name = (var);
    MODBUS_INPUT_REAL_LIST(MODBUS_PUBLISH_REAL)
#undef MODBUS_PUBLISH_REAL

#define MODBUS_PUBLISH_INT(type, name, var, desc) input.int_regs.name = (var);
    MODBUS_INPUT_INT_LIST(MODBUS_PUBLISH_INT)
#undef MODBUS_PUBLISH_INT

    /* Собираем статусы FC02 напрямую из переменных алгоритма */
#define MODBUS_PUBLISH_BIT(type, name, var, desc) contacts.name = (var) ? 1u : 0u;
    MODBUS_CONTACT_LIST(MODBUS_PUBLISH_BIT)
#undef MODBUS_PUBLISH_BIT

    if (ModbusTable_Lock(map->table) == false) /* Захватываем мьютекс таблицы */
    {
        return;
    }

    /* Читаем текущее состояние таблицы (сюда могли прийти записи из сети во время цикла) */
    memcpy(&table_holding, map->table->holding_registers, sizeof(table_holding)); /* Читаем Holding */
    memcpy(&table_coils, map->table->coils, sizeof(table_coils));                 /* Читаем Coils */

    /* FC03 REAL: если поле изменили по сети в середине цикла — сохраняем его в var */
#define MODBUS_MERGE_HOLDING_REAL(type, name, var, desc)                                            \
    if (memcmp(&table_holding.real_regs.name, &map->prev_holding.real_regs.name, sizeof(type)) != 0) { \
        (var)                  = table_holding.real_regs.name;                                      \
        holding.real_regs.name = table_holding.real_regs.name;                                      \
    } else {                                                                                        \
        holding.real_regs.name = (var);                                                             \
    }
    MODBUS_HOLDING_REAL_LIST(MODBUS_MERGE_HOLDING_REAL)
#undef MODBUS_MERGE_HOLDING_REAL

    /* FC03 INT: то же правило слияния для 16-битных уставок */
#define MODBUS_MERGE_HOLDING_INT(type, name, var, desc)                        \
    if (table_holding.int_regs.name != map->prev_holding.int_regs.name) {      \
        (var)                 = table_holding.int_regs.name;                   \
        holding.int_regs.name = table_holding.int_regs.name;                   \
    } else {                                                                   \
        holding.int_regs.name = (var);                                         \
    }
    MODBUS_HOLDING_INT_LIST(MODBUS_MERGE_HOLDING_INT)
#undef MODBUS_MERGE_HOLDING_INT

    /* FC01: если бит изменили по сети в середине цикла — сохраняем команду в var */
#define MODBUS_MERGE_COIL(type, name, var, desc)          \
    if (table_coils.name != map->prev_coils.name) {       \
        (var)      = (table_coils.name != 0u);            \
        coils.name = table_coils.name;                    \
    } else {                                              \
        coils.name = (var) ? 1u : 0u;                     \
    }
    MODBUS_COIL_LIST(MODBUS_MERGE_COIL)
#undef MODBUS_MERGE_COIL

    /* Публикуем все 4 области в общую таблицу Modbus */
    memcpy(map->table->holding_registers, &holding, sizeof(holding)); /* Записываем Holding (FC03) */
    memcpy(map->table->coils, &coils, sizeof(coils));                 /* Записываем Coils (FC01) */
    memcpy(map->table->input_registers, &input, sizeof(input));       /* Записываем Input (FC04) */
    memcpy(map->table->discrete_inputs, &contacts, sizeof(contacts)); /* Записываем Contacts (FC02) */

    ModbusTable_Unlock(map->table); /* Освобождаем мьютекс таблицы */

    /* Запоминаем опубликованные значения FC03 и FC01 в теневой копии */
    map->prev_holding = holding;
    map->prev_coils   = coils;
}