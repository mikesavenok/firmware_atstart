/*
 * modbus_tcp_slave.c
 *
 * Сервер Modbus TCP (порт 502) поверх LwIP: netconn API, пул задач-слотов.
 * Слушающий сокет один на всех (его создаёт слот 0), каждая задача слота спит
 * в netconn_accept() и, получив клиента, обслуживает его до разрыва.
 *
 * Файл разбит на короткие static-функции (правило проекта: вложенность не
 * глубже двух уровней, ранние выходы вместо «лестниц» if/else):
 *   modbus_tcp_start_listener     — создать listen-сокет на slave->port
 *   modbus_tcp_append_netbuf      — сложить чанки netbuf в rx_buf слота
 *   modbus_tcp_process_rx_buffer  — разобрать все полные кадры MBAP + PDU
 *   modbus_tcp_serve_client       — обслужить одного клиента до разрыва
 *   ModbusTcpSlave_Task           — accept-цикл слота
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
    slave->listen_conn = NULL;    // сокет появится в задаче слота 0
    slave->port = MODBUS_TCP_PORT;
    slave->unit_id = unit_id;
    slave->is_started = false;

    for (uint8_t i = 0; i < MODBUS_TCP_MAX_CLIENTS; i++)
    {
        S_ModbusTcpClient *client = &slave->clients[i];

        client->client_conn = NULL; // слот свободен
        client->rx_len = 0;
        client->total_requests = 0;
        client->last_recv_err = 0;
        client->last_write_err = 0;

        // Параметры задачи: сервер + номер слота. Указатель на элемент массива
        // внутри stModbusTcpSlave1 живёт столько же, сколько задача.
        slave->worker_params[i].server = slave;
        slave->worker_params[i].slot_index = i;
    }

    slave->accept_count = 0;
    slave->accepted_errors = 0;
    slave->client_close_count = 0;
    slave->last_accept_err = 0;
}

// =========================================================================
// Слушающий сокет на slave->port: создание, bind, listen
//
// Вызывается только из задачи слота 0 и только после старта планировщика
// (netconn_new() общается с tcpip-потоком. До vTaskStartScheduler() он просто
// заблокируется). Остальные слоты ждут slave->is_started, поэтому гонки за
// bind() нет. Памяти под сокет может не быть сразу — пробуем до успеха.
// =========================================================================
static void modbus_tcp_start_listener(S_ModbusTcpSlave *slave)
{
    err_t err;

    while (slave->is_started == false)
    {
        slave->listen_conn = netconn_new(NETCONN_TCP);
        if (slave->listen_conn == NULL)
        {
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }

        err = netconn_bind(slave->listen_conn, IP_ADDR_ANY, slave->port);
        if (err == ERR_OK)
        {
            // Backlog = число слотов: пока все задачи заняты, новые SYN ждут в
            // acceptmbox и не получают RST (иначе клиент видит отказ).
            err = netconn_listen_with_backlog(slave->listen_conn, MODBUS_TCP_MAX_CLIENTS);
        }

        if (err != ERR_OK)
        {
            netconn_delete(slave->listen_conn);
            slave->listen_conn = NULL;
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }

        slave->is_started = true;
    }
}

// =========================================================================
// Закрыть соединение слота и обнулить приёмный буфер
// =========================================================================
static void modbus_tcp_close_client(S_ModbusTcpSlave *server, S_ModbusTcpClient *client)
{
    if (client->client_conn != NULL)
    {
        netconn_close(client->client_conn);
        netconn_delete(client->client_conn);
        client->client_conn = NULL;
        server->client_close_count++;
    }

    client->rx_len = 0;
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
static err_t modbus_tcp_send_all(S_ModbusTcpClient *client, const uint8_t *data, size_t len)
{
    size_t sent = 0;
    size_t written;
    uint32_t waited_ms = 0;
    err_t err;

    while (sent < len)
    {
        written = 0;
        err = netconn_write_partly(client->client_conn, &data[sent], len - sent,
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
// Сложить все чанки netbuf в приёмный буфер слота
//
// TCP — поток: один netbuf может содержать цепочку pbuf (полкадра, полтора
// кадра, несколько запросов сразу), поэтому идём по netbuf_next().
// netbuf освобождает вызывающий (netbuf_delete) — здесь владение не меняется.
// false — данные не влезают в MODBUS_TCP_BUF_SIZE, клиент явно не по протоколу.
// =========================================================================
static bool modbus_tcp_append_netbuf(S_ModbusTcpClient *client, struct netbuf *buf)
{
    void *data;
    uint16_t chunk_len;
    bool fits;

    for (;;)
    {
        netbuf_data(buf, &data, &chunk_len);

        fits = ((uint32_t)client->rx_len + chunk_len) <= MODBUS_TCP_BUF_SIZE;
        if (chunk_len > 0 && fits == false)
        {
            return false;
        }

        if (chunk_len > 0)
        {
            memcpy(&client->rx_buf[client->rx_len], data, chunk_len);
            client->rx_len = (uint16_t)(client->rx_len + chunk_len);
        }

        if (netbuf_next(buf) < 0)
        {
            break; // это был последний чанк
        }
    }

    return true;
}

// =========================================================================
// Разобрать один полный кадр из начала rx_buf и ответить на него
//
// Вызывается, когда rx_len >= frame_len, поэтому границы уже проверены.
// false — ответ отправить не удалось, соединение нужно закрыть.
// =========================================================================
static bool modbus_tcp_process_frame(S_ModbusTcpSlave *server, S_ModbusTcpClient *client,
                                     uint16_t frame_len)
{
    uint8_t unit_id = client->rx_buf[6];
    uint16_t pdu_out_len;
    err_t err;

    // Чужой unit id — кадр молча пропускаем (ответа не будет)
    if (unit_id != server->unit_id &&
        unit_id != MODBUS_TCP_UNIT_ID_ANY &&
        unit_id != MODBUS_TCP_UNIT_ID_ZERO)
    {
        return true;
    }

    pdu_out_len = ModbusTable_ProcessPdu(server->table,
                                         &client->rx_buf[MODBUS_TCP_MBAP_SIZE],
                                         (uint16_t)(frame_len - MODBUS_TCP_MBAP_SIZE),
                                         &client->tx_buf[MODBUS_TCP_MBAP_SIZE],
                                         MODBUS_PDU_MAX_SIZE);
    if (pdu_out_len == 0)
    {
        return true; // ответа нет (например, PDU не влез в буфер)
    }

    // MBAP ответа: номер транзакции и unit id берём из запроса
    // (клиент сверяет их со своими и выбрасывает «чужие» ответы)
    client->tx_buf[0] = client->rx_buf[0];
    client->tx_buf[1] = client->rx_buf[1];
    client->tx_buf[2] = client->rx_buf[2];
    client->tx_buf[3] = client->rx_buf[3];
    client->tx_buf[4] = (uint8_t)((1 + pdu_out_len) >> 8);
    client->tx_buf[5] = (uint8_t)((1 + pdu_out_len) & 0xFF);
    client->tx_buf[6] = unit_id;

    err = modbus_tcp_send_all(client, client->tx_buf,
                              (size_t)(MODBUS_TCP_MBAP_SIZE + pdu_out_len));
    if (err != ERR_OK)
    {
        // В т.ч. ERR_TIMEOUT — клиент не читает и окно закрыто.
        // last_write_err в Live Watch покажет причину (например ERR_VAL)
        client->last_write_err = (int32_t)err;
        return false;
    }

    client->total_requests++;
    return true;
}

// =========================================================================
// Разобрать всё, что накопилось в rx_buf слота
//
// В один recv может попасть несколько запросов подряд (pipelining у быстрой
// SCADA) или неполный кадр — тогда ждём следующий recv.
// false — соединение в мусор (битый MBAP или не удалось ответить).
// =========================================================================
static bool modbus_tcp_process_rx_buffer(S_ModbusTcpSlave *server, S_ModbusTcpClient *client)
{
    uint16_t protocol_id;
    uint16_t length;
    uint16_t frame_len;

    while (client->rx_len >= MODBUS_TCP_MBAP_SIZE)
    {
        protocol_id = (uint16_t)((client->rx_buf[2] << 8) | client->rx_buf[3]);
        length = (uint16_t)((client->rx_buf[4] << 8) | client->rx_buf[5]);

        // Заголовок — недоверенные данные: проверяем до любых вычислений
        if (protocol_id != 0 || length < 2 ||
            ((uint32_t)6 + length) > MODBUS_TCP_BUF_SIZE)
        {
            return false;
        }

        frame_len = (uint16_t)(6 + length);
        if (client->rx_len < frame_len)
        {
            return true; // кадр пришёл не целиком — дочитываем в следующем recv
        }

        if (modbus_tcp_process_frame(server, client, frame_len) == false)
        {
            return false;
        }

        // Сдвигаем остаток (возможно, уже следующий кадр) в начало буфера
        if (client->rx_len > frame_len)
        {
            memmove(client->rx_buf, &client->rx_buf[frame_len],
                    (size_t)(client->rx_len - frame_len));
        }
        client->rx_len = (uint16_t)(client->rx_len - frame_len);
    }

    return true;
}

// =========================================================================
// Клиент молчит дольше таймаута recv: ждать его или закрывать слот
//
// false — соединение закрываем. Кабель выдернули / PHY потерял линк: FIN или
// RST не придёт, сокет останется полуоткрытым, поэтому слот освобождаем сразу —
// после возврата кабеля SCADA подключится заново. Живого клиента терпим
// MODBUS_TCP_IDLE_TIMEOUT_MS (редкий опрос — норма для SCADA).
// =========================================================================
static bool modbus_tcp_keep_idle_client(S_ModbusTcpClient *client, uint32_t *idle_ms)
{
    if ((netif_default == NULL) || !netif_is_link_up(netif_default))
    {
        client->last_recv_err = (int32_t)ERR_CONN;
        return false;
    }

    *idle_ms += MODBUS_TCP_RECV_TIMEOUT_MS;
    return (*idle_ms < MODBUS_TCP_IDLE_TIMEOUT_MS);
}

// =========================================================================
// Обслужить одного клиента до разрыва
//
// Таймауты recv/send ставим сразу после accept: без них обрыв кабеля
// (полуоткрытый сокет без FIN/RST) вешает задачу в netconn_recv() навсегда.
// =========================================================================
static void modbus_tcp_serve_client(S_ModbusTcpSlave *server, S_ModbusTcpClient *client)
{
    struct netbuf *buf;
    err_t err;
    uint32_t idle_ms = 0;
    bool frame_ok;

    netconn_set_recvtimeout(client->client_conn, MODBUS_TCP_RECV_TIMEOUT_MS);
    netconn_set_sendtimeout(client->client_conn, MODBUS_TCP_SEND_TIMEOUT_MS);

    for (;;)
    {
        buf = NULL;
        err = netconn_recv(client->client_conn, &buf);

        if (err == ERR_TIMEOUT && modbus_tcp_keep_idle_client(client, &idle_ms) == false)
        {
            return; // тишина дольше idle-таймаута или пропал линк
        }
        if (err == ERR_TIMEOUT)
        {
            continue; // клиент молчит, но ещё в пределах idle-таймаута
        }
        if (err != ERR_OK || buf == NULL)
        {
            // Разрыв, сброс, нехватка памяти или пустой netbuf: при ERR_OK
            // и buf == NULL соединение уже закрыто (recv_tcp постит NULL при FIN)
            client->last_recv_err = (int32_t)err;
            return;
        }
        idle_ms = 0;

        frame_ok = modbus_tcp_append_netbuf(client, buf);
        netbuf_delete(buf); // netbuf освобождаем всегда

        if (frame_ok == false)
        {
            return; // больше MODBUS_TCP_BUF_SIZE не копим: клиент не по протоколу
        }
        if (modbus_tcp_process_rx_buffer(server, client) == false)
        {
            return; // битый MBAP или не смогли ответить — слот в мусор
        }
    }
}

// =========================================================================
// Задача слота: принять клиента, обслужить, освободить слот
//
// pvParameters — S_ModbusTcpWorkerParam из slave->worker_params[].
// Слушающий сокет один на всех и создаётся слотом 0, поэтому задачи можно
// создавать в произвольном порядке и в любом количестве до MAX_CLIENTS.
// =========================================================================
void ModbusTcpSlave_Task(void *pvParameters)
{
    S_ModbusTcpWorkerParam *param = (S_ModbusTcpWorkerParam *)pvParameters;
    S_ModbusTcpSlave *server;
    S_ModbusTcpClient *client;
    struct netconn *new_conn;
    err_t err;

    if (param == NULL) {
        vTaskDelete(NULL); // параметры задачи потеряны — работать не с чем
        return;
    }

    server = param->server;
    if (server == NULL || param->slot_index >= MODBUS_TCP_MAX_CLIENTS) {
        vTaskDelete(NULL);
        return;
    }

    client = &server->clients[param->slot_index];

    // Модуль Init() до старта планировщика сокет не создаёт: netconn_new()
    // общается с tcpip-потоком и без планировщика заблокируется.
    if (param->slot_index == 0u)
    {
        modbus_tcp_start_listener(server);
    }
    while (server->is_started == false)
    {
        vTaskDelay(pdMS_TO_TICKS(20)); // ждём, пока слот 0 поднимет порт
    }

    for (;;)
    {
        // Задача спит внутри netconn_accept(), пока кто-нибудь не подключится.
        // На общем listen-сокете ждут все слоты: LwIP разбудит ровно одного,
        // остальные останутся ждать следующего клиента.
        new_conn = NULL;
        err = netconn_accept(server->listen_conn, &new_conn);
        if (err != ERR_OK || new_conn == NULL)
        {
            // ERR_MEM здесь = LwIP не смог выделить netconn/сокет под нового
            // клиента (пулы MEMP_NUM_NETCONN/TCP_PCB) — смотрим в Live Watch
            server->accepted_errors++;
            server->last_accept_err = (int32_t)err;
            vTaskDelay(pdMS_TO_TICKS(100)); // не крутимся вхолостую
            continue;
        }
        server->accept_count++;

        client->client_conn = new_conn;
        client->rx_len = 0;

        modbus_tcp_serve_client(server, client);
        modbus_tcp_close_client(server, client);
    }
}
