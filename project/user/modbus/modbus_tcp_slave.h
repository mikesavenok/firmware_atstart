/*
 * modbus_tcp_slave.h
 *
 * КАРКАС следующего этапа: сервер Modbus TCP на порту 502 поверх LwIP (netconn API).
 *
 * Буфер 260 байт = 7 байт заголовка MBAP + максимум 253 байта PDU.
 * Данные берём из той же S_ModbusSlaveTable, что и RTU — таблица одна на всё.
 */

#ifndef USER_MODBUS_MODBUS_TCP_SLAVE_H_
#define USER_MODBUS_MODBUS_TCP_SLAVE_H_

#include "FreeRTOS.h"
#include "lwip/api.h"
#include "modbus/modbus_table.h"
#include <stdbool.h>
#include <stdint.h>

/* Стандартный порт Modbus TCP. */
#define MODBUS_TCP_PORT 502

/* Заголовок MBAP: номер транзакции(2) + протокол(2) + длина(2) + unit id(1). */
#define MODBUS_TCP_MBAP_SIZE 7

/* Буфер на кадр: 7 байт заголовка + до 253 байт PDU (считаем, а не пишем 260 руками). */
#define MODBUS_TCP_BUF_SIZE (MODBUS_TCP_MBAP_SIZE + MODBUS_PDU_MAX_SIZE)

/* Unit id, который принимаем наравне со своим: его по умолчанию шлют Modbus Poll,
   часть SCADA и шлюзов («мне всё равно, какой адрес у устройства»).
   В Modbus TCP широковещания нет, поэтому 0xFF — это именно «любой адрес». */
#define MODBUS_TCP_UNIT_ID_ANY 0xFF

/* 0x00 шлют некоторые SCADA и шлюзы. Тоже принимаем: вреда нет — широковещания
   в Modbus TCP нет, а unit id в ответе мы возвращаем такой же, как в запросе. */
#define MODBUS_TCP_UNIT_ID_ZERO 0x00

/* Состояние сервера Modbus TCP. */
typedef struct {
    S_ModbusSlaveTable *table;      /* общая таблица данных (одна с RTU) */

    struct netconn *listen_conn;    /* сокет сервера: ждёт подключения клиента */
    struct netconn *client_conn;    /* сокет текущего клиента */

    uint8_t rx_buf[MODBUS_TCP_BUF_SIZE]; /* принятый кадр: MBAP + PDU */
    uint8_t tx_buf[MODBUS_TCP_BUF_SIZE]; /* ответ: MBAP + PDU */
    uint16_t rx_len;                /* сколько байт уже накоплено в rx_buf */

    uint16_t port;                  /* обычно MODBUS_TCP_PORT */
    uint8_t unit_id;                /* unit id, на который отвечаем */
    bool is_started;                /* сервер уже слушает порт */
    uint32_t total_requests;        /* сколько запросов обработано */
} S_ModbusTcpSlave;

/* Привязать сервер к общей таблице. Вызывать после ModbusTable_Init(). */
void ModbusTcpSlave_Init(S_ModbusTcpSlave *slave, S_ModbusSlaveTable *table, uint8_t unit_id);

/* Задача сервера: pvParameters — указатель на S_ModbusTcpSlave. Каркас. */
void ModbusTcpSlave_Task(void *pvParameters);

#endif /* USER_MODBUS_MODBUS_TCP_SLAVE_H_ */
