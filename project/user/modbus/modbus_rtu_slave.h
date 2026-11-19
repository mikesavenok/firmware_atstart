/*
 * modbus_rtu_slave.h
 *
 * Слой Modbus RTU Slave: сетевой адрес, CRC16 и передача PDU в общую таблицу.
 * Работает поверх S_ComPort (обычно USART1) и S_ModbusSlaveTable.
 */

#ifndef USER_MODBUS_MODBUS_RTU_SLAVE_H_
#define USER_MODBUS_MODBUS_RTU_SLAVE_H_

#include "port/com_port.h"
#include "modbus/modbus_table.h"
#include <stdbool.h>
#include <stdint.h>

/* Полный кадр RTU (ADU): адрес(1) + PDU(до 253) + CRC(2) = максимум 256 байт.
   Это же и размер буфера порта (COM_PORT_BUF_SIZE), поэтому наш ответ всегда
   проходит через ComPort_Send() — он молча отбрасывает всё длиннее буфера. */
#define MODBUS_RTU_MAX_FRAME 256

_Static_assert(MODBUS_RTU_MAX_FRAME <= COM_PORT_BUF_SIZE,
               "RTU frame must fit into ComPort buffers");

/* Устройство Modbus RTU Slave (наш ПЛК на линии RS-485). */
typedef struct {
    uint8_t slave_id;                 /* сетевой адрес ПЛК (например, 1) */
    S_ComPort *port;                  /* указатель на физический порт */
    S_ModbusSlaveTable *table;        /* указатель на общую таблицу данных */

    /* Готовый кадр ответа собираем здесь, чтобы не держать 256 байт на стеке задачи */
    uint8_t tx_frame[MODBUS_RTU_MAX_FRAME];

    /* Счётчики для отладки */
    uint32_t total_requests;          /* сколько кадров было адресовано нам и с верным CRC */
    uint32_t broadcast_requests;      /* сколько широковещательных запросов пришло (ответа нет) */
    uint32_t crc_errors;              /* сколько кадров пришло с битой контрольной суммой */
} S_ModbusRtuSlave;

/* Привязать slave к порту и таблице. Вызывать после ComPort_Init() и ModbusTable_Init(). */
void ModbusRtuSlave_Init(S_ModbusRtuSlave *slave, S_ComPort *port,
                         S_ModbusSlaveTable *table, uint8_t id);

/* Разобрать принятый кадр (адрес + PDU + CRC): если кадр адресован нам — отправить
   ответ, если широковещательный (адрес 0) — выполнить запись без ответа. */
void ModbusRtuSlave_ProcessRequest(S_ModbusRtuSlave *slave, const uint8_t *frame, uint16_t len);

/* CRC16 Modbus (полином 0xA001). Пригодится и мастеру на этом же порту. */
uint16_t Modbus_CRC16(const uint8_t *buf, uint16_t len);

/* Проверить, что последние два байта кадра — правильный CRC16. */
bool Modbus_CRC16_Check(const uint8_t *buf, uint16_t len);

#endif /* USER_MODBUS_MODBUS_RTU_SLAVE_H_ */
