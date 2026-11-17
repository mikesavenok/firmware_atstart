#ifndef USER_MODBUS_SLAVE_H_
#define USER_MODBUS_SLAVE_H_

#include <stdint.h>
#include "modbus/modbus_rtu.h"

// Карта регистров нашего ПЛК (адреса 0..9)
typedef enum {
    MB_REG_DI_STATE  = 0, // Регистр 0: Состояние 8 дискретных входов (биты 0..7)
    MB_REG_ADC_CH0   = 1, // Регистр 1: АЦП канал 0 (PA3)
    MB_REG_ADC_CH1   = 2, // Регистр 2: АЦП канал 1 (PA6)
    MB_REG_ADC_CH2   = 3, // Регистр 3: АЦП канал 2 (PB0)
    MB_REG_ADC_CH3   = 4, // Регистр 4: АЦП канал 3 (PB1)
    MB_REG_DO_STATE  = 5, // Регистр 5: Управление 4 дискретными выходами (биты 0..3)
    MB_REG_DAC_CH0   = 6, // Регистр 6: Задание ЦАП (0..4095)
    MB_REG_COUNT     = 10 // Общее количество регистров Holding Registers
} E_ModbusRegAddress;

// Главная структура устройства Modbus Slave
typedef struct {
    uint8_t slave_id;                   // Сетевой адрес ПЛК в сети RS-485 (например, 1)
    uint16_t registers[MB_REG_COUNT];   // Массив регистров (данные для Modbus Poll)
    S_ModbusPort *port;                 // Указатель на наш аппаратный порт (USART1 + DMA)

    // Счётчики диагностики (удобно смотреть в отладчике)
    uint32_t total_requests;            // Сколько всего корректных запросов обработано
    uint32_t crc_errors;                // Сколько пришло битых пакетов
} S_ModbusSlave;

// Прототипы функций
void ModbusSlave_Init(S_ModbusSlave *slave, S_ModbusPort *port, uint8_t id);
void ModbusSlave_ProcessRequest(S_ModbusSlave *slave, const uint8_t *data, uint16_t len);

#endif /* USER_MODBUS_SLAVE_H_ */