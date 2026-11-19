/*
 * modbus_tcp_slave.c
 *
 * Сервер Modbus TCP (порт 502) поверх LwIP: netconn API, один клиент за раз.
 * Задача принимает поток байт, склеивает из него кадры MBAP + PDU, отдаёт PDU
 * в общую таблицу (ModbusTable_ProcessPdu) и отправляет ответ одним write.
 */

#include "modbus/modbus_tcp_slave.h"
#include "lwip/netif.h" // netif_default/netif_is_link_up — реакция на обрыв кабеля
#include <string.h> // Для memcpy/memmove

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
    slave->accept_count = 0;
    slave->accepted_errors = 0;
    slave->client_close_count = 0;
    slave->last_accept_err = 0;
    slave->last_recv_err = 0;
    slave->last_write_err = 0;
}

// =========================================================================
// Закрыть соединение с клиентом и обнулить приёмный буфер
// =========================================================================
static void modbus_tcp_close_client(S_ModbusTcpSlave *slave)
{
    if (slave->client_conn != NULL)
    {
        netconn_close(slave->client_conn);
        netconn_delete(slave->client_conn);
        slave->client_conn = NULL;
        slave->client_close_count++;
    }

    slave->rx_len = 0;
}

// =========================================================================
// Отправить клиенту весь кадр ответа
//
// ВАЖНО: netconn_write() здесь использовать нельзя. С заданным send_timeout
// (netconn_set_sendtimeout) LwIP пишет неблокирующе и требует, чтобы вызывающий
// передал ненулевой bytes_written; макрос netconn_write() подставляет NULL,
// поэтому netconn_write_partly() сразу возвращает ERR_VAL и НИЧЕГО не отправляет
// (api_lib.c, netconn_write_vectors_partly). В результате клиент получал FIN без
// ответа. Пишем через netconn_write_partly(): он сообщает, сколько байт реально
// легло в TCP-буфер отправки, а остаток (клиент медленно читает, окно закрыто)
// досылаем порциями до MODBUS_TCP_SEND_TIMEOUT_MS.
// =========================================================================
static err_t modbus_tcp_send_all(S_ModbusTcpSlave *slave, const uint8_t *data, size_t len)
{
    size_t sent = 0;
    uint32_t waited_ms = 0;

    while (sent < len)
    {
        size_t written = 0;
        err_t err = netconn_write_partly(slave->client_conn, &data[sent], len - sent,
                                         NETCONN_COPY, &written);

        sent += written;
        if (sent >= len)
        {
            break; // весь ответ ушёл в TCP-буфер отправки
        }

        // ERR_OK с written < len — окно TCP ещё не пустило остаток;
        // ERR_WOULDBLOCK/ERR_MEM — в буфер отправки сейчас не влезает ничего.
        // Всё остальное (ERR_CONN, ERR_CLSD, ERR_RTE, ERR_ARG...) — обрыв.
        if (err != ERR_OK && err != ERR_WOULDBLOCK && err != ERR_MEM)
        {
            return err;
        }

        if (waited_ms >= MODBUS_TCP_SEND_TIMEOUT_MS)
        {
            return ERR_TIMEOUT; // клиент так и не прочитал — соединение в мусор
        }

        vTaskDelay(pdMS_TO_TICKS(MODBUS_TCP_SEND_RETRY_MS));
        waited_ms += MODBUS_TCP_SEND_RETRY_MS;
    }

    return ERR_OK;
}

