/*
 * com_port.c
 *
 * Драйвер одного порта RS-485: приём через DMA + прерывание IDLE, передача через DMA.
 * Про протокол (Modbus, KBus) здесь ничего не известно — только байты.
 *
 * Приём двухступенчатый: железо пишет в dma_rx_buf, а по паузе в линии (IDLE) кадр
 * копируется в rx_buf для задачи. Пока задача не вызовет ComPort_ReleaseFrame(),
 * новые кадры отбрасываются (растёт счётчик rx_dropped) — разбираемый кадр затереть нельзя.
 */

#include "port/com_port.h"
#include "wk_dma.h"
#include <string.h> // Для memcpy

// =========================================================================
// Внутренняя функция: записать настройки линии из структуры в железо
// =========================================================================
static void com_port_apply_line_settings(S_ComPort *port)
{
    // На время смены настроек USART выключаем, чтобы кадр не «поехал»
    usart_enable(port->usart, FALSE);

    usart_init(port->usart, port->baudrate, port->data_bits, port->stop_bits);
    usart_parity_selection_config(port->usart, port->parity);

    usart_enable(port->usart, TRUE);
}

// =========================================================================
// Внутренняя функция: взведён ли хоть один флаг ошибки приёмника UART
// =========================================================================
static bool com_port_rx_error_pending(const S_ComPort *port)
{
    const uint32_t error_flags = USART_PERR_FLAG | USART_FERR_FLAG |
                                 USART_NERR_FLAG | USART_ROERR_FLAG;
    return ((port->usart->sts & error_flags) != 0u);
}

// =========================================================================
// Внутренняя функция: сбросить флаги ошибок приёмника UART (PERR/FERR/NERR/ROERR).
// Без этого UART перестаёт запрашивать DMA и приём «умирает» до перезагрузки:
// плату перезагрузили в середине посылки — на входе обрывок кадра, UART ловит
// сбой кадра (FERR) или переполнение (ROERR) и молчит.
// =========================================================================
static void com_port_clear_errors(S_ComPort *port)
{
    // По документации AT32 флаги PERR/FERR/NERR/ROERR снимаются одной
    // последовательностью «чтение STS, затем чтение DT» — её и выполняет
    // usart_flag_clear() из BSP (внутри UNUSED(sts); UNUSED(dt);).
    // Заодно очищается и приёмный регистр с битым байтом.
    usart_flag_clear(port->usart, USART_PERR_FLAG | USART_FERR_FLAG |
                                  USART_NERR_FLAG | USART_ROERR_FLAG);
}

// =========================================================================
// Внутренняя функция: заново запустить приём DMA с начала dma_rx_buf
// =========================================================================
static void com_port_rx_dma_restart(S_ComPort *port)
{
    dma_channel_enable(port->dma_rx, FALSE);
    dma_data_number_set(port->dma_rx, COM_PORT_BUF_SIZE);
    dma_channel_enable(port->dma_rx, TRUE);
}

