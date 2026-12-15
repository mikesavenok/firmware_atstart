/*
 * prg_modbus.c
 *
 * PRG_ModbusTCP: прямой перенос данных между таблицей Modbus и переменными
 * алгоритма (stRetain, stApp). Копирование — под мьютексом таблицы, изменения
 * отслеживаются теневой копией prev_holding / prev_coils.
 */

#include "plc/program/prg_modbus.h"
#include "plc/program/prg_plc.h"
#include "plc/program/prg_ventilation.h"
#include "plc/retain.h"
#include <stddef.h> /* Для макроса NULL */
#include <string.h> /* Для системных функций memset и memcpy */

extern S_PrgPlc stPrgPlc; // Переменные из главной программы, определён в main.c
extern S_PrgVentilation stPrgVentilation; // Переменные из программы вентиляции, определён в main.c

/* Тестовое число в последнем регистре stHoldingReg: по нему сразу видно, что
   связь со SCADA есть. Адрес не зависит от числа переменных в списках. */
#define MODBUS_MAP_TEST_VALUE 1234u
#define MODBUS_MAP_TEST_ADDR  (MODBUS_HOLDING_REGISTERS_COUNT - 1u)

// =========================================================================
// Инициализация
// =========================================================================
void PrgModbus_Init(S_PrgModbus *stPrgModbus, S_ModbusTable *stModbusTable)
{
    if (stPrgModbus == NULL || stModbusTable == NULL)
    {
        return;
    }

    memset(stPrgModbus, 0, sizeof(*stPrgModbus)); /* Обнуляем теневую копию и счётчики диагностики в ОЗУ */
    stPrgModbus->stModbusTable = stModbusTable;

    stModbusTable->holding_registers[MODBUS_MAP_TEST_ADDR] = MODBUS_MAP_TEST_VALUE;
}

// =========================================================================
// SCADA -> алгоритм (забираем в stRetain / stApp только то, что изменилось по сети)
// =========================================================================
static void prg_modbus_read_from_table(S_PrgModbus *stPrgModbus)
{
    S_ModbusHolding stHoldingReg;
    S_ModbusCoil stCoilsReg;

    if (stPrgModbus == NULL || stPrgModbus->stModbusTable == NULL)
    {
        return;
    }

    if (ModbusTable_Lock(stPrgModbus->stModbusTable) == false) /* Захватываем мьютекс таблицы */
    {
        return;
    }

    /* Копируем сегменты FC03 и FC01 в локальные буферы и сразу отпускаем мьютекс */
    memcpy(&stHoldingReg, stPrgModbus->stModbusTable->holding_registers, sizeof(stHoldingReg)); /* Читаем Holding из таблицы */
    memcpy(&stCoilsReg, stPrgModbus->stModbusTable->coils, sizeof(stCoilsReg));                 /* Читаем Coils из таблицы */

    ModbusTable_Unlock(stPrgModbus->stModbusTable); /* Освобождаем мьютекс таблицы */

    /* Уставки REAL (FC03): записываем в var, только если регистр изменился в сети */
#define APPLY_REAL(type, name, var, desc)                                              \
    if (memcmp(&stHoldingReg.real_regs.name, &stPrgModbus->prev_holding.real_regs.name, sizeof(type)) != 0) { \
        (var) = stHoldingReg.real_regs.name;                                                       \
    }
    FC03_HOLDING_REAL_LIST(APPLY_REAL)
#undef APPLY_REAL

    /* Уставки INT (FC03): записываем в var, только если регистр изменился в сети */
#define APPLY_INT(type, name, var, desc)                       \
    if (stHoldingReg.int_regs.name != stPrgModbus->prev_holding.int_regs.name) {   \
        (var) = stHoldingReg.int_regs.name;                                \
    }
    FC03_HOLDING_INT_LIST(APPLY_INT)
#undef APPLY_INT

    /* Команды Coils (FC01): записываем в var, только если бит изменился в сети */
#define APPLY_BIT(type, name, var, desc)         \
    if (stCoilsReg.name != stPrgModbus->prev_coils.name) {           \
        (var) = (stCoilsReg.name != 0u);                     \
    }
    FC01_COIL_LIST(APPLY_BIT)
#undef APPLY_BIT

    stPrgModbus->apply_count++;
}

