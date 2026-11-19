/*
 * modbus_tcp_slave.c
 *
 * КАРКАС сервера Modbus TCP (порт 502) поверх LwIP. Реализация — следующий этап.
 * Разбор PDU уже готов в modbus_table.c, поэтому серверу останется только
 * снять 7 байт MBAP, вызвать ModbusTable_ProcessPdu() и отправить ответ.
 */

#include "modbus/modbus_tcp_slave.h"

// =========================================================================
// Инициализация сервера
// =========================================================================
void ModbusTcpSlave_Init(S_ModbusTcpSlave *slave, S_ModbusSlaveTable *table, uint8_t unit_id)
{
    // Как и в остальных модулях: без структуры работать не с чем
    if (slave == NULL) {
        return;
    }

    slave->table = table;         // общая таблица (её же использует RTU)
    slave->listen_conn = NULL;    // сокеты появятся при старте задачи
    slave->client_conn = NULL;

    slave->rx_len = 0;
    slave->port = MODBUS_TCP_PORT;
    slave->unit_id = unit_id;
    slave->is_started = false;
    slave->total_requests = 0;
}

// =========================================================================
// Задача сервера (каркас)
// =========================================================================
void ModbusTcpSlave_Task(void *pvParameters)
{
    S_ModbusTcpSlave *slave = (S_ModbusTcpSlave *)pvParameters;

    if (slave == NULL) {
        vTaskDelete(NULL); // без структуры работать не с чем
        return;
    }

    /*--- ЗАГОТОВКА ЭТАПА «Modbus TCP» -------------------------------------
      Здесь будет:
        1) slave->listen_conn = netconn_new(NETCONN_TCP);
           netconn_bind(slave->listen_conn, IP_ADDR_ANY, MODBUS_TCP_PORT);
           netconn_listen(slave->listen_conn);
           slave->is_started = true;
        2) бесконечный цикл:
           slave->client_conn = netconn_accept(slave->listen_conn);
           приём и склейка потока (см. «ВАЖНО» ниже) -> целый кадр в slave->rx_buf;
           проверка MBAP: протокол (байты 2..3) == 0, длина (4..5) == rx_len - 6;
           проверка unit id (байт 6): принимаем свой ИЛИ MODBUS_TCP_UNIT_ID_ANY
           (0xFF), ИЛИ MODBUS_TCP_UNIT_ID_ZERO (0x00) — именно эти значения
           по умолчанию шлют Modbus Poll, часть SCADA и шлюзов;
           len = ModbusTable_ProcessPdu(slave->table, &slave->rx_buf[7],
                                        rx_len - MODBUS_TCP_MBAP_SIZE,
                                        &slave->tx_buf[7], MODBUS_PDU_MAX_SIZE);
           собрать MBAP в slave->tx_buf: номер транзакции и unit id ОБЯЗАТЕЛЬНО
           из запроса (клиент сверяет их со своими и выбрасывает «чужие» ответы),
           длина = 1 + len; отправить всё одним netconn_write();
           slave->total_requests++;
        3) при разрыве: netconn_close(netconn) и netconn_delete(netconn).

      ВАЖНО, отличие от RTU: TCP — поток, границ кадра в нём нет.
        - netconn_recv() может отдать половину кадра, полтора кадра или сразу
          несколько запросов (pipelining у быстрой SCADA);
        - один вызов recv возвращает netbuf, а внутри может лежать цепочка pbuf:
          копировать надо в цикле по netbuf_next(), а не одним memcpy;
        - поэтому копим принятое в slave->rx_buf и работаем как с очередью:
          пока rx_len < 7 — заголовка нет, ждём ещё; дальше берём длину из MBAP
          (байты 4..5, она считается от unit id) и ждём, пока в буфере не
          наберётся 6 + length байт;
        - обработав кадр, сдвигаем остаток (memmove) в начало rx_buf и
          продолжаем разбор в том же цикле — иначе при двух запросах в одном
          пакете второй потеряется и SCADA будет видеть «пропавшие» опросы;
        - length — недоверенное число от клиента: если length < 2 или
          6 + length > MODBUS_TCP_BUF_SIZE, закрываем соединение, а не пишем
          за границу буфера.
      Пока задача просто стоит на месте, чтобы каркас собирался и не занимал CPU. */

    for (;;)
    {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
