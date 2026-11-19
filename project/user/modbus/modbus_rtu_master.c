/*
 * modbus_rtu_master.c
 *
 * КАРКАС мастера Modbus RTU — реализация будет на следующем этапе.
 * Физический уровень (S_ComPort), CRC16 и таблица уже готовы, поэтому
 * мастеру останется только собрать кадр и разобрать ответ.
 */

#include "modbus/modbus_rtu_master.h"
#include "modbus/modbus_rtu_slave.h" // там живут Modbus_CRC16() и Modbus_CRC16_Check()

// =========================================================================
// Инициализация мастера
// =========================================================================
void ModbusRtuMaster_Init(S_ModbusRtuMaster *master, S_ComPort *port, uint32_t timeout_ms)
{
    // Как и в остальных модулях: без структуры работать не с чем
    if (master == NULL) {
        return;
    }

    master->port = port;
    master->timeout_ms = (timeout_ms == 0) ? MODBUS_RTU_MASTER_TIMEOUT_MS : timeout_ms;
    master->rx_len = 0;
    master->total_requests = 0;
    master->timeouts = 0;
    master->last_error = 0;
}

// =========================================================================
// Отправка запроса подчинённому устройству (каркас)
// =========================================================================
bool ModbusRtuMaster_SendRequest(S_ModbusRtuMaster *master, uint8_t slave_id,
                                 const uint8_t *pdu, uint16_t pdu_len)
{
    if (master == NULL || pdu == NULL || pdu_len == 0) {
        return false;
    }

    /*--- ЗАГОТОВКА ЭТАПА «Modbus RTU Master» ------------------------------
      Здесь будет:
        1) освободить приёмный буфер от прошлого (опоздавшего или чужого) кадра:
           ComPort_ReleaseFrame(master->port), затем вычистить старый «будильник»:
           xSemaphoreTake(master->port->rx_sem, 0);
        2) собрать кадр: адрес + PDU + CRC16 (Modbus_CRC16() из modbus_rtu_slave.c);
        3) отправить его через ComPort_Send(master->port, ...);
        4) подождать ответ: xSemaphoreTake(master->port->rx_sem,
           pdMS_TO_TICKS(master->timeout_ms));
        5) проверить адрес и CRC (Modbus_CRC16_Check), СКОПИРОВАТЬ ответ из
           master->port->rx_buf в master->rx_frame вместе с rx_len и только потом
           вызвать ComPort_ReleaseFrame(master->port): после освобождения буфер
           снова отдаётся DMA и может быть затёрт следующим кадром. Если забыть
           ReleaseFrame — rx_frame_busy останется true и все следующие кадры
           будут уходить в счётчик rx_dropped.
           Значения по сегментам таблицы мастер не раскладывает: это делает
           вызывающий код, иначе опрос прибора затрёт регистры ПЛК.
      Пока функция ничего не отправляет и честно сообщает «не реализовано». */

    master->last_error = 1; // 1 = функция ещё не реализована
    (void)slave_id;
    return false;
}