// =========================================================================
// Алгоритм -> SCADA (публикуем все 4 области из stRetain / stApp и обновляем теневую копию)
// =========================================================================
void PrgModbus_WriteToTable(S_PrgModbus *stPrgModbus)
{
    S_ModbusHolding stHoldingReg  = {0};
    S_ModbusCoil    stCoilsReg    = {0};
    S_ModbusInput   input    = {0};
    S_ModbusContact contacts = {0};
    S_ModbusHolding table_holding;
    S_ModbusCoil    table_coils;

    if (stPrgModbus == NULL || stPrgModbus->stModbusTable == NULL)
    {
        return;
    }

    /* Собираем показания FC04 напрямую из переменных алгоритма */
#define MODBUS_PUBLISH_REAL(type, name, var, desc) input.real_regs.name = (var);
    FC04_INPUT_REAL_LIST(MODBUS_PUBLISH_REAL)
#undef MODBUS_PUBLISH_REAL

#define MODBUS_PUBLISH_INT(type, name, var, desc) input.int_regs.name = (var);
    FC04_INPUT_INT_LIST(MODBUS_PUBLISH_INT)
#undef MODBUS_PUBLISH_INT

    /* Собираем статусы FC02 напрямую из переменных алгоритма */
#define MODBUS_PUBLISH_BIT(type, name, var, desc) contacts.name = (var) ? 1u : 0u;
    FC02_CONTACT_LIST(MODBUS_PUBLISH_BIT)
#undef MODBUS_PUBLISH_BIT

    if (ModbusTable_Lock(stPrgModbus->stModbusTable) == false) /* Захватываем мьютекс таблицы */
    {
        return;
    }

    /* Читаем текущее состояние таблицы (сюда могли прийти записи из сети во время цикла) */
    memcpy(&table_holding, stPrgModbus->stModbusTable->holding_registers, sizeof(table_holding)); /* Читаем Holding */
    memcpy(&table_coils, stPrgModbus->stModbusTable->coils, sizeof(table_coils));                 /* Читаем Coils */

    /* FC03 REAL: если поле изменили по сети в середине цикла — сохраняем его в var */
#define MODBUS_MERGE_HOLDING_REAL(type, name, var, desc)                                            \
    if (memcmp(&table_holding.real_regs.name, &stPrgModbus->prev_holding.real_regs.name, sizeof(type)) != 0) { \
        (var)                  = table_holding.real_regs.name;                                      \
        stHoldingReg.real_regs.name = table_holding.real_regs.name;                                      \
    } else {                                                                                        \
        stHoldingReg.real_regs.name = (var);                                                             \
    }
    FC03_HOLDING_REAL_LIST(MODBUS_MERGE_HOLDING_REAL)
#undef MODBUS_MERGE_HOLDING_REAL

    /* FC03 INT: то же правило слияния для 16-битных уставок */
#define MODBUS_MERGE_HOLDING_INT(type, name, var, desc)                        \
    if (table_holding.int_regs.name != stPrgModbus->prev_holding.int_regs.name) {      \
        (var)                 = table_holding.int_regs.name;                   \
        stHoldingReg.int_regs.name = table_holding.int_regs.name;                   \
    } else {                                                                   \
        stHoldingReg.int_regs.name = (var);                                         \
    }
    FC03_HOLDING_INT_LIST(MODBUS_MERGE_HOLDING_INT)
#undef MODBUS_MERGE_HOLDING_INT

    /* FC01: если бит изменили по сети в середине цикла — сохраняем команду в var */
#define MODBUS_MERGE_COIL(type, name, var, desc)          \
    if (table_coils.name != stPrgModbus->prev_coils.name) {       \
        (var)      = (table_coils.name != 0u);            \
        stCoilsReg.name = table_coils.name;                    \
    } else {                                              \
        stCoilsReg.name = (var) ? 1u : 0u;                     \
    }
    FC01_COIL_LIST(MODBUS_MERGE_COIL)
#undef MODBUS_MERGE_COIL

    /* Публикуем все 4 области в общую таблицу Modbus */
    memcpy(stPrgModbus->stModbusTable->holding_registers, &stHoldingReg, sizeof(stHoldingReg)); /* Записываем Holding (FC03) */
    memcpy(stPrgModbus->stModbusTable->coils, &stCoilsReg, sizeof(stCoilsReg));                 /* Записываем Coils (FC01) */
    memcpy(stPrgModbus->stModbusTable->input_registers, &input, sizeof(input));       /* Записываем Input (FC04) */
    memcpy(stPrgModbus->stModbusTable->discrete_inputs, &contacts, sizeof(contacts)); /* Записываем Contacts (FC02) */

    ModbusTable_Unlock(stPrgModbus->stModbusTable); /* Освобождаем мьютекс таблицы */

    /* Запоминаем опубликованные значения FC03 и FC01 в теневой копии */
    stPrgModbus->prev_holding = stHoldingReg;
    stPrgModbus->prev_coils   = stCoilsReg;
}

// =========================================================================
// Основной цикл программы обмена (аналог PRG_ModbusTCP)
// =========================================================================
void PrgModbus(S_PrgModbus *stPrgModbus)
{
    if (stPrgModbus == NULL)
    {
        return;
    }

    /* 1. Забираем из таблицы Modbus изменения от SCADA/панели напрямую в stRetain и stApp */
    prg_modbus_read_from_table(stPrgModbus);

    /* 2. Публикуем все актуальные данные из stRetain и stApp в таблицу Modbus */
    PrgModbus_WriteToTable(stPrgModbus);

    /* Счётчик циклов для контроля работы программы в отладчике */
    stPrgModbus->step_count++;
}
