/*
 * io_board.c
 *
 * Бортовые каналы процессорного модуля как слот 0 шины iobus.
 * Драйверы ножек (discrete_control, analog_control) остаются как были:
 * этот файл только раскладывает их данные по каналам слота.
 */

#include "iobus/io_board.h"
#include "analog/analog_control.h"
#include "discrete/discrete_control.h"

/* Экземпляры драйверов ножек живут в main.c, как и остальные объекты ПЛК. */
extern S_DiscreteControl stDiscreteControl;
extern S_AnalogControl stAnalogControl;

/* АЦП и ЦАП платы — 12 бит. */
#define IO_BOARD_RAW_FULL_SCALE 4095u

/* Сколько разрядов DO помещается в S_DiscreteControl.do_state. */
#define IO_BOARD_DO_STATE_BITS 8u

/* Слот активен, если это бортовой слот и в нём вообще есть каналы:
   у исполнения платы без бортовых IO все счётчики нулевые. */
static bool io_board_is_active(const S_IoSlot *slot)
{
    if (slot == NULL || !slot->is_base)
    {
        return false;
    }

    return (slot->in_di_count != 0u) || (slot->in_ai_count != 0u) ||
           (slot->out_do_count != 0u) || (slot->out_ao_count != 0u);
}

/* Один разряд байта состояния DO: индекс = номер канала, начиная с 0. */
static uint8_t io_board_pack_bit(uint8_t bits, uint8_t index, uint8_t value)
{
    const uint8_t mask = (uint8_t)(1u << index);

    if (value != 0u)
    {
        return (uint8_t)(bits | mask);
    }

    return (uint8_t)(bits & (uint8_t)~mask);
}

void IoBoard_ReadInputs(S_IoSlot *slot)
{
    if (!io_board_is_active(slot))
    {
        return;
    }

    /* Дискретная часть: кнопка, LED1 и DI1..DI8 (di_state = разряды 0..7). */
    if (slot->in_di_count != 0u)
    {
        Discrete_Control_Process(&stDiscreteControl);
    }

    /* Аналоговая часть: DMA уже положил отсчёты АЦП в adc_raw, здесь пересчёт
       в Вольты и обновление ЦАП текущим dac_value. Значение dac_value задано
       на прошлом цикле в IoBoard_WriteOutputs, то есть на ЦАП повторяется то,
       что алгоритм выдал в прошлом цикле — скачков нет. */
    if (slot->in_ai_count != 0u)
    {
        Analog_Control_Process(&stAnalogControl);
    }

    for (uint8_t i = 0u; i < slot->in_di_count && i < IO_BOARD_DI_COUNT; i++)
    {
        slot->in_di[i] = (uint8_t)((stDiscreteControl.di_state >> i) & 0x01u);
    }

    for (uint8_t i = 0u; i < slot->in_ai_count && i < IO_BOARD_AI_COUNT; i++)
    {
        slot->in_ai[i] = stAnalogControl.adc_raw[i];
    }
}

void IoBoard_WriteOutputs(S_IoSlot *slot)
{
    if (!io_board_is_active(slot))
    {
        return;
    }

    /* Дискретные выходы: out_do[] -> разряды 0..7 -> PD12 и PG2..PG8. */
    if (slot->out_do_count != 0u)
    {
        for (uint8_t i = 0u; i < slot->out_do_count && i < IO_BOARD_DO_STATE_BITS; i++)
        {
            stDiscreteControl.do_state = io_board_pack_bit(stDiscreteControl.do_state, i,
                                                           slot->out_do[i]);
        }

        Discrete_Control_ApplyOutputs(&stDiscreteControl);
    }

    /* Аналоговый выход: 12-битный код на ЦАП (PA4). */
    if (slot->out_ao_count == 0u)
    {
        return;
    }

    uint16_t raw = slot->out_ao[0];
    if (raw > IO_BOARD_RAW_FULL_SCALE)
    {
        raw = IO_BOARD_RAW_FULL_SCALE;
    }

    stAnalogControl.dac_value = raw;
}
