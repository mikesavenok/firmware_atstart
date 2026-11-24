/*
 * modbus_map.h
 *
 * Карта переменных алгоритма — внешний интерфейс ПЛК для SCADA и панели.
 *
 * Модель повторяет fbModbusTCPSlave из CODESYS: на каждую из четырёх функций
 * Modbus передаётся свой буфер, и каждый буфер внешний мастер читает с адреса 0.
 * Протокол видит плоский массив регистров/битов (S_ModbusSlaveTable), а карта —
 * именованные поля. Обмен между ними делает memcpy под мьютексом: два взгляда
 * на одни и те же байты, без union'ов и без ручного пересчёта reserve[].
 *
 * ВСЕ переменные карты описаны X-списками ниже (по списку на сегмент и тип).
 * Из одного списка компилятор строит: поля структуры сегмента, поля in_* / out_*
 * в S_ModbusMap, копирование в Apply/Publish и таблицу дескрипторов
 * (имя, адрес, тип, описание) для документации и devdesc.
 *
 * ГЛАВНОЕ ПРАВИЛО: шина iobus (S_IoBus — бортовые каналы и до 16 модулей
 * расширения) в эту карту НЕ входит. У шины своя адресация (слот + тип канала
 * + номер), наружу она не выходит. В Modbus попадают только переменные
 * алгоритма: заменили модуль, добавили слот, поменяли тип канала — адреса
 * для SCADA не сдвинулись ни на один регистр.
 *
 * Правило размещения: в каждом сегменте сначала блок REAL (все float), затем
 * блок 16-битных. sizeof(float) = 4, поэтому блок int начинается на адресе,
 * кратном 4, и 16-битные поля лежат подряд без единой дырки.
 */

#ifndef USER_MODBUS_MODBUS_MAP_H_
#define USER_MODBUS_MODBUS_MAP_H_

#include "modbus/modbus_table.h"
#include <stdbool.h>
#include <stdint.h>

// =========================================================================
// X-списки переменных: ОДНА строка = ОДНА переменная (аналог таблицы
// регистров в CODESYS). Формат единый: X(тип, имя, описание).
//
// Из строки автоматически получаются:
//   имя            -> поле структуры сегмента (setpoint, kp, ...)
//   имя            -> переменная карты (in_setpoint / out_actual / ...)
//   имя + описание -> строка дескриптора (имя, адрес, размер, описание)
//
// Правила:
//   - новую переменную добавлять только В КОНЕЦ своего списка, иначе
//     сдвинутся адреса, уже настроенные в SCADA и на панели;
//   - REAL и INT — разные списки: в сегменте все float всегда идут первыми;
//   - тип пишется у каждой строки: по нему считается размер в дескрипторе
//     (float = 2 регистра, int16_t/uint16_t = 1, uint8_t = 1 бит).
// =========================================================================

/* holding_registers (0x03 / 0x06 / 0x10): уставки и команды от SCADA. */
#define MODBUS_HOLDING_REAL_LIST(X)          \
    X(float, setpoint, "Уставка (задание)")  \
    X(float, kp,       "Коэффициент П")      \
    X(float, ki,       "Коэффициент И")

#define MODBUS_HOLDING_INT_LIST(X)           \
    X(int16_t,  mode,    "Режим работы")     \
    X(uint16_t, command, "Код команды")

/* coils (0x01 / 0x05 / 0x0F): битовые команды от SCADA (уровни). */
#define MODBUS_COIL_LIST(X)                      \
    X(uint8_t, start_request, "Пуск (уровень)")  \
    X(uint8_t, stop_request,  "Стоп (уровень)")  \
    X(uint8_t, reset_request, "Сброс/квитирование")

/* input_registers (0x04): результаты алгоритма (только чтение). */
#define MODBUS_INPUT_REAL_LIST(X)                \
    X(float, actual, "Измеренное значение, В")   \
    X(float, output, "Выход алгоритма")

