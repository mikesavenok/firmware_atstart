/*
 * prg_modbus.h
 *
 * PRG_ModbusTCP: обмен переменных алгоритма (stRetain, stPrgPlc) с таблицей Modbus
 * (FC01–FC04, с адреса 0). Системная таблица — stPrgModbus/modbus_table.h.
 */

#ifndef USER_PLC_PROGRAM_PRG_MODBUS_H_
#define USER_PLC_PROGRAM_PRG_MODBUS_H_

#include "modbus/modbus_table.h"
#include <stdbool.h>
#include <stdint.h>

// =========================================================================
// Списки привязки: X(тип, имя_тега, переменная_алгоритма, описание).
// Новые переменные добавлять только в конец списка, чтобы не сдвигать адреса.
// =========================================================================

// Coils (FC01): битовые настройки и команды управления
#define FC01_COIL_LIST(X) \
    /* ПРИТОЧНАЯ ЗАСЛОНКА */ \
    X(uint8_t, stDamperSupply_xUseLsOpen, stRetain.stParamDamperSupply.xUseLsOpen, "ПРИТОЧНАЯ ЗАСЛОНКА: исп. концевик откр.") \
    X(uint8_t, stDamperSupply_xUseLsClose, stRetain.stParamDamperSupply.xUseLsClose, "ПРИТОЧНАЯ ЗАСЛОНКА: исп. концевик закр.") \
    X(uint8_t, stDamperSupply_in_xLsClose, stPrgVentilation.stDamperSupply.in_xLsClose, "ПРИТОЧНАЯ ЗАСЛОНКА: ЗАКРЫТА") \
    X(uint8_t, stDamperSupply_in_xLsOpen, stPrgVentilation.stDamperSupply.in_xLsOpen, "ПРИТОЧНАЯ ЗАСЛОНКА: ОТКРЫТА") \
    X(uint8_t, stDamperSupply_in_xPreheat, stPrgVentilation.stDamperSupply.in_xPreheat, "ПРИТОЧНАЯ ЗАСЛОНКА: прогрева калорифера") \
    X(uint8_t, stDamperSupply_in_xRemoteStart, stPrgVentilation.stDamperSupply.in_xRemoteStart, "ПРИТОЧНАЯ ЗАСЛОНКА: дистанционный пуска") \
    X(uint8_t, stDamperSupply_in_xStandbyGeneral, stPrgVentilation.stDamperSupply.in_xStandbyGeneral, "ПРИТОЧНАЯ ЗАСЛОНКА: общий дежурный режим") \
    X(uint8_t, stDamperSupply_in_xResetAlarm, stPrgVentilation.stDamperSupply.in_xResetAlarm, "ПРИТОЧНАЯ ЗАСЛОНКА: сброс аварий") \
    X(uint8_t, gvl_xRemoteStartDamperSupply, stPrgPlc.xRemoteStartDamperSupply, "Дист. пуск прит. заслонки") \
    X(uint8_t, gvl_xResetAlarmHmiSupply,  stPrgPlc.xResetAlarmHmiSupply, "Сброс аварий прит. заслонки") \
    /* STANDARD */ \
    X(uint8_t, stTon_IN, stPrgPlc.stTon.IN, "Таймер TON: вход") \
    X(uint8_t, stTof_IN, stPrgPlc.stTof.IN, "Таймер TOF: вход") \
    X(uint8_t, stTp_IN, stPrgPlc.stTp.IN, "Импульс TP: вход") \
    X(uint8_t, stRs_SET, stPrgPlc.stRs.SET, "RS триггер: вход") \
    X(uint8_t, stRs_RESET, stPrgPlc.stRs.RESET1, "RS триггер: сброс")  

// =========================================================================
// Discrete Inputs (FC02): статусы и аварии (только чтение)
#define FC02_CONTACT_LIST(X) \
    X(uint8_t, stDamperSupply_out_xStart, stPrgVentilation.stDamperSupply.out_xStart,  "ПРИТОЧНАЯ ЗАСЛОНКА: Пуск") \
    X(uint8_t, stDamperSupply_out_xAlarmOpen, stPrgVentilation.stDamperSupply.out_xAlarmOpen,  "ПРИТОЧНАЯ ЗАСЛОНКА: авария не открыта") \
    X(uint8_t, stDamperSupply_out_xAlarmClose, stPrgVentilation.stDamperSupply.out_xAlarmClose,  "ПРИТОЧНАЯ ЗАСЛОНКА: авария не закрыта") \
    X(uint8_t, stDamperSupply_out_xReady, stPrgVentilation.stDamperSupply.out_xReady,  "ПРИТОЧНАЯ ЗАСЛОНКА: заслонка открыта") \
    X(uint8_t, stTon_Q, stPrgPlc.stTon.Q, "Таймер TON: выход") \
    X(uint8_t, stTof_Q, stPrgPlc.stTof.Q, "Таймер TOF: выход") \
    X(uint8_t, stTp_Q, stPrgPlc.stTp.Q, "Импульс TP: выход") \
    X(uint8_t, stRs_Q, stPrgPlc.stRs.Q1, "RS триггер: выход")

// =========================================================================
// Holding Registers (FC03): уставки из stRetain 
#define FC03_HOLDING_REAL_LIST(X) \
    X(float, fc03_real_01, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_02, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_03, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_04, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_05, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_06, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_07, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_08, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_09, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_10, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_11, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_12, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_13, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_14, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_15, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_16, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_17, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_18, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_19, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_20, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_21, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_22, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_23, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_24, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_25, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_26, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_27, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_28, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_29, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc03_real_30, stPrgPlc.reserve_real, "Резерв REAL") 

#define FC03_HOLDING_INT_LIST(X) \
    X(uint16_t, stDamperSupply_uiTravelTimeSec, stRetain.stParamDamperSupply.uiTravelTimeSec, "Время хода прит. заслонки, сек") \
    X(uint16_t, stDamperSupply_uiDelayStartSec,  stRetain.stParamDamperSupply.uiDelayStartSec, "Задержка пуска прит. заслонки, сек") \
    X(uint16_t, stTon_PT, stPrgPlc.stTon.PT, "Таймер TON: задержка пуска") \
    X(uint16_t, stTof_PT, stPrgPlc.stTof.PT, "Таймер TOF: задержка пуска") \
    X(uint16_t, stTp_PT, stPrgPlc.stTp.PT, "Импульс TP: время импульса") 
    
// =========================================================================
// Input Registers (FC04): показания и диагностика (только чтение)
#define FC04_INPUT_REAL_LIST(X) \
    X(float, fc04_real_01, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_02, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_03, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_04, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_05, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_06, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_07, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_08, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_09, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_10, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_11, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_12, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_13, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_14, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_15, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_16, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_17, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_18, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_19, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_20, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_21, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_22, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_23, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_24, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_25, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_26, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_27, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_28, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_29, stPrgPlc.reserve_real, "Резерв REAL") \
    X(float, fc04_real_30, stPrgPlc.reserve_real, "Резерв REAL") 

#define FC04_INPUT_INT_LIST(X) \
    X(uint16_t, cycle_count, stPrgPlc.step_count, "Счётчик циклов ПЛК") \
    X(uint16_t, stTon_ET, stPrgPlc.stTon.ET, "Таймер TON: прошедшее время") \
    X(uint16_t, stTof_ET, stPrgPlc.stTof.ET, "Таймер TOF: прошедшее время") \
    X(uint16_t, stTp_ET, stPrgPlc.stTp.ET, "Импульс TP: прошедшее время") 
    

// =========================================================================
// Структуры сегментов: сначала блок REAL (float), затем 16-битные поля
// =========================================================================

#define MODBUS_REG(type, name, var, desc) type name;

typedef struct {
    FC03_HOLDING_REAL_LIST(MODBUS_REG)
} S_ModbusHoldingReal;

typedef struct {
    FC03_HOLDING_INT_LIST(MODBUS_REG)
} S_ModbusHoldingInt;