// =========================================================================
// Задача сервера Modbus TCP
// =========================================================================
void ModbusTcpSlave_Task(void *pvParameters)
{
    S_ModbusTcpSlave *slave = (S_ModbusTcpSlave *)pvParameters;
    struct netbuf *buf;
    struct netconn *new_conn;
    err_t err;
    uint16_t frame_len;
    uint16_t protocol_id;
    uint16_t length;
    uint16_t pdu_out_len;
    uint8_t unit_id;
    uint32_t idle_ms;
    bool keep_client;

    if (slave == NULL) {
        vTaskDelete(NULL); // без структуры работать не с чем
        return;
    }

    // --- Слушающий сокет на порту 502 --------------------------------------
    // Памяти под сокет может не быть сразу после старта — пробуем, пока не выйдет
    for (;;)
    {
        slave->listen_conn = netconn_new(NETCONN_TCP);
        if (slave->listen_conn != NULL)
        {
            err = netconn_bind(slave->listen_conn, IP_ADDR_ANY, slave->port);
            if (err == ERR_OK)
            {
                err = netconn_listen(slave->listen_conn);
            }
            if (err == ERR_OK)
            {
                slave->is_started = true;
                break;
            }

            netconn_delete(slave->listen_conn);
            slave->listen_conn = NULL;
        }

        vTaskDelay(pdMS_TO_TICKS(1000));
    }

    // --- Основной цикл: клиент за клиентом ---------------------------------
    for (;;)
    {
        // Задача спит внутри netconn_accept(), пока кто-нибудь не подключится
        new_conn = NULL;
        err = netconn_accept(slave->listen_conn, &new_conn);
        if (err != ERR_OK || new_conn == NULL)
        {
            // ERR_MEM здесь = LwIP не смог выделить netconn/сокет под нового
            // клиента (пулы MEMP_NUM_NETCONN/TCP_PCB) — смотрим в Live Watch
            slave->accepted_errors++;
            slave->last_accept_err = (int32_t)err;
            vTaskDelay(pdMS_TO_TICKS(100)); // не крутимся вхолостую
            continue;
        }
        slave->accept_count++;

        slave->client_conn = new_conn;
        slave->rx_len = 0;

        // Таймауты ставим сразу после accept: без них обрыв кабеля (полуоткрытый
        // сокет без FIN/RST) вешает задачу в netconn_recv() навсегда
        netconn_set_recvtimeout(slave->client_conn, MODBUS_TCP_RECV_TIMEOUT_MS);
        netconn_set_sendtimeout(slave->client_conn, MODBUS_TCP_SEND_TIMEOUT_MS);
        idle_ms = 0;

        // --- Обслуживаем клиента до разрыва --------------------------------
        keep_client = true;
        while (keep_client)
        {
            buf = NULL;
            err = netconn_recv(slave->client_conn, &buf);
            if (err == ERR_TIMEOUT)
            {
                // Кабель выдернули / PHY потерял линк: FIN или RST не придёт,
                // сокет останется полуоткрытым. Держать его до idle-таймаута
                // незачем — освобождаем единственный клиентский слот сразу,
                // чтобы после возврата кабеля SCADA подключилась заново.
                if ((netif_default == NULL) || !netif_is_link_up(netif_default))
                {
                    slave->last_recv_err = (int32_t)ERR_CONN;
                    break;
                }

                // Клиент молчит. Живой SCADA может опрашивать редко, поэтому
                // терпим MODBUS_TCP_IDLE_TIMEOUT_MS, а потом освобождаем сокет
                idle_ms += MODBUS_TCP_RECV_TIMEOUT_MS;
                if (idle_ms >= MODBUS_TCP_IDLE_TIMEOUT_MS)
                {
                    break; // похоже на полуоткрытое соединение — закрываем
                }
                continue;
            }
            if (err != ERR_OK || buf == NULL)
            {
                // Разрыв, сброс, нехватка памяти или пустой netbuf: при ERR_OK
                // и buf == NULL соединение уже закрыто (recv_tcp постит NULL при FIN)
                slave->last_recv_err = (int32_t)err;
                break;
            }
            idle_ms = 0;

            // ВАЖНО: TCP — поток, границ кадра в нём нет. Один netbuf может
            // содержать цепочку pbuf (полкадра, полтора кадра, несколько
            // запросов сразу), поэтому копируем в цикле по netbuf_next().
            do
            {
                void *data = NULL;
                uint16_t chunk_len = 0;

                netbuf_data(buf, &data, &chunk_len);
                if (chunk_len == 0)
                {
                    continue;
                }

                // Больше, чем влезает в буфер, не копим: клиент явно не по протоколу
                if (((uint32_t)slave->rx_len + chunk_len) > MODBUS_TCP_BUF_SIZE)
                {
                    keep_client = false;
                    break;
                }

                memcpy(&slave->rx_buf[slave->rx_len], data, chunk_len);
                slave->rx_len = (uint16_t)(slave->rx_len + chunk_len);
            }
            while (netbuf_next(buf) >= 0);

            netbuf_delete(buf); // netbuf освобождаем всегда

            // Разбираем всё, что накопилось: в один пакет может попасть
            // несколько запросов подряд (pipelining у быстрой SCADA)
            while (keep_client && slave->rx_len >= MODBUS_TCP_MBAP_SIZE)
            {
                protocol_id = (uint16_t)((slave->rx_buf[2] << 8) | slave->rx_buf[3]);
                length = (uint16_t)((slave->rx_buf[4] << 8) | slave->rx_buf[5]);

                // Заголовок — недоверенные данные: проверяем до любых вычислений
                if (protocol_id != 0 || length < 2 ||
                    ((uint32_t)6 + length) > MODBUS_TCP_BUF_SIZE)
                {
                    keep_client = false; // битый MBAP: соединение в мусор
                    break;
                }

                frame_len = (uint16_t)(6 + length);
                if (slave->rx_len < frame_len)
                {
                    break; // кадр пришёл не целиком — дочитываем в следующем recv
                }

                // Чужой unit id — кадр молча пропускаем (ответа не будет)
                unit_id = slave->rx_buf[6];
                if (unit_id == slave->unit_id ||
                    unit_id == MODBUS_TCP_UNIT_ID_ANY ||
                    unit_id == MODBUS_TCP_UNIT_ID_ZERO)
                {
                    pdu_out_len = ModbusTable_ProcessPdu(slave->table,
                                                         &slave->rx_buf[MODBUS_TCP_MBAP_SIZE],
                                                         (uint16_t)(frame_len - MODBUS_TCP_MBAP_SIZE),
                                                         &slave->tx_buf[MODBUS_TCP_MBAP_SIZE],
                                                         MODBUS_PDU_MAX_SIZE);

                    if (pdu_out_len > 0)
                    {
                        // MBAP ответа: номер транзакции и unit id берём из запроса
                        // (клиент сверяет их со своими и выбрасывает «чужие» ответы)
                        slave->tx_buf[0] = slave->rx_buf[0];
                        slave->tx_buf[1] = slave->rx_buf[1];
                        slave->tx_buf[2] = slave->rx_buf[2];
                        slave->tx_buf[3] = slave->rx_buf[3];
                        slave->tx_buf[4] = (uint8_t)((1 + pdu_out_len) >> 8);
                        slave->tx_buf[5] = (uint8_t)((1 + pdu_out_len) & 0xFF);
                        slave->tx_buf[6] = unit_id;

                        err = modbus_tcp_send_all(slave, slave->tx_buf,
                                                  (size_t)(MODBUS_TCP_MBAP_SIZE + pdu_out_len));
                        if (err != ERR_OK)
                        {
                            // Не смогли ответить (в т.ч. ERR_TIMEOUT — клиент не читает
                            // и окно закрыто): соединение в мусор, ждём нового клиента.
                            // last_write_err в Live Watch покажет причину (например ERR_VAL)
                            slave->last_write_err = (int32_t)err;
                            keep_client = false;
                            break;
                        }

                        slave->total_requests++;
                    }
                }

                // Сдвигаем остаток (возможно, уже следующий кадр) в начало буфера
                if (slave->rx_len > frame_len)
                {
                    memmove(slave->rx_buf, &slave->rx_buf[frame_len],
                            (size_t)(slave->rx_len - frame_len));
                }
                slave->rx_len = (uint16_t)(slave->rx_len - frame_len);
            }
        }

        modbus_tcp_close_client(slave);
    }
}