#define MODBUS_INPUT_INT_LIST(X)                     \
    X(int16_t,  status,      "Состояние алгоритма")  \
    X(uint16_t, alarm,       "Маска аварий")         \
    X(uint16_t, cycle_count, "Счётчик циклов ПЛК")

/* discrete_inputs (0x02): битовые статусы алгоритма (только чтение). */
#define MODBUS_CONTACT_LIST(X)                   \
    X(uint8_t, running, "Работает")              \
    X(uint8_t, fault,   "Авария")                \
    X(uint8_t, ready,   "Готов к пуску")

// =========================================================================
// Структуры сегментов: сначала блок REAL, затем блок 16-битных
// =========================================================================

/* Один макрос строит поле для любого списка: тип берётся из строки. */
#define MODBUS_FIELD(type, name, desc) type name;

/* holding_registers: уставки и команды от SCADA. */
typedef struct {
    MODBUS_HOLDING_REAL_LIST(MODBUS_FIELD)
} S_ModbusHoldingReal;

typedef struct {
    MODBUS_HOLDING_INT_LIST(MODBUS_FIELD)
} S_ModbusHoldingInt;

typedef struct {
    S_ModbusHoldingReal real_regs; /* блок всех вещественных (REAL, 2 регистра) */
    S_ModbusHoldingInt  int_regs;  /* блок всех целочисленных (INT/WORD, 1 регистр) */
} S_ModbusHoldingFields;

/* input_registers: результаты алгоритма. */
typedef struct {
    MODBUS_INPUT_REAL_LIST(MODBUS_FIELD)
} S_ModbusInputReal;

typedef struct {
    MODBUS_INPUT_INT_LIST(MODBUS_FIELD)
} S_ModbusInputInt;

typedef struct {
    S_ModbusInputReal real_regs;
    S_ModbusInputInt  int_regs;
} S_ModbusInputFields;

/* Битовые сегменты: одна ячейка = один бит (0/1). */
typedef struct {
    MODBUS_COIL_LIST(MODBUS_FIELD)
} S_ModbusCoilFields;

typedef struct {
    MODBUS_CONTACT_LIST(MODBUS_FIELD)
} S_ModbusContactFields;

#undef MODBUS_FIELD

/* reserve[] больше не нужен: структура — только «окно» на начало сегмента,
   memcpy копирует sizeof(поля), хвост сегмента остаётся запасом. Проверки
   на этапе компиляции: блок REAL кратен 4 (иначе int-блок «поедет»), а поля
   любого сегмента не выходят за его размер. */
_Static_assert(sizeof(S_ModbusHoldingReal) % 4u == 0u,
               "holding REAL block must be 4-byte aligned");
_Static_assert(sizeof(S_ModbusInputReal) % 4u == 0u,
               "input REAL block must be 4-byte aligned");
_Static_assert(sizeof(S_ModbusHoldingFields) <= MODBUS_HOLDING_REGISTERS_COUNT * 2u,
               "holding fields overflow segment");
_Static_assert(sizeof(S_ModbusInputFields) <= MODBUS_INPUT_REGISTERS_COUNT * 2u,
               "input fields overflow segment");
_Static_assert(sizeof(S_ModbusCoilFields) <= MODBUS_COILS_COUNT,
               "coils fields overflow segment");
_Static_assert(sizeof(S_ModbusContactFields) <= MODBUS_DISCRETE_INPUTS_COUNT,
               "contacts fields overflow segment");

// =========================================================================
// Дескрипторы переменных: задел под devdesc и автодокументацию
// =========================================================================

/* Одна строка таблицы регистров. Адрес считает компилятор (offsetof),
   поэтому список переменных и карта адресов не могут разойтись. */
