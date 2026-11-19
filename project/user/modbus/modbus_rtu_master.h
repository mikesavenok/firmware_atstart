/*
 * modbus_rtu_master.h
 *
 * КАРКАС следующего этапа: Modbus RTU Master на том же порту RS-485 (USART1).
 *
 * ПЛК сможет попеременно работать Master'ом: например, опрашивать частотный
 * преобразователь или другой прибор. Физический уровень тот же — S_ComPort.
 */

#ifndef USER_MODBUS_MODBUS_RTU_MASTER_H_
#define USER_MODBUS_MODBUS_RTU_MASTER_H_

#include "port/com_port.h"
#include <stdbool.h>
#include <stdint.h>

/* Сколько ждём ответа от подчинённого устройства по умолчанию, мс. */
#define MODBUS_RTU_MASTER_TIMEOUT_MS 200

/* Ответ прибора — полный кадр RTU (адрес + PDU + CRC), максимум 256 байт. */
#define MODBUS_RTU_MASTER_RX_SIZE 256

_Static_assert(MODBUS_RTU_MASTER_RX_SIZE <= COM_PORT_BUF_SIZE,
               "master response must fit into ComPort buffers");

/* Состояние мастера на линии RS-485. */
typedef struct {
    S_ComPort *port;            /* тот же физический порт, что и у slave */

    /* Принятый ответ прибора: адрес(1) + PDU + CRC(2) — ровно так, как пришёл из линии.
       Мастер НЕ пишет в S_ModbusSlaveTable: значения по сегментам раскладывает
       вызывающий код, иначе опрос частотника затрёт регистры ПЛК, которые читает SCADA. */
    uint8_t rx_frame[MODBUS_RTU_MASTER_RX_SIZE];
    uint16_t rx_len;            /* длина ответа в rx_frame (0 — ответа нет) */

    uint32_t timeout_ms;        /* сколько ждать ответа от прибора */
    uint32_t total_requests;    /* сколько запросов отправлено */
    uint32_t timeouts;          /* сколько раз прибор не ответил */
    uint8_t last_error;         /* код последней ошибки (0 — ошибок нет) */
} S_ModbusRtuMaster;

/* Привязать мастер к порту. Вызывать после ComPort_Init(). */
void ModbusRtuMaster_Init(S_ModbusRtuMaster *master, S_ComPort *port, uint32_t timeout_ms);

/*
 * КАРКАС: отправить PDU подчинённому устройству и дождаться ответа.
 * Пока не реализовано — возвращает false.
 *
 * Контракт для следующего этапа (заголовок менять не придётся):
 *   - результат НЕ попадает в S_ModbusSlaveTable. Принятый кадр лежит в
 *     master->rx_frame, PDU ответа начинается с master->rx_frame[1] и занимает
 *     master->rx_len - 3 байт;
 *   - приёмный буфер порта функция освобождает сама (ComPort_ReleaseFrame)
 *     и до отправки, и после разбора ответа, иначе rx_frame_busy останется true
 *     и следующие кадры будут отбрасываться;
 *   - куда положить прочитанные значения, решает вызывающий код.
 */
bool ModbusRtuMaster_SendRequest(S_ModbusRtuMaster *master, uint8_t slave_id,
                                 const uint8_t *pdu, uint16_t pdu_len);

#endif /* USER_MODBUS_MODBUS_RTU_MASTER_H_ */
