/*
 * io_board.h
 *
 * Бортовые каналы процессорного модуля как слот 0 внутренней шины iobus.
 *
 * Файл — единственное место, где образ процесса (S_IoSlot) встречается с
 * ножками МК. Алгоритм и карта регистров про пины ничего не знают.
 *
 * Исполнение платы БЕЗ бортовых каналов: IoBus_ConfigureBase(bus, 0, 0, 0, 0)
 * — счётчики каналов нулевые, функции ниже сразу выходят, пины не трогаются.
 */

#ifndef USER_IOBUS_IO_BOARD_H_
#define USER_IOBUS_IO_BOARD_H_

#include "iobus/io_modules.h"

/* Сколько каналов разведено на AT-START-F437 (см. doc/PINMAP.md). */
#define IO_BOARD_DI_COUNT 8 /* DI1..DI8 = PE7..PE14, прямая логика */
#define IO_BOARD_DO_COUNT 8 /* DO1 = PD12, DO2..DO8 = PG2..PG8 */
#define IO_BOARD_AI_COUNT 6 /* ADC1: PA3, PA6, PB0, PB1, PC0, PC2 (0..4095) */
#define IO_BOARD_AO_COUNT 1 /* DAC1 -> PA4 (0..4095) */

/* Пины платы -> слот: обновляет in_di[] и in_ai[]. Вызывается из IoBus_UpdateInputs. */
void IoBoard_ReadInputs(S_IoSlot *slot);

/* Слот -> пины платы: берёт out_do[] и out_ao[]. Вызывается из IoBus_WriteOutputs. */
void IoBoard_WriteOutputs(S_IoSlot *slot);

#endif /* USER_IOBUS_IO_BOARD_H_ */
