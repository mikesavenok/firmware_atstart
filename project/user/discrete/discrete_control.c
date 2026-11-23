/*
 * discrete_control.c
 *
 *  Created on: 2026 Jul 31
 *      Author: ozere
 */

#include "discrete/discrete_control.h"

void Discrete_Control_Init(S_DiscreteControl *data) {
	data->btn_pressed = 0;
	data->led_state = 0;
	data->di_state = 0;
	data->do_state = 0;

	// Гасим светодиоды LED1..LED3 на старте (PD13, PD14, PD15)
	gpio_bits_reset(LED_PORT, LED1_PIN | LED2_PIN | LED3_PIN);

	// Все дискретные выходы в ноль.
	// PG15 не трогаем: это PHY power down, им управляет wk_emac_init()
	gpio_bits_reset(DO_PORT_D, DO_PINS_D);
	gpio_bits_reset(DO_PORT_G, DO_PINS_G);
}

void Discrete_Control_Process(S_DiscreteControl *data) {
	// На Artery кнопка выдает высокий уровень (SET) при нажатии
	if (gpio_input_data_bit_read(GPIOA, GPIO_PINS_0) == SET) {
		data->btn_pressed = 1;
	} else {
		data->btn_pressed = 0;
	}

	// Логика «светодиод повторяет кнопку»
	if (data->btn_pressed) {
		gpio_bits_set(LED_PORT, LED1_PIN);
		data->led_state = 1;
	} else {
		gpio_bits_reset(LED_PORT, LED1_PIN);
		data->led_state = 0;
	}

	// DI1..DI8 (PE7..PE14) укладываем в биты 0..7
	data->di_state = (uint8_t)((gpio_input_data_read(DI_PORT) & DI_PINS) >> DI_FIRST_PIN_INDEX);
}

/* Записать дискретные выходы DO1..DO8 из битов 0..7 поля do_state.
   DO1 = PD12, DO2..DO8 = PG2..PG8.
   gpio_bits_write() умеет только «все пины в 0» или «все пины в 1», поэтому
   единичные и нулевые разряды пишем отдельно через gpio_bits_set/reset. */
void Discrete_Control_ApplyOutputs(S_DiscreteControl *data) {
	uint16_t out_d;
	uint16_t out_g;

	// DO1 -> PD12 (бит 0)
	out_d = (data->do_state & 0x01u) ? DO_PINS_D : 0;
	gpio_bits_set(DO_PORT_D, out_d);
	gpio_bits_reset(DO_PORT_D, (uint16_t)(DO_PINS_D & ~out_d));

	// DO2..DO8 -> PG2..PG8 (биты 1..7 сдвигаем на позицию 2)
	out_g = (uint16_t)(((data->do_state >> 1) & 0x7Fu) << 2);
	gpio_bits_set(DO_PORT_G, out_g);
	gpio_bits_reset(DO_PORT_G, (uint16_t)(DO_PINS_G & ~out_g));
}
