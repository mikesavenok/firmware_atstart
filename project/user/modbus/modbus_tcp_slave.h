/*
 * modbus_tcp_slave.h
 *
 * Сервер Modbus TCP на порту 502 поверх LwIP (netconn API).
 * Одновременно обслуживается до MODBUS_TCP_MAX_CLIENTS клиентов (SCADA +
 * панель Weintek + резерв): пул из стольких же задач-слотов, каждая ждёт
 * подключения в netconn_accept() на общем слушающем сокете и дальше работает
 * только со своим клиентом. select/poll не нужен — задача спит в accept/recv.
 *
 * Буфер 260 байт на слот = 7 байт заголовка MBAP + максимум 253 байта PDU.
 * Данные берём из той же S_ModbusSlaveTable, что и RTU — таблица одна на всё
 * (мьютекс внутри ModbusTable_ProcessPdu), поэтому слоты друг другу не мешают.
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

/* Сколько клиентов обслуживаем одновременно: SCADA + панель Weintek + резерв
   под отладку/Modbus Poll. Каждый слот — отдельная задача (512 слов стека) и
   собственные rx/tx буферы, поэтому рост константы стоит RAM: ~530 байт на слот
   в S_ModbusTcpSlave плюс 2 КБ стека задачи. Слушающий сокет один на всех. */
#define MODBUS_TCP_MAX_CLIENTS 3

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

/* Контекст одного клиентского слота: сокет, свои буферы кадров и счётчики.
   Задача слота работает только с этой структурой, поэтому клиенты не мешают
   друг другу; общими остаются listen-сокет, таблица и серверные счётчики. */
typedef struct {
    struct netconn *client_conn;    /* сокет клиента (NULL = слот свободен) */

    uint8_t rx_buf[MODBUS_TCP_BUF_SIZE]; /* принятый кадр: MBAP + PDU */
    uint8_t tx_buf[MODBUS_TCP_BUF_SIZE]; /* ответ: MBAP + PDU */
    uint16_t rx_len;                /* сколько байт уже накоплено в rx_buf */

    uint32_t total_requests;        /* сколько запросов обработал слот */
    int32_t  last_recv_err;         /* err_t, из-за которого закрыт клиент */
    int32_t  last_write_err;        /* err_t последнего неудачного ответа
                                       (ERR_VAL = ошибка вызова write) */
} S_ModbusTcpClient;

typedef struct S_ModbusTcpSlave S_ModbusTcpSlave;

/* Параметры рабочей задачи слота. Передаётся в xTaskCreate как pvParameters,
   поэтому структура живёт в сервере и не может быть локальной. */
typedef struct {
    S_ModbusTcpSlave *server;       /* общий сервер (listen-сокет и таблица) */
    uint8_t slot_index;             /* индекс в server->clients[] */
} S_ModbusTcpWorkerParam;

/* Состояние сервера Modbus TCP. */
struct S_ModbusTcpSlave {
    S_ModbusSlaveTable *table;      /* общая таблица данных (одна с RTU) */

    struct netconn *listen_conn;    /* сокет сервера: общий для всех слотов */
    uint16_t port;                  /* обычно MODBUS_TCP_PORT */
    uint8_t unit_id;                /* unit id, на который отвечаем */
    bool is_started;                /* listen-сокет уже создан и слушает порт */

    S_ModbusTcpClient clients[MODBUS_TCP_MAX_CLIENTS]; /* клиентские слоты */
    S_ModbusTcpWorkerParam worker_params[MODBUS_TCP_MAX_CLIENTS]; /* для xTaskCreate */

    /* --- Диагностика для Live Watch -------------------------------------------
       Если клиент не получает ответ, по этим счётчикам сразу видно, на каком
       шаге застряли: accept не срабатывает (accept_count не растёт) или
       соединение принимается и тут же рвётся (accept_count растёт, а
       clients[n].last_recv_err != 0). Модуль отчёта в Modbus/SCADA не входит. */
    uint32_t accept_count;          /* сколько соединений принято accept'ом */
    uint32_t accepted_errors;       /* отказ accept (ERR_MEM от пулов и т.п.) */
    uint32_t client_close_count;    /* сколько клиентских сокетов закрыто */
    int32_t  last_accept_err;       /* err_t последнего неудачного accept */
};

/* Привязать сервер к общей таблице. Вызывать после ModbusTable_Init(). */
void ModbusTcpSlave_Init(S_ModbusTcpSlave *slave, S_ModbusSlaveTable *table, uint8_t unit_id);

/* Задача слота: pvParameters — указатель на S_ModbusTcpWorkerParam
   (лежит в slave->worker_params[]). Задач столько же, сколько слотов; сам
   слушающий сокет поднимает слот 0, остальные ждут флага is_started.
   Не возвращается. */
void ModbusTcpSlave_Task(void *pvParameters);

#endif /* USER_MODBUS_MODBUS_TCP_SLAVE_H_ */
