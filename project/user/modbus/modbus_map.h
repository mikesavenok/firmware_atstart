/*
 * modbus_map.h
 *
 * Карта переменных алгоритма — внешний интерфейс ПЛК для SCADA и панели.
 *
 * Модель повторяет fbModbusTCPSlave из CODESYS: на каждую из четырёх функций
 * Modbus передаётся свой буфер, и каждый буфер внешний мастер читает с адреса 0.
 * Здесь эти буферы оформлены union'ами: протокол видит плоский массив
 * регистров/битов, а программа — именованные поля (аналог ADR + SIZEOF).
 *
 * ГЛАВНОЕ ПРАВИЛО: шина iobus (S_IoBus — бортовые каналы и до 16 модулей
 * расширения) в эту карту НЕ входит. У шины своя адресация (слот + тип канала
 * + номер), наружу она не выходит. В Modbus попадают только переменные
 * алгоритма: заменили модуль, добавили слот, поменяли тип канала — адреса
 * для SCADA не сдвинулись ни на один регистр.
 *
 * Правило размещения REAL: все float идут В НАЧАЛЕ структуры (по 4 байта на
 * адресах, кратных 4), затем INT16/UINT16. Иначе компилятор вставит
 * выравнивание, и sizeof() разойдётся с картой адресов.
 */

#ifndef USER_MODBUS_MODBUS_MAP_H_
#define USER_MODBUS_MODBUS_MAP_H_

#include "modbus/modbus_table.h"
#include <stdbool.h>
#include <stdint.h>

// =========================================================================
// Адреса внутри сегментов (то, что набирает наладчик в SCADA)
// Все четыре сегмента начинаются с 0, поэтому одинаковый номер в разных
// функциях Modbus — это РАЗНЫЕ данные.
// =========================================================================

/* coils (0x01 / 0x05 / 0x0F): битовые команды от SCADA. */
#define MB_COIL_START             0  /* «Пуск» */
#define MB_COIL_STOP              1  /* «Стоп» */
#define MB_COIL_RESET             2  /* сброс счётчика циклов */

/* discrete_inputs (0x02): битовые статусы алгоритма (только чтение). */
#define MB_DI_RUNNING             0  /* алгоритм работает */
#define MB_DI_FAULT               1  /* авария */
#define MB_DI_READY               2  /* готов к пуску */

/* holding_registers (0x03 / 0x06 / 0x10): уставки, начинаются с 0. */
#define MB_HOLD_SETPOINT          0  /* REAL, регистры 0..1 */
#define MB_HOLD_KP                2  /* REAL, регистры 2..3 */
#define MB_HOLD_KI                4  /* REAL, регистры 4..5 */
#define MB_HOLD_MODE              6  /* INT16 */
#define MB_HOLD_COMMAND           7  /* UINT16, код команды */
#define MB_HOLD_TEST_VALUE        8  /* UINT16, тестовое число связи */

/* input_registers (0x04): результаты алгоритма, начинаются с 0. */
#define MB_IN_ACTUAL              0  /* REAL, регистры 0..1 */
#define MB_IN_OUTPUT              2  /* REAL, регистры 2..3 */
#define MB_IN_STATUS              4  /* INT16 */
#define MB_IN_ALARM               5  /* UINT16, битовая маска аварий */
#define MB_IN_CYCLE_COUNT         6  /* UINT16, счётчик циклов ПЛК */

// =========================================================================
// Поля структур (именованные переменные алгоритма) и union'ы поверх сегментов
// =========================================================================

/* Поля сегмента coils: 1968 байт, одна ячейка = один бит (0/1). */
typedef struct {
    uint8_t start;                             /* MB_COIL_START */
    uint8_t stop;                              /* MB_COIL_STOP */
    uint8_t reset;                             /* MB_COIL_RESET */
    uint8_t reserve[MODBUS_COILS_COUNT - 3];   /* свободный запас сегмента */
} S_ModbusCoilFields;

/* Поля сегмента discrete_inputs: 2000 байт. */
typedef struct {
    uint8_t running;                                    /* MB_DI_RUNNING */
    uint8_t fault;                                      /* MB_DI_FAULT */
    uint8_t ready;                                      /* MB_DI_READY */
    uint8_t reserve[MODBUS_DISCRETE_INPUTS_COUNT - 3];  /* запас */
} S_ModbusContactFields;

/* Поля сегмента holding_registers: уставки и команды от SCADA.
   Сначала идут все REAL — это обязательное правило (см. шапку файла). */
typedef struct {
    float    r_setpoint;       /* MB_HOLD_SETPOINT, регистры 0..1 */
    float    r_kp;             /* MB_HOLD_KP,       2..3 */
    float    r_ki;             /* MB_HOLD_KI,       4..5 */
    int16_t  i_mode;           /* MB_HOLD_MODE,     6 */
    uint16_t u16_command;      /* MB_HOLD_COMMAND,  7 */
    uint16_t u16_test_value;   /* MB_HOLD_TEST_VALUE, 8 */
    uint16_t reserve[MODBUS_HOLDING_REGISTERS_COUNT - 9]; /* запас до 511 */
} S_ModbusHoldingFields;

