/*
 * modbus_map.h
 * Карта прямой привязки переменных алгоритма (stRetain, stApp) к Modbus (FC01–FC04, с адреса 0).
 */

#ifndef USER_MODBUS_MODBUS_MAP_H_
#define USER_MODBUS_MODBUS_MAP_H_

#include "modbus/modbus_table.h"
#include <stdbool.h>
#include <stdint.h>

// =========================================================================
// Списки привязки: X(тип, имя_тега, переменная_алгоритма, описание).
// Новые переменные добавлять только в конец списка, чтобы не сдвигать адреса.
// =========================================================================

/* Holding Registers (FC03 / FC06 / FC10): уставки из stRetain */
#define MODBUS_HOLDING_REAL_LIST(X) \
    X(float, reserve_real, stApp.reserve_real, "Резерв REAL (выравнивание 4 байта)")

#define MODBUS_HOLDING_INT_LIST(X) \
    X(uint16_t, damper_sup_travel_sec, stRetain.stDamperSupply.uiTravelTimeSec, "Время хода прит. заслонки, сек") \
    X(uint16_t, damper_sup_delay_sec,  stRetain.stDamperSupply.uiDelayStartSec, "Задержка пуска прит. заслонки, сек")

/* Coils (FC01 / FC05 / FC0F): битовые настройки и команды управления */
#define MODBUS_COIL_LIST(X) \
    X(uint8_t, damper_sup_use_ls_open,  stRetain.stDamperSupply.xUseLsOpen,  "Исп. концевик откр. прит. заслонки") \
    X(uint8_t, damper_sup_use_ls_close, stRetain.stDamperSupply.xUseLsClose, "Исп. концевик закр. прит. заслонки") \
    X(uint8_t, damper_sup_remote_start, stApp.xRemoteStartDamperSupply,      "Дист. пуск прит. заслонки") \
    X(uint8_t, damper_sup_reset_alarm,  stApp.xResetAlarmHmiSupply,          "Сброс аварий прит. заслонки")

/* Input Registers (FC04): показания и диагностика (только чтение) */
#define MODBUS_INPUT_REAL_LIST(X) \
    X(float, reserve_in_real, stApp.reserve_real, "Резерв входного REAL")

#define MODBUS_INPUT_INT_LIST(X) \
    X(uint16_t, cycle_count, stApp.cycle_count_u16, "Счётчик циклов ПЛК")

/* Discrete Inputs (FC02): статусы и аварии (только чтение) */
#define MODBUS_CONTACT_LIST(X) \
    X(uint8_t, damper_sup_start,       stApp.ventilation.fbDamperSupply.out_xStart,      "Команда открытия прит. заслонки") \
    X(uint8_t, damper_sup_alarm_open,  stApp.ventilation.fbDamperSupply.out_xAlarmOpen,  "Авария: прит. заслонка не открыта") \
    X(uint8_t, damper_sup_alarm_close, stApp.ventilation.fbDamperSupply.out_xAlarmClose, "Авария: прит. заслонка не закрыта")

// =========================================================================
// Структуры сегментов: сначала блок REAL (float), затем 16-битные поля
// =========================================================================

#define MODBUS_REG(type, name, var, desc) type name;

typedef struct {
    MODBUS_HOLDING_REAL_LIST(MODBUS_REG)
} S_ModbusHoldingReal;

typedef struct {
    MODBUS_HOLDING_INT_LIST(MODBUS_REG)
} S_ModbusHoldingInt;

typedef struct {
    S_ModbusHoldingReal real_regs; /* блок REAL (2 регистра) */
    S_ModbusHoldingInt  int_regs;  /* блок INT/WORD (1 регистр) */
} S_ModbusHolding;

typedef struct {
    MODBUS_INPUT_REAL_LIST(MODBUS_REG)
} S_ModbusInputReal;

typedef struct {
    MODBUS_INPUT_INT_LIST(MODBUS_REG)
} S_ModbusInputInt;

typedef struct {
    S_ModbusInputReal real_regs;
    S_ModbusInputInt  int_regs;
} S_ModbusInput;

typedef struct {
    MODBUS_COIL_LIST(MODBUS_REG)
} S_ModbusCoil;

typedef struct {
    MODBUS_CONTACT_LIST(MODBUS_REG)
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
    uint16_t    address; /* адрес регистра или бита (с 0) */
    uint16_t    regs;    /* размер: 2 (REAL) или 1 (INT/WORD/бит) */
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
const S_ModbusRegDesc *ModbusMap_GetFields(E_ModbusFunction function, uint16_t *count);

// =========================================================================
// Экземпляр карты: только привязка к таблице и теневая копия (без дублей переменных)
// =========================================================================

typedef struct {
    S_ModbusTable *table;

    /* Теневая копия прошлого цикла (для поиска изменений со стороны SCADA/панели) */
    S_ModbusHolding prev_holding; /* копия сегмента FC03 для сравнения с таблицей */
    S_ModbusCoil    prev_coils;   /* копия сегмента FC01 для сравнения с таблицей */

    /* Счётчик диагностики (для Live Watch) */
    uint32_t apply_count;
} S_ModbusMap;

/* Привязать таблицу к карте и обнулить теневую копию. */
void ModbusMap_Init(S_ModbusMap *map, S_ModbusTable *table);

/* Прочитать из таблицы Modbus в переменные алгоритма только те значения,
   которые изменились со стороны SCADA/панели с прошлого цикла. */
void ModbusMap_ReadFromTable(S_ModbusMap *map);

/* Записать все актуальные значения из переменных алгоритма в таблицу Modbus
   и обновить теневую копию prev_holding / prev_coils. */
void ModbusMap_WriteToTable(S_ModbusMap *map);

#endif /* USER_MODBUS_MODBUS_MAP_H_ */