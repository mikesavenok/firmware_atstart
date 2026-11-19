/*
 * com_port.h
 *
 * Физический уровень последовательного порта RS-485 (USART + DMA + прерывание IDLE).
 *
 * Драйвер намеренно ничего не знает про протокол: он принимает кадр в rx_buf
 * (копируя его из dma_rx_buf по паузе в линии), будит задачу через семафор и
 * отправляет байты из tx_buf.
 * Всё, что связано с Modbus (адрес, CRC), живёт уровнем выше — в modbus_rtu_slave.c.
 */

#ifndef USER_PORT_COM_PORT_H_
#define USER_PORT_COM_PORT_H_

#include "at32f435_437_wk_config.h"
#include "FreeRTOS.h"
#include "semphr.h"
#include <stdbool.h>
#include <stdint.h>

/* Размер приёмного и передающего буферов. 256 байт — максимальная длина кадра
   Modbus RTU; для внутренней шины модулей (KBus) такого запаса тоже хватает. */
#define COM_PORT_BUF_SIZE 256

/* Настройки линии по умолчанию — как в .ATWP (115200, 8 бит, 1 стоп-бит, без чётности). */
#define COM_PORT_DEFAULT_BAUDRATE 115200u

/* Карточка (структура) одного аппаратного порта RS-485.
   Указатели usart / dma_* — это адреса регистров периферии, через них драйвер
   управляет железом. Таких карточек можно завести несколько (USART1, USART2, ...),
   код драйвера при этом остаётся один и тот же. */
typedef struct {
    usart_type *usart;            /* адрес блока USART (USART1, USART2, ...) */
    dma_channel_type *dma_rx;     /* канал DMA приёма */
    dma_channel_type *dma_tx;     /* канал DMA передачи */
    uint32_t dma_tx_flag;         /* флаг «передача DMA закончена» */

    uint8_t dma_rx_buf[COM_PORT_BUF_SIZE]; /* рабочий буфер DMA: сюда железо кладёт байты */
    uint8_t rx_buf[COM_PORT_BUF_SIZE];     /* копия готового кадра — её читает задача */
    volatile uint16_t rx_len;              /* сколько байт в последнем кадре (rx_buf) */
    volatile bool rx_frame_busy;           /* true — кадр ещё не забран задачей */
    volatile uint32_t rx_dropped;          /* сколько кадров потеряно: rx_buf был занят */
    volatile uint32_t rx_errors;           /* сколько раз приём спасали после ошибки UART
                                              (ROERR/FERR/NERR/PERR) — см. com_port_clear_errors() */
    uint8_t tx_buf[COM_PORT_BUF_SIZE];     /* отсюда DMA отправляет ответ */

    SemaphoreHandle_t rx_sem;     /* семафор-«будильник» для задачи связи */

    /* Текущие настройки линии. Их можно менять на ходу из будущей сервисной
       утилиты: драйвер запомнит значения и перепишет их в железо. */
    uint32_t baudrate;
    usart_data_bit_num_type data_bits;
    usart_stop_bit_num_type stop_bits;
    usart_parity_selection_type parity;
} S_ComPort;

/* Везде передаём указатель (S_ComPort *port), чтобы функция работала
   с оригиналом структуры, а не с её копией. */

/* Привязать карточку порта к железу и запустить приём. */
void ComPort_Init(S_ComPort *port, usart_type *usart,
                  dma_channel_type *dma_rx, dma_channel_type *dma_tx,
                  uint32_t dma_tx_flag);

/* Вызывается из обработчика прерывания USART (сработала пауза в линии — IDLE). */
void ComPort_IRQHandler(S_ComPort *port);

/* Сообщить драйверу, что кадр из rx_buf разобран и буфер снова свободен.
   Вызывать строго после обработки кадра — иначе следующий кадр будет отброшен. */
void ComPort_ReleaseFrame(S_ComPort *port);

/* Отправить len байт через DMA. Указатель const — функция только читает данные. */
void ComPort_Send(S_ComPort *port, const uint8_t *data, uint16_t len);

/* Смена скорости и чётности на ходу (задел под сервисную утилиту). */
bool ComPort_SetBaudRate(S_ComPort *port, uint32_t baudrate);
bool ComPort_SetParity(S_ComPort *port, usart_parity_selection_type parity);

#endif /* USER_PORT_COM_PORT_H_ */