/* Поля сегмента input_registers: результаты алгоритма (только чтение). */
typedef struct {
    float    r_actual;         /* MB_IN_ACTUAL,   регистры 0..1 */
    float    r_output;         /* MB_IN_OUTPUT,   2..3 */
    int16_t  i_status;         /* MB_IN_STATUS,   4 */
    uint16_t u16_alarm;        /* MB_IN_ALARM,    5 */
    uint16_t u16_cycle_count;  /* MB_IN_CYCLE_COUNT, 6 */
    uint16_t reserve[MODBUS_INPUT_REGISTERS_COUNT - 7]; /* запас до 511 */
} S_ModbusInputFields;

/* Union'ы: та же память, два взгляда — по полям и как плоский массив
   для протокола (аналог ADR + SIZEOF в fbModbusTCPSlave). */
typedef union {
    S_ModbusCoilFields p;
    uint8_t bits[MODBUS_COILS_COUNT];
} U_ModbusCoils;

typedef union {
    S_ModbusContactFields p;
    uint8_t bits[MODBUS_DISCRETE_INPUTS_COUNT];
} U_ModbusInputContacts;

typedef union {
    S_ModbusHoldingFields p;
    uint16_t words[MODBUS_HOLDING_REGISTERS_COUNT];
} U_ModbusHoldingRegisters;

typedef union {
    S_ModbusInputFields p;
    uint16_t words[MODBUS_INPUT_REGISTERS_COUNT];
} U_ModbusInputRegisters;

/* Размеры структур обязаны совпадать с сегментами: если добавили поле и
   забыли уменьшить reserve[], сборка остановится здесь, а не «поедет»
   карта в SCADA. */
_Static_assert(sizeof(S_ModbusCoilFields) == MODBUS_COILS_COUNT,
               "coils map size must match the segment");
_Static_assert(sizeof(S_ModbusContactFields) == MODBUS_DISCRETE_INPUTS_COUNT,
               "discrete inputs map size must match the segment");
_Static_assert(sizeof(S_ModbusHoldingFields) == MODBUS_HOLDING_REGISTERS_COUNT * 2u,
               "holding map size must match the segment");
_Static_assert(sizeof(S_ModbusInputFields) == MODBUS_INPUT_REGISTERS_COUNT * 2u,
               "input registers map size must match the segment");

// =========================================================================
// Экземпляр карты: привязка к таблице + переменные алгоритма
// =========================================================================

/* Состояние карты. Экземпляр один — stModbusMap в main.c.
   Указатели на сегменты — прямой аналог pData* из fbModbusTCPSlave. */
typedef struct {
    S_ModbusSlaveTable       *table;
    U_ModbusCoils            *coils;
    U_ModbusInputContacts    *contacts;
    U_ModbusHoldingRegisters *holding;
    U_ModbusInputRegisters   *input;

    /* VAR_INPUT алгоритма: уставки и команды, пришедшие от SCADA.
       Заполняет ModbusMap_Apply(), алгоритм их только читает. */
    float    in_setpoint;
    float    in_kp;
    float    in_ki;
    int16_t  in_mode;
    uint16_t in_command;
    bool     in_start_request;
    bool     in_stop_request;
    bool     in_reset_request;

    /* VAR_OUTPUT алгоритма: результаты. Пишет алгоритм,
       ModbusMap_Publish() переносит их в таблицу. */
    float    out_actual;
    float    out_output;
    int16_t  out_status;
    uint16_t out_alarm;
    bool     out_running;
    bool     out_fault;
    bool     out_ready;

    /* Диагностика карты (удобно смотреть в Live Watch). */
    uint32_t cycle_count;    /* сколько раз отработал ModbusMap_Publish */
    uint32_t apply_count;    /* сколько раз принимались уставки от SCADA */
} S_ModbusMap;

/* Привязать карту к таблице и обнулить переменные. Вызывать после
   ModbusTable_Init(), до vTaskStartScheduler(). */
void ModbusMap_Init(S_ModbusMap *map, S_ModbusSlaveTable *table);

/* SCADA -> алгоритм: прочитать уставки и команды из holding/coils в in_*.
   Мьютекс таблицы берётся внутри. Вызывать перед алгоритмом. */
void ModbusMap_Apply(S_ModbusMap *map);

/* Алгоритм -> SCADA: перенести out_* и счётчик циклов в input/contacts.
   Мьютекс таблицы берётся внутри. Вызывать после алгоритма. */
void ModbusMap_Publish(S_ModbusMap *map);

#endif /* USER_MODBUS_MODBUS_MAP_H_ */