typedef struct {
    const char *name;    /* имя поля в сегменте */
    const char *desc;    /* описание для SCADA / панели оператора */
    uint16_t    address; /* номер регистра или номер бита (с 0) */
    uint16_t    regs;    /* 2 — REAL, 1 — INT/WORD/бит */
} S_ModbusFieldDesc;

/* Сегменты карты: по одному на каждый X-список. */
typedef enum {
    MODBUS_MAP_HOLDING_REAL = 0,
    MODBUS_MAP_HOLDING_INT,
    MODBUS_MAP_INPUT_REAL,
    MODBUS_MAP_INPUT_INT,
    MODBUS_MAP_COILS,
    MODBUS_MAP_CONTACTS,
    MODBUS_MAP_SEGMENTS_COUNT
} E_ModbusMapSegment;

/* Таблица переменных сегмента. Возвращает указатель на массив дескрипторов,
   а в *count — количество строк. NULL, если сегмент задан неверно. */
const S_ModbusFieldDesc *ModbusMap_GetFields(E_ModbusMapSegment segment, uint16_t *count);

// =========================================================================
// Экземпляр карты: привязка к таблице + переменные алгоритма
// =========================================================================

/* Состояние карты. Экземпляр один — stModbusMap в main.c.
   Поля in_* / out_* строятся из тех же X-списков: добавили строку в список —
   переменная сразу появилась и здесь, и в Apply/Publish, и в дескрипторах. */
typedef struct {
    S_ModbusSlaveTable *table;

    /* VAR_INPUT алгоритма: уставки и команды, пришедшие от SCADA.
       Заполняет ModbusMap_Apply(), алгоритм их только читает. */
#define MODBUS_VAR_IN(type, name, desc) type in_##name;
    MODBUS_HOLDING_REAL_LIST(MODBUS_VAR_IN)
    MODBUS_HOLDING_INT_LIST(MODBUS_VAR_IN)
#undef MODBUS_VAR_IN
/* Биты в программе — bool, в таблице — uint8_t. */
#define MODBUS_VAR_IN_BIT(type, name, desc) bool in_##name;
    MODBUS_COIL_LIST(MODBUS_VAR_IN_BIT)
#undef MODBUS_VAR_IN_BIT

    /* VAR_OUTPUT алгоритма: результаты. Пишет алгоритм,
       ModbusMap_Publish() переносит их в таблицу. */
#define MODBUS_VAR_OUT(type, name, desc) type out_##name;
    MODBUS_INPUT_REAL_LIST(MODBUS_VAR_OUT)
    MODBUS_INPUT_INT_LIST(MODBUS_VAR_OUT)
#undef MODBUS_VAR_OUT
#define MODBUS_VAR_OUT_BIT(type, name, desc) bool out_##name;
    MODBUS_CONTACT_LIST(MODBUS_VAR_OUT_BIT)
#undef MODBUS_VAR_OUT_BIT

    /* Диагностика карты (удобно смотреть в Live Watch). */
    uint32_t cycle_count;    /* сколько раз отработал ModbusMap_Publish */
    uint32_t apply_count;    /* сколько раз принимались уставки от SCADA */
} S_ModbusMap;

/* Привязать карту к таблице, обнулить переменные и записать тестовое число
   в последний регистр holding (по нему видно, что связь с SCADA есть).
   Вызывать после ModbusTable_Init(), до vTaskStartScheduler(). */
void ModbusMap_Init(S_ModbusMap *map, S_ModbusSlaveTable *table);

/* SCADA -> алгоритм: прочитать уставки и команды из holding/coils в in_*.
   Мьютекс таблицы берётся внутри. Вызывать перед алгоритмом. */
void ModbusMap_Apply(S_ModbusMap *map);

/* Алгоритм -> SCADA: перенести out_* в input/contacts, обновить счётчик
   циклов. Мьютекс таблицы берётся внутри. Вызывать после алгоритма. */
void ModbusMap_Publish(S_ModbusMap *map);

#endif /* USER_MODBUS_MODBUS_MAP_H_ */
