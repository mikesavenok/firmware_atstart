#ifndef USER_MODBUS_RTU_H_
#define USER_MODBUS_RTU_H_

#include "at32f435_437_wk_config.h"
#include "FreeRTOS.h"
#include "semphr.h"
#include <stdbool.h> // Для стандартного типа bool (true / false)
#include <stdint.h>

#define MODBUS_BUF_SIZE 256 // Максимальная длина кадра по стандарту Modbus RTU

// Карточка (структура) одного аппаратного порта RS-485
typedef struct {
    usart_type *usart;                  // Указатель на железо (адрес блока USART1, 2 или 3)
    dma_channel_type *dma_rx;           // Указатель на канал DMA приема
    dma_channel_type *dma_tx;           // Указатель на канал DMA передачи
    uint32_t dma_tx_flag;               // Флаг завершения передачи этого канала DMA

    uint8_t rx_buf[MODBUS_BUF_SIZE];    // Массив (склад) для принятых байтов от DMA
    uint8_t tx_buf[MODBUS_BUF_SIZE];    // Массив (склад) для отправки ответа через DMA
    volatile uint16_t rx_len;           // Обычная переменная: длина принятого пакета

    SemaphoreHandle_t rx_sem;           // Указатель на семафор FreeRTOS ("будильник" для задачи)
} S_ModbusPort;

// Прототипы функций драйвера:
// Везде передаем указатель (S_ModbusPort *port), чтобы работать с оригиналом структуры
void Modbus_Port_Init(S_ModbusPort *port, usart_type *usart,
                      dma_channel_type *dma_rx, dma_channel_type *dma_tx,
                      uint32_t dma_tx_flag);

void Modbus_Port_IRQHandler(S_ModbusPort *port);

// const uint8_t *data — указатель только для ЧТЕНИЯ (защита от случайной перезаписи массива)
void Modbus_Port_Send(S_ModbusPort *port, const uint8_t *data, uint16_t len);

// Ваши проверенные функции CRC (переведены на стандартный тип bool вместо HAL_StatusTypeDef)
uint16_t Modbus_CheckCRC(const uint8_t *buf, uint16_t len);
bool Modbus_CheckPacket(const uint8_t *buf, uint16_t len);

#endif /* USER_MODBUS_RTU_H_ */