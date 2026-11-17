#include "modbus/modbus_rtu.h"
#include "wk_dma.h"
#include <string.h> // Для memcpy

// =========================================================================
// 1. Инициализация порта RS-485
// =========================================================================
void Modbus_Port_Init(S_ModbusPort *port, usart_type *usart,
                      dma_channel_type *dma_rx, dma_channel_type *dma_tx,
                      uint32_t dma_tx_flag)
{
    // Сохраняем переданные настройки в нашу структуру
    port->usart = usart;
    port->dma_rx = dma_rx;
    port->dma_tx = dma_tx;
    port->dma_tx_flag = dma_tx_flag;
    port->rx_len = 0;

    // [FreeRTOS] Создаем "будильник" (бинарный семафор) для задачи связи
    port->rx_sem = xSemaphoreCreateBinary();

    // Подготавливаем адреса в виде простых чисел для передачи в DMA:
    uint32_t uart_data_addr = (uint32_t)&(usart->dt);   // Адрес регистра данных UART
    uint32_t rx_buffer_addr = (uint32_t)&port->rx_buf[0]; // Адрес 0-й ячейки приемного массива

    // [Artery BSP] Выключаем канал передачи DMA при старте (его включила заглушка в main.c),
    // чтобы он включался только в момент реальной отправки ответа
    dma_channel_enable(port->dma_tx, FALSE);

    // [Artery BSP] Выключаем канал DMA приема, настраиваем адреса и включаем обратно
    dma_channel_enable(port->dma_rx, FALSE);
    wk_dma_channel_config(port->dma_rx, uart_data_addr, rx_buffer_addr, MODBUS_BUF_SIZE);
    dma_channel_enable(port->dma_rx, TRUE);

    // [Artery BSP] Разрешаем блоку USART работать с DMA и ловить паузу в линии (IDLE)
    usart_dma_receiver_enable(port->usart, TRUE);
    usart_dma_transmitter_enable(port->usart, TRUE);
    usart_interrupt_enable(port->usart, USART_IDLE_INT, TRUE);
}

// =========================================================================
// 2. Обработчик прерывания по тишине в линии (IDLE)
// =========================================================================
void Modbus_Port_IRQHandler(S_ModbusPort *port)
{
    // [Artery BSP] Проверяем, сработал ли именно флаг тишины IDLE
    if (usart_flag_get(port->usart, USART_IDLEF_FLAG) != RESET)
    {
        // По инструкции на AT32 флаг IDLE сбрасывается чтением двух регистров по очереди.
        // Кладем прочитанное в переменную dummy, чтобы компилятор не ругался на неиспользуемый код:
        uint32_t dummy;
        dummy = port->usart->sts;
        dummy = port->usart->dt;
        (void)dummy;

        // [Artery BSP] Останавливаем DMA приема, чтобы посчитать принятые байты
        dma_channel_enable(port->dma_rx, FALSE);

        // Узнаем, сколько свободных ячеек осталось в массиве из 256
        uint16_t free_bytes = dma_data_number_get(port->dma_rx);
        port->rx_len = MODBUS_BUF_SIZE - free_bytes;

        // [Artery BSP] Возвращаем счетчик на 256 и снова запускаем прием для следующего пакета
        dma_data_number_set(port->dma_rx, MODBUS_BUF_SIZE);
        dma_channel_enable(port->dma_rx, TRUE);

        // Если принят хотя бы 1 байт и семафор создан — будим задачу FreeRTOS
        if (port->rx_len > 0)
        {
            if (port->rx_sem != NULL)
            {
                BaseType_t need_switch = pdFALSE;
                // [FreeRTOS] Нажимаем "будильник" из прерывания
                xSemaphoreGiveFromISR(port->rx_sem, &need_switch);
                // [FreeRTOS] Просим сразу переключиться на проснувшуюся задачу
                portYIELD_FROM_ISR(need_switch);
            }
        }
    }
}

// =========================================================================
// 3. Отправка ответного пакета через DMA
// =========================================================================
void Modbus_Port_Send(S_ModbusPort *port, const uint8_t *data, uint16_t len)
{
    if (len == 0 || len > MODBUS_BUF_SIZE) {
        return;
    }

    // 1. Выключаем канал передачи DMA перед настройкой
    dma_channel_enable(port->dma_tx, FALSE);

    // 2. Сбрасываем все старые флаги этого канала DMA
    dma_flag_clear(port->dma_tx_flag);

    // 3. Копируем ответ в выходной буфер tx_buf
    memcpy(port->tx_buf, data, len);

    // 4. Настраиваем адреса и количество байт для отправки
    uint32_t uart_data_addr = (uint32_t)&(port->usart->dt);
    uint32_t tx_buffer_addr = (uint32_t)&port->tx_buf;
    wk_dma_channel_config(port->dma_tx, uart_data_addr, tx_buffer_addr, len);

    // 5. Запускаем отправку DMA
    dma_channel_enable(port->dma_tx, TRUE);

    // 6. Ждем окончания пересылки всех байтов из памяти в UART
    while (dma_flag_get(port->dma_tx_flag) == RESET)
    {
        // Ждем завершения DMA
    }
    dma_flag_clear(port->dma_tx_flag);
}

// =========================================================================
// 4. Расчет и проверка контрольной суммы CRC16 (ваш проверенный код)
// =========================================================================
uint16_t Modbus_CheckCRC(const uint8_t *buf, uint16_t len)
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

bool Modbus_CheckPacket(const uint8_t *buf, uint16_t len)
{
    // Минимальный пакет Modbus занимает 5 байт
    if (len < 5)
    {
        return false;
    }

    // Достаем два последних байта принятого пакета (CRC_Low и CRC_High)
    uint16_t crc_low  = (uint16_t)buf[len - 2];
    uint16_t crc_high = (uint16_t)buf[len - 1];
    uint16_t received_crc = (crc_high << 8) | crc_low;

    // Считаем контрольную сумму для всех байт, кроме последних двух
    uint16_t calculated_crc = Modbus_CheckCRC(buf, len - 2);

    if (received_crc == calculated_crc)
    {
        return true;
    }
    else
    {
        return false;
    }
}