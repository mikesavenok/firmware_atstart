/*
 * modbus_table.h
 *
 * Общая таблица данных ПЛК, с которой работают и ModbusRtuSlave, и ModbusTCPSlave.
 *
 * Таблица повторяет модель функциональных блоков CODESYS: у каждого типа данных
 * свой отдельный сегмент, и все сегменты начинаются с индекса 0.
 *
 * Размеры сегментов выбраны строго по лимитам ОДНОГО пакета Modbus
 * (PDU не может быть больше 253 байт), поэтому каждый сегмент можно
 * прочитать или записать целиком за один запрос.
 */

#ifndef USER_MODBUS_MODBUS_TABLE_H_
#define USER_MODBUS_MODBUS_TABLE_H_

#include "FreeRTOS.h"
#include "semphr.h"
#include <stdbool.h>
#include <stdint.h>

/* Лимиты ПРОТОКОЛА на количество данных за одну операцию. Это ограничения
   размера PDU из стандарта Modbus Application Protocol V1.1b3, они не зависят
   от того, какой размер массива выбран в таблице. Держим их отдельными
   константами, чтобы не путать две разные ошибки:
   слишком большое количество -> 0x03 (Illegal Data Value),
   выход за границу массива  -> 0x02 (Illegal Data Address). */
#define MODBUS_MAX_READ_BITS        2000 /* 0x01/0x02: 2000 бит = 250 байт данных */
#define MODBUS_MAX_READ_REGISTERS   125  /* 0x03/0x04: 125 регистров = 250 байт */
#define MODBUS_MAX_WRITE_BITS       1968 /* 0x0F: 1968 бит = 246 байт данных */
#define MODBUS_MAX_WRITE_REGISTERS  123  /* 0x10: 123 регистра = 246 байт */

/* Сегмент 1: катушки (чтение 0x01, запись 0x05 / 0x0F).
   0x0F может записать максимум 1968 бит = 246 байт данных -> индексы 0..1967. */
#define MODBUS_COILS_COUNT             1968

/* Сегмент 2: дискретные входы (чтение 0x02).
   0x02 может прочитать максимум 2000 бит = 250 байт данных -> индексы 0..1999. */
#define MODBUS_DISCRETE_INPUTS_COUNT   2000

/* Сегмент 3: входные регистры (чтение 0x04).
   0x04 может прочитать максимум 125 регистров = 250 байт данных -> индексы 0..124. */
#define MODBUS_INPUT_REGISTERS_COUNT   125

/* Сегмент 4: регистры хранения (чтение 0x03, запись 0x06 / 0x10).
   0x10 может записать максимум 123 регистра = 246 байт данных -> индексы 0..122. */
#define MODBUS_HOLDING_REGISTERS_COUNT 123

/* Максимальный размер PDU (тело пакета Modbus без адреса и CRC/MBAP). */
#define MODBUS_PDU_MAX_SIZE 253

/* Номера стандартных функций Modbus, которые умеет таблица. */
typedef enum {
    MODBUS_FC_READ_COILS              = 0x01, /* чтение катушек */
    MODBUS_FC_READ_DISCRETE_INPUTS    = 0x02, /* чтение дискретных входов */
    MODBUS_FC_READ_HOLDING_REGISTERS  = 0x03, /* чтение регистров хранения */
    MODBUS_FC_READ_INPUT_REGISTERS    = 0x04, /* чтение входных регистров */
    MODBUS_FC_WRITE_SINGLE_COIL       = 0x05, /* запись одной катушки */
    MODBUS_FC_WRITE_SINGLE_REGISTER   = 0x06, /* запись одного регистра */
    MODBUS_FC_WRITE_MULTIPLE_COILS    = 0x0F, /* запись нескольких катушек */
    MODBUS_FC_WRITE_MULTIPLE_REGISTERS = 0x10 /* запись нескольких регистров */
} E_ModbusFunctionCode;

/* Коды исключений, которые таблица возвращает в ответ на плохой запрос. */
typedef enum {
    MODBUS_EX_ILLEGAL_FUNCTION     = 0x01, /* такой функции нет */
    MODBUS_EX_ILLEGAL_DATA_ADDRESS = 0x02, /* адрес/индекс за пределами сегмента */
    MODBUS_EX_ILLEGAL_DATA_VALUE   = 0x03  /* количество или значение недопустимо */
} E_ModbusExceptionCode;

/* Таблица данных ПЛК: 4 сегмента + мьютекс для доступа из разных задач. */
typedef struct {
    /* Сегмент 1: катушки. 0 = выключено, 1 = включено (одна ячейка = один бит). */
    uint8_t coils[MODBUS_COILS_COUNT];

    /* Сегмент 2: дискретные входы. Заполняется задачей опроса входов. */
    uint8_t discrete_inputs[MODBUS_DISCRETE_INPUTS_COUNT];

    /* Сегмент 3: входные регистры (только чтение по протоколу). */
    uint16_t input_registers[MODBUS_INPUT_REGISTERS_COUNT];

    /* Сегмент 4: регистры хранения (ПЛК хранит здесь уставки и результаты). */
    uint16_t holding_registers[MODBUS_HOLDING_REGISTERS_COUNT];

    /* Мьютекс FreeRTOS: пока одна задача читает/пишет таблицу, вторая ждёт.
       Создаётся в ModbusTable_Init(), до запуска планировщика. */
    SemaphoreHandle_t mutex;

    /* Счётчики для отладки (удобно смотреть в Live Watch). */
    uint32_t total_requests;   /* сколько PDU обработано */
    uint32_t exception_count;  /* сколько раз вернули ответ-исключение */
} S_ModbusSlaveTable;

/* Обнулить таблицу и создать мьютекс. Вызывать до vTaskStartScheduler(). */
void ModbusTable_Init(S_ModbusSlaveTable *table);

/* Захватить/отпустить мьютекс. true = таблица захвачена, можно работать. */
bool ModbusTable_Lock(S_ModbusSlaveTable *table);
void ModbusTable_Unlock(S_ModbusSlaveTable *table);

/*
 * Разобрать PDU запроса и собрать PDU ответа (без адреса и без CRC/MBAP).
 *
 * request       — указатель на первый байт PDU запроса (код функции);
 * request_len   — длина PDU запроса;
 * response      — куда сложить PDU ответа (буфер вызывающей стороны);
 * response_max  — сколько байт влезает в этот буфер.
 *
 * Возвращает длину PDU ответа или 0, если отвечать не нужно (битый запрос).
 * Функция сама берёт мьютекс таблицы на время работы.
 */
uint16_t ModbusTable_ProcessPdu(S_ModbusSlaveTable *table,
                                const uint8_t *request, uint16_t request_len,
                                uint8_t *response, uint16_t response_max);

#endif /* USER_MODBUS_MODBUS_TABLE_H_ */