// =========================================================================
// 1. Инициализация порта RS-485
// =========================================================================
void ComPort_Init(S_ComPort *port, usart_type *usart,
                  dma_channel_type *dma_rx, dma_channel_type *dma_tx,
                  uint32_t dma_tx_flag)
{
    // Сохраняем переданные настройки в нашу структуру
    port->usart = usart;
    port->dma_rx = dma_rx;
    port->dma_tx = dma_tx;
    port->dma_tx_flag = dma_tx_flag;
    port->rx_len = 0;
    port->rx_frame_busy = false; // готового неразобранного кадра нет
    port->rx_dropped = 0;        // счётчик потерянных кадров начинаем с нуля
    port->rx_errors = 0;         // счётчик спасений приёма после ошибки UART

    // Настройки линии по умолчанию: 115200, 8 бит, 1 стоп-бит, без чётности
    port->baudrate = COM_PORT_DEFAULT_BAUDRATE;
    port->data_bits = USART_DATA_8BITS;
    port->stop_bits = USART_STOP_1_BIT;
    port->parity = USART_PARITY_NONE;

    // [FreeRTOS] Создаем "будильник" (бинарный семафор) для задачи связи
    port->rx_sem = xSemaphoreCreateBinary();

    // Подготавливаем адреса в виде простых чисел для передачи в DMA:
    uint32_t uart_data_addr = (uint32_t)&(usart->dt);              // Адрес регистра данных UART
    uint32_t rx_buffer_addr = (uint32_t)&port->dma_rx_buf[0];      // Рабочий буфер приёма DMA

    // [Artery BSP] Выключаем канал передачи DMA при старте (его включила заглушка в main.c),
    // чтобы он включался только в момент реальной отправки ответа
    dma_channel_enable(port->dma_tx, FALSE);

    // [Artery BSP] Выключаем канал DMA приема, настраиваем адреса и включаем обратно
    dma_channel_enable(port->dma_rx, FALSE);

    // Снимаем «застрявшие» флаги ошибок приёмника (ROERR/FERR/NERR/PERR) и чистим
    // приёмный регистр ДО включения DMA и прерывания IDLE. Если плату перезагрузили
    // в середине посылки по RS-485, USART просыпается с ошибкой кадра (FERR) или
    // переполнением (ROERR), и тогда DMA приёма больше не запрашивается — RTU
    // «умирает» до следующей перезагрузки.
    com_port_clear_errors(port);

    wk_dma_channel_config(port->dma_rx, uart_data_addr, rx_buffer_addr, COM_PORT_BUF_SIZE);
    dma_channel_enable(port->dma_rx, TRUE);

    // [Artery BSP] Разрешаем блоку USART работать с DMA и ловить паузу в линии (IDLE)
    usart_dma_receiver_enable(port->usart, TRUE);
    usart_dma_transmitter_enable(port->usart, TRUE);
    usart_interrupt_enable(port->usart, USART_IDLE_INT, TRUE);

    // Включаем прерывание по ошибкам UART (USART_ERR_INT = ctrl3.errien): в
    // WorkBench оно по умолчанию выключено, а без него ошибка приёма (помеха на
    // шине, обрыв кабеля, рестарт в середине посылки) проходит мимо обработчика
    // и навсегда останавливает приём в DMA-режиме.
    usart_interrupt_enable(port->usart, USART_ERR_INT, TRUE);

    // Приводим железо к тем настройкам, которые записали в структуру
    com_port_apply_line_settings(port);
}

// =========================================================================
// 2. Обработчик прерывания USART: ошибки приёмника и тишина в линии (IDLE)
// =========================================================================
void ComPort_IRQHandler(S_ComPort *port)
{
    // Ошибка приёмника (PERR/FERR/NERR/ROERR): кадр заведомо битый. Снимаем флаги
    // и заново запускаем DMA приёма с начала буфера, а обрывок кадра в разбор не
    // отдаём — Master не получит ответа и повторит запрос. Если ошибку не снять,
    // UART перестаёт запрашивать DMA и приём не восстанавливается до перезагрузки.
    if (com_port_rx_error_pending(port))
    {
        com_port_clear_errors(port);
        com_port_rx_dma_restart(port);
        port->rx_errors++;
        return;
    }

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

        // Узнаем, сколько свободных ячеек осталось в рабочем буфере DMA из 256
        uint16_t free_bytes = dma_data_number_get(port->dma_rx);
        uint16_t frame_len = (free_bytes <= COM_PORT_BUF_SIZE)
                                 ? (uint16_t)(COM_PORT_BUF_SIZE - free_bytes)
                                 : 0;

        if (frame_len > 0)
        {
            // Копируем кадр в отдельный буфер задачи ДО перезапуска DMA.
            // Так железо не затрёт принятые байты, пока задача их разбирает,
            // даже если следующий пакет придёт с небольшой паузой.
            if (port->rx_frame_busy == false)
            {
                memcpy(port->rx_buf, port->dma_rx_buf, frame_len);
                port->rx_len = frame_len;
                port->rx_frame_busy = true; // буфер занят до ComPort_ReleaseFrame()

                if (port->rx_sem != NULL)
                {
                    BaseType_t need_switch = pdFALSE;
                    // [FreeRTOS] Нажимаем "будильник" из прерывания
                    xSemaphoreGiveFromISR(port->rx_sem, &need_switch);
                    // [FreeRTOS] Просим сразу переключиться на проснувшуюся задачу
                    portYIELD_FROM_ISR(need_switch);
                }
            }
            else
            {
                // Предыдущий кадр ещё не разобран — новый осознанно теряем.
                // Для Modbus RTU Slave это нормально: Master ждёт ответа и повторит запрос.
                port->rx_dropped++;
            }
        }

        // [Artery BSP] Возвращаем счетчик на 256 и снова запускаем прием для следующего пакета
        com_port_rx_dma_restart(port);
    }
}

