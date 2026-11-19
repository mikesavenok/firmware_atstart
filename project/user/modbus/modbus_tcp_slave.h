/*
 * modbus_tcp_slave.h
 *
 * Сервер Modbus TCP на порту 502 поверх LwIP (netconn API).
 * Пока обслуживается один клиент за раз (listen с нулевой очередью — так
 * и задумано: у Modbus TCP обычно одно подключение от SCADA/Modbus Poll).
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

/* Таймаут одного netconn_recv(): нужен обязательно (в lwipopts.h включён
   LWIP_SO_RCVTIMEO). Без него полуоткрытый сокет — клиент выдернул кабель или
   завис, FIN/RST не пришёл — вешает задачу навсегда, и новые подключения ПЛК
   не примет до перезагрузки по питанию. */
#define MODBUS_TCP_RECV_TIMEOUT_MS 5000

/* Сколько тишины терпим до принудительного закрытия. 10 с: медленная SCADA
   обычно опрашивает чаще, а после кратковременного обрыва кабеля слот
   освобождается за пару циклов recv (5 с каждый), а не за минуту. Если в
   системе есть клиент с паузой 20-30 с между опросами, значение нужно поднять
   (или закрывать соединение только по пропаже линка — эта реакция есть в
   modbus_tcp_slave.c и от этого таймаута не зависит). */
#define MODBUS_TCP_IDLE_TIMEOUT_MS 10000

/* Таймаут отправки (LWIP_SO_SNDTIMEO): если клиент перестал читать (окно 0,
   кабель выдернут), netconn_write() тоже не должен висеть вечно. */
#define MODBUS_TCP_SEND_TIMEOUT_MS 5000

/* Пауза между попытками досылки остатка ответа. С заданным send_timeout LwIP
   пишет неблокирующе: если TCP-окно клиента не вместило весь кадр, остаток
   досылаем мелкими порциями, пока не истечёт MODBUS_TCP_SEND_TIMEOUT_MS. */
#define MODBUS_TCP_SEND_RETRY_MS 10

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

    /* --- Диагностика для Live Watch -------------------------------------------
       Если клиент не получает ответ, по этим счётчикам сразу видно, на каком
       шаге застряли: accept не срабатывает (accept_count не растёт) или
       соединение принимается и тут же рвётся (accept_count растёт,
       last_recv_err != 0). Модуль отчёта в Modbus/SCADA не входит. */
    uint32_t accept_count;          /* сколько соединений принято accept'ом */
    uint32_t accepted_errors;       /* отказ accept (ERR_MEM от пулов и т.п.) */
    uint32_t client_close_count;    /* сколько клиентских сокетов закрыто */
    int32_t  last_accept_err;       /* err_t последнего неудачного accept */
    int32_t  last_recv_err;         /* err_t, из-за которого закрыт клиент */
    int32_t  last_write_err;        /* err_t последнего неудачного ответа (ERR_VAL = ошибка вызова write) */
} S_ModbusTcpSlave;

/* Привязать сервер к общей таблице. Вызывать после ModbusTable_Init(). */
void ModbusTcpSlave_Init(S_ModbusTcpSlave *slave, S_ModbusSlaveTable *table, uint8_t unit_id);

/* Задача сервера: pvParameters — указатель на S_ModbusTcpSlave. Не возвращается. */
void ModbusTcpSlave_Task(void *pvParameters);

#endif /* USER_MODBUS_MODBUS_TCP_SLAVE_H_ */
