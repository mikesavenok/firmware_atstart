/*
 * modbus_map.h
 * Карта переменных алгоритма для обмена по Modbus (FC01–FC04, с адреса 0).
 */

#ifndef USER_MODBUS_MODBUS_MAP_H_
#define USER_MODBUS_MODBUS_MAP_H_

#include "modbus/modbus_table.h"
#include <stdbool.h>
#include <stdint.h>

// =========================================================================
// Списки переменных: X(тип, имя, описание).
// Новые переменные добавлять только в конец списка, чтобы не сдвигать адреса.
// =========================================================================

/* Holding Registers (FC03 / FC06 / FC10): уставки и команды от SCADA. */
#define MODBUS_HOLDING_REAL_LIST(X) \
    X(float, ai_pa3, "Аналоговый вход платы PA3") \
    X(float, ao_pa4, "Аналоговый выход платы PA4")

#define MODBUS_HOLDING_INT_LIST(X) \
    X(uint16_t, ton_pt, "Уставка TON, мс") \
    X(uint16_t, tof_pt, "Уставка TOF, мс") \
    X(uint16_t, tp_pt, "Уставка TP, мс")

/* Coils (FC01 / FC05 / FC0F): битовые команды от SCADA. */
#define MODBUS_COIL_LIST(X) \
    X(uint8_t, ton_in, "Вход таймера TON") \
    X(uint8_t, tof_in, "Вход таймера TOF") \
    X(uint8_t, tp_in, "Вход таймера TP")

/* Input Registers (FC04): результаты алгоритма (только чтение). */
#define MODBUS_INPUT_REAL_LIST(X) \
    X(float, output, "Выход алгоритма")

#define MODBUS_INPUT_INT_LIST(X) \
    X(uint16_t, cycle_count, "Счётчик циклов ПЛК") \
    X(uint16_t, ton_et, "Прошедшее время TON, мс") \
    X(uint16_t, tof_et, "Прошедшее время TOF, мс") \
    X(uint16_t, tp_et, "Прошедшее время TP, мс")

/* Discrete Inputs (FC02): битовые статусы алгоритма (только чтение). */
#define MODBUS_CONTACT_LIST(X) \
    X(uint8_t, ton_q, "Выход таймера TON") \
    X(uint8_t, tof_q, "Выход таймера TOF") \
    X(uint8_t, tp_q, "Выход таймера TP")

// =========================================================================
// Структуры сегментов: сначала блок REAL (float), затем 16-битные поля
// =========================================================================

#define MODBUS_REG(type, name, desc) type name;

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
// Экземпляр карты: привязка к таблице и рабочие переменные алгоритма
// =========================================================================

typedef struct {
    S_ModbusSlaveTable *table;

    /* Теневая копия прошлого цикла (для отслеживания изменений со стороны SCADA/панели) */
    S_ModbusHolding prev_holding; // копия сегмента FC03 для сравнения с таблицей
    S_ModbusCoil    prev_coils; // копия сегмента FC01 для сравнения с таблицей

    /* Holding Registers (FC03 / FC06) */
#define MODBUS_VAR_FC03(type, name, desc) type fc03_##name;
    MODBUS_HOLDING_REAL_LIST(MODBUS_VAR_FC03)
    MODBUS_HOLDING_INT_LIST(MODBUS_VAR_FC03)
#undef MODBUS_VAR_FC03

    /* Coils (FC01 / FC05) */
#define MODBUS_VAR_FC01(type, name, desc) bool fc01_##name;
    MODBUS_COIL_LIST(MODBUS_VAR_FC01)
#undef MODBUS_VAR_FC01

    /* Input Registers (FC04) */
#define MODBUS_VAR_FC04(type, name, desc) type fc04_##name;
    MODBUS_INPUT_REAL_LIST(MODBUS_VAR_FC04)
    MODBUS_INPUT_INT_LIST(MODBUS_VAR_FC04)
#undef MODBUS_VAR_FC04

    /* Discrete Inputs (FC02) */
#define MODBUS_VAR_FC02(type, name, desc) bool fc02_##name;
    MODBUS_CONTACT_LIST(MODBUS_VAR_FC02)
#undef MODBUS_VAR_FC02

    /* Счётчики диагностики (для Live Watch) */
    uint32_t cycle_count;
    uint32_t apply_count;
} S_ModbusMap;

/* Привязать таблицу к карте, обнулить переменные и записать тестовый маркер. */
void ModbusMap_Init(S_ModbusMap *map, S_ModbusSlaveTable *table);

/* Функция сравнивает текущие значения в таблице Modbus с теневой копией (prev_holding и prev_coils)
 и переносит в переменные fc03_* и fc01_* только те поля, которые изменились со стороны SCADA или панели. */
void ModbusMap_ReadFromTable(S_ModbusMap *map);

/* Записать все актуальные значения (fc01_*..fc04_*) из карты в таблицу Modbus
   и обновить теневую копию prev_holding / prev_coils. */
void ModbusMap_WriteToTable(S_ModbusMap *map);

#endif /* USER_MODBUS_MODBUS_MAP_H_ */