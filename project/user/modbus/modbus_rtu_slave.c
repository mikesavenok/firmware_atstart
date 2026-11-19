/*
 * modbus_rtu_slave.c
 *
 * Транспорт Modbus RTU: проверка сетевого адреса и CRC16, передача PDU в общую
 * таблицу, добавление CRC16 к ответу и отправка кадра через ComPort_Send().
 */

#include "modbus/modbus_rtu_slave.h"

// =========================================================================
// 1. Инициализация
// =========================================================================
void ModbusRtuSlave_Init(S_ModbusRtuSlave *slave, S_ComPort *port,
                         S_ModbusSlaveTable *table, uint8_t id)
{
    // Как и в ModbusTable_Init(): без структуры работать не с чем
    if (slave == NULL) {
        return;
    }

    slave->port = port;          // физический порт (USART1 + DMA)
    slave->table = table;        // общая таблица данных
    slave->slave_id = id;        // наш сетевой адрес в линии RS-485

    slave->total_requests = 0;
    slave->broadcast_requests = 0;
    slave->crc_errors = 0;
}

// =========================================================================
// 2. Разбор принятого кадра и отправка ответа
// =========================================================================
void ModbusRtuSlave_ProcessRequest(S_ModbusRtuSlave *slave, const uint8_t *frame, uint16_t len)
{
    // Проверяем, что нам вообще передали нормальные указатели
    if (slave == NULL || frame == NULL || slave->port == NULL || slave->table == NULL) {
        return;
    }

    // Самый короткий осмысленный кадр: адрес(1) + функция(1) + CRC(2)
    if (len < 4 || len > MODBUS_RTU_MAX_FRAME) {
        return;
    }

    // 1. Контрольная сумма: если не сошлась — кадр битый, молча выходим
    if (Modbus_CRC16_Check(frame, len) == false) {
        slave->crc_errors++; // фиксируем ошибку связи в статистике
        return;
    }

    // 2. Адрес: 0 — широковещательный запрос (выполняем, но не отвечаем),
    //    любой другой не наш — не вмешиваемся
    bool is_broadcast = (frame[0] == 0);
    if (is_broadcast == false && frame[0] != slave->slave_id) {
        return;
    }

    if (is_broadcast == false) {
        slave->total_requests++;
    }

    // 3. Отдаём «чистый» PDU (без адреса и CRC) в общую таблицу и получаем ответ.
    //    Ответ кладём со смещением 1 байт: нулевой байт кадра — это адрес.
    uint16_t pdu_len = ModbusTable_ProcessPdu(slave->table,
                                              &frame[1], (uint16_t)(len - 3),
                                              &slave->tx_frame[1],
                                              (uint16_t)(MODBUS_RTU_MAX_FRAME - 3));

    // Широковещательная запись уже применена в таблице, но ответ в линию не шлём
    // (так требует стандарт: на адрес 0 не отвечает никто)
    if (is_broadcast) {
        slave->broadcast_requests++;
        return;
    }

    if (pdu_len == 0) {
        return; // отвечать нечем
    }

    // 4. Собираем полный кадр: адрес + PDU + CRC16
    slave->tx_frame[0] = slave->slave_id;
    uint16_t frame_len = (uint16_t)(1 + pdu_len);

    uint16_t crc = Modbus_CRC16(slave->tx_frame, frame_len);
    slave->tx_frame[frame_len] = (uint8_t)(crc & 0xFF); // в RTU CRC идёт младшим байтом вперёд
    frame_len++;
    slave->tx_frame[frame_len] = (uint8_t)(crc >> 8);
    frame_len++;

    // 5. Отправляем через DMA (аппаратный DE переключится сам)
    ComPort_Send(slave->port, slave->tx_frame, frame_len);
}

// =========================================================================
// 3. Расчет и проверка контрольной суммы CRC16
// =========================================================================
uint16_t Modbus_CRC16(const uint8_t *buf, uint16_t len)
{
    uint16_t crc = 0xFFFF;

    for (uint16_t pos = 0; pos < len; pos++)
    {
        crc = crc ^ (uint16_t)buf[pos];

        for (int i = 0; i < 8; i++)
        {
            if ((crc & 0x0001) != 0)
            {
                crc = crc >> 1;
                crc = crc ^ 0xA001;
            }
            else
            {
                crc = crc >> 1;
            }
        }
    }
    return crc;
}

bool Modbus_CRC16_Check(const uint8_t *buf, uint16_t len)
{
    // Минимальный кадр RTU занимает 4 байта: адрес + функция + два байта CRC
    if (buf == NULL || len < 4)
    {
        return false;
    }

    // Достаем два последних байта принятого кадра (CRC_Low и CRC_High)
    uint16_t crc_low  = (uint16_t)buf[len - 2];
    uint16_t crc_high = (uint16_t)buf[len - 1];
    uint16_t received_crc = (uint16_t)((crc_high << 8) | crc_low);

    // Считаем контрольную сумму для всех байт, кроме последних двух
    uint16_t calculated_crc = Modbus_CRC16(buf, (uint16_t)(len - 2));

    return (received_crc == calculated_crc);
}