// =========================================================================
// 2а. Задача сообщает, что кадр разобран и буфер rx_buf свободен
// =========================================================================
void ComPort_ReleaseFrame(S_ComPort *port)
{
    if (port != NULL)
    {
        port->rx_frame_busy = false;
    }
}

// =========================================================================
// 3. Отправка пакета через DMA
// =========================================================================
void ComPort_Send(S_ComPort *port, const uint8_t *data, uint16_t len)
{
    if (len == 0 || len > COM_PORT_BUF_SIZE) {
        return;
    }

    // 1. Выключаем канал передачи DMA перед настройкой
    dma_channel_enable(port->dma_tx, FALSE);

    // 2. Сбрасываем старый флаг «передача DMA закончена»
    dma_flag_clear(port->dma_tx_flag);

    // 3. Копируем ответ в выходной буфер tx_buf
    memcpy(port->tx_buf, data, len);

    // 4. Настраиваем адреса и количество байт для отправки
    uint32_t uart_data_addr = (uint32_t)&(port->usart->dt);
    uint32_t tx_buffer_addr = (uint32_t)&port->tx_buf[0];
    wk_dma_channel_config(port->dma_tx, uart_data_addr, tx_buffer_addr, len);

    // 5. Запускаем отправку DMA
    dma_channel_enable(port->dma_tx, TRUE);

    // 6. Ждем окончания пересылки всех байтов из памяти в UART
    while (dma_flag_get(port->dma_tx_flag) == RESET)
    {
        // Ждем завершения DMA
    }
    dma_flag_clear(port->dma_tx_flag);

    // Ждать флаг TDC (конец передачи в линии) здесь не требуется: направление
    // DE/RE держит само железо — в wk_usart.c у USART1..3 включён RS-485 режим
    // (rs485en, DE = PA12 / PD4 / PB14), и он снимает DE только после последнего
    // стоп-бита. Если DE когда-нибудь станет обычным GPIO, то перед его снятием
    // придётся дождаться USART_TDC_FLAG.
}

// =========================================================================
// 4. Смена настроек линии на ходу (задел под сервисную утилиту)
// =========================================================================
bool ComPort_SetBaudRate(S_ComPort *port, uint32_t baudrate)
{
    if (port == NULL || port->usart == NULL || baudrate == 0) {
        return false;
    }

    port->baudrate = baudrate;          // запоминаем новую скорость
    com_port_apply_line_settings(port); // и пишем её в железо
    return true;
}

bool ComPort_SetParity(S_ComPort *port, usart_parity_selection_type parity)
{
    if (port == NULL || port->usart == NULL) {
        return false;
    }

    port->parity = parity;              // запоминаем новую чётность
    com_port_apply_line_settings(port); // и пишем её в железо
    return true;
}
