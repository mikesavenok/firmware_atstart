#include "modbus/modbus_slave.h"
#include <string.h> // Для memset

// 1. Инициализация логики Modbus Slave
void ModbusSlave_Init(S_ModbusSlave *slave, S_ModbusPort *port, uint8_t id)
{
    slave->port = port;         // Сохраняем адрес нижнего уровня (USART1 + DMA)
    slave->slave_id = id;       // Задаем сетевой адрес ПЛК (например, 1)

    // [Стандартная библиотека Си] Заполняем нулями весь массив регистров (20 байт)
    memset(slave->registers, 0, sizeof(slave->registers));

    slave->total_requests = 0;
    slave->crc_errors = 0;
}

// 2. Разбор принятого запроса и отправка ответа
void ModbusSlave_ProcessRequest(S_ModbusSlave *slave, const uint8_t *data, uint16_t len)
{
    // Минимальный запрос от Modbus Poll (функции 03 или 06) всегда занимает 8 байт
    if (len < 8)
    {
        return;
    }

    // Проверяем, наш ли это сетевой адрес (0-й байт пакета)
    if (data[0] != slave->slave_id)
    {
        return;
    }

    // Проверяем контрольную сумму CRC16 (наша функция из modbus_rtu.c)
    if (Modbus_CheckPacket(data, len) == false)
    {
        slave->crc_errors++; // Фиксируем ошибку связи в статистику
        return;
    }

    // Пакет адресован нам и CRC сошелся — увеличиваем счетчик успешных запросов
    slave->total_requests++;

    uint8_t function_code = data[1];

    // =====================================================================
    // Функция 0x03: Чтение группы регистров (Read Holding Registers)
    // =====================================================================
    if (function_code == 0x03)
    {
        uint16_t start_reg = ((uint16_t)data[2] << 8) | data[3];
        uint16_t reg_count = ((uint16_t)data[4] << 8) | data[5];

        // Защита от выхода за пределы нашего массива из 10 регистров
        if ((start_reg + reg_count) > MB_REG_COUNT)
        {
            return;
        }

        uint8_t response[64]; // Временный буфер для сборки ответа
        response[0] = slave->slave_id;
        response[1] = 0x03;
        response[2] = (uint8_t)(reg_count * 2); // Количество байт данных

        // Упаковываем каждый 16-битный регистр в два байта (сначала старший, потом младший)
        for (uint16_t i = 0; i < reg_count; i++)
        {
            uint16_t val = slave->registers[start_reg + i];
            response[3 + i * 2] = (uint8_t)(val >> 8);
            response[4 + i * 2] = (uint8_t)(val & 0xFF);
        }

        uint16_t payload_len = 3 + (reg_count * 2);
        uint16_t crc = Modbus_CheckCRC(response, payload_len);

        // Дописываем CRC в конец пакета (младший байт вперед)
        response[payload_len]     = (uint8_t)(crc & 0xFF);
        response[payload_len + 1] = (uint8_t)(crc >> 8);

        // Отправляем собранный ответ через DMA (аппаратный DE переключится сам)
        Modbus_Port_Send(slave->port, response, payload_len + 2);
    }

    // =====================================================================
    // Функция 0x06: Запись одного регистра (Write Single Register)
    // =====================================================================
    else if (function_code == 0x06)
    {
        uint16_t reg_addr = ((uint16_t)data[2] << 8) | data[3];
        uint16_t reg_val  = ((uint16_t)data[4] << 8) | data[5];

        // Проверяем, что адрес попадает в нашу карту регистров
        if (reg_addr < MB_REG_COUNT)
        {
            slave->registers[reg_addr] = reg_val; // Записываем новое значение

            // По стандарту Modbus ответ на 0x06 — это точная копия (эхо) запроса
            Modbus_Port_Send(slave->port, data, len);
        }
    }
}