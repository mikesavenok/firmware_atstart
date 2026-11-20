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

/* Сколько ждать окончания передачи кадра через DMA, прежде чем признать передачу
   неудачной. Кадр RTU максимальной длины (256 байт) при 115200 — это ~22 мс,
   берём запас x4, чтобы ожидание не могло стать вечным. */
#define COM_PORT_TX_TIMEOUT_MS 100u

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
    volatile uint32_t rx_errors;           /* сколько кадров пришло по «грязной» линии
                                              (PERR/FERR/NERR) — см. com_port_count_line_errors().
                                              В норме 0: на работу приёма не влияет */
    volatile uint32_t rx_rearms;           /* сколько раз приёмник «перевооружал» сторож
                                              задачи — см. ComPort_ReArm() */
    volatile uint32_t idle_count;          /* сколько раз сработало прерывание IDLE (пауза в
                                              линии). Если рапорт Master идёт, а счётчик стоит —
                                              байты до UART не доходят (линия/передатчик) */
    /* Диагностика качества линии: сколько раз к моменту паузы в линии были взведены
       флаги ошибок приёмника. Разбивка по флагам нужна, чтобы отличить помеху (NERR),
       сбой кадра (FERR) и ошибку чётности (PERR) — лечатся они по-разному. В норме
       все три стоят в 0. На работу приёма эти поля не влияют, только наблюдение.
       ROERR здесь нет намеренно: на AT32 он взводится штатно один раз на кадр
       (граница «последний байт + пауза в линии») и ошибкой линии не является. */
    volatile uint32_t rx_perr;             /* ошибка чётности */
    volatile uint32_t rx_ferr;             /* сбой кадра (неверный стоп-бит) */
    volatile uint32_t rx_nerr;             /* помеха на линии */
    volatile uint32_t last_rx_sts;         /* STS в момент последней замеченной ошибки */
    uint8_t tx_buf[COM_PORT_BUF_SIZE];     /* отсюда DMA отправляет ответ */
    volatile uint32_t tx_timeouts;         /* сколько раз передача не уложилась в
                                              COM_PORT_TX_TIMEOUT_MS (кадр не ушёл) */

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

/* Отправить len байт через DMA. Указатель const — функция только читает данные.
   Ждёт окончания передачи не дольше COM_PORT_TX_TIMEOUT_MS. Вызывать из задачи:
   внутри ожидание отдаёт процессор через vTaskDelay(). */
void ComPort_Send(S_ComPort *port, const uint8_t *data, uint16_t len);

/* Сторож приёма (вызывать из задачи связи по таймауту ожидания кадра).
   Если приёмник «залип» — в STS висят флаги ошибок UART или байт лежит в DT, а
   DMA его не забирает, — снимает их (STS + DT) и перезапускает приём с начала
   буфера. Возвращает true, если приёмник действительно перезапускали.
   В прерывании вызывать нельзя (перезапуск DMA должен быть атомарным
   относительно обработчика IDLE). */
bool ComPort_ReArm(S_ComPort *port);

/* Смена скорости и чётности на ходу (задел под сервисную утилиту). */
bool ComPort_SetBaudRate(S_ComPort *port, uint32_t baudrate);
bool ComPort_SetParity(S_ComPort *port, usart_parity_selection_type parity);

#endif /* USER_PORT_COM_PORT_H_ */