typedef struct {
    S_ModbusHoldingReal real_regs; /* блок REAL (2 регистра) */
    S_ModbusHoldingInt  int_regs;  /* блок INT/WORD (1 регистр) */
} S_ModbusHolding;

typedef struct {
    FC04_INPUT_REAL_LIST(MODBUS_REG)
} S_ModbusInputReal;

typedef struct {
    FC04_INPUT_INT_LIST(MODBUS_REG)
} S_ModbusInputInt;

typedef struct {
    S_ModbusInputReal real_regs;
    S_ModbusInputInt  int_regs;
} S_ModbusInput;

typedef struct {
    FC01_COIL_LIST(MODBUS_REG)
} S_ModbusCoil;

typedef struct {
    FC02_CONTACT_LIST(MODBUS_REG)
} S_ModbusContact;

#undef MODBUS_REG

/* Проверки выравнивания REAL и границ сегментов при компиляции. */
_Static_assert(sizeof(S_ModbusHoldingReal) % 4u == 0u,
               "holding REAL block must be 4-byte aligned");
_Static_assert(sizeof(S_ModbusInputReal) % 4u == 0u,
               "input REAL block must be 4-byte aligned");
_Static_assert(sizeof(S_ModbusHolding) <= MODBUS_HOLDING_REGISTERS_COUNT * 2u,
               "holding fields overflow segment");
_Static_assert(sizeof(S_ModbusInput) <= MODBUS_INPUT_REGISTERS_COUNT * 2u,
               "input fields overflow segment");
_Static_assert(sizeof(S_ModbusCoil) <= MODBUS_COILS_COUNT,
               "coils fields overflow segment");
_Static_assert(sizeof(S_ModbusContact) <= MODBUS_DISCRETE_INPUTS_COUNT,
               "contacts fields overflow segment");

// =========================================================================
// Дескрипторы переменных (для автогенерации таблицы и документации)
// =========================================================================

typedef struct {
    const char *name;    /* имя переменной в сегменте */
    const char *desc;    /* описание для SCADA / панели */
    uint16_t address; /* адрес регистра или бита (с 0) */
    uint16_t regs;    /* размер: 2 (REAL) или 1 (INT/WORD/бит) */
} S_ModbusRegDesc;

typedef enum {
    MODBUS_HOLDING_REAL = 0,
    MODBUS_HOLDING_INT,
    MODBUS_INPUT_REAL,
    MODBUS_INPUT_INT,
    MODBUS_COILS,
    MODBUS_CONTACTS,
    MODBUS_FUNCTION_COUNT
} E_ModbusFunction;

/* Возвращает массив дескрипторов сегмента и записывает число элементов в *count. */
const S_ModbusRegDesc *PrgModbus_GetFields(E_ModbusFunction function, uint16_t *count);

// =========================================================================
// Экземпляр PRG_ModbusTCP: привязка к таблице и теневая копия (без дублей переменных)
// =========================================================================

typedef struct {
    S_ModbusTable *stModbusTable;

    /* Теневая копия прошлого цикла (для поиска изменений со стороны SCADA/панели) */
    S_ModbusHolding prev_holding; /* копия сегмента FC03 для сравнения с таблицей */
    S_ModbusCoil prev_coils;   /* копия сегмента FC01 для сравнения с таблицей */

    /* Счётчики диагностики (для Live Watch) */
    uint32_t step_count;  /* циклов программы обмена */
    uint32_t apply_count; /* переносов изменений из таблицы в алгоритм */
} S_PrgModbus;

/* Привязать таблицу, обнулить теневую копию и положить тестовое число. */
void PrgModbus_Init(S_PrgModbus *stPrgModbus, S_ModbusTable *stModbusTable);

/* Опубликовать переменные алгоритма в таблицу и обновить теневую копию. */
void PrgModbus_WriteToTable(S_PrgModbus *stPrgModbus);

/* Один цикл обмена алгоритма с таблицей Modbus (аналог PRG_ModbusTCP) */
void PrgModbus(S_PrgModbus *stPrgModbus);

#endif /* USER_PLC_PROGRAM_PRG_MODBUS_H_ */

