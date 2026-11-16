/*
 * gpio_control.c
 *
 *  Created on: 2026 Jul 31
 *      Author: ozere
 */

#include "gpio/gpio_control.h"

void GPIO_Control_Init(S_GpioTest *data) {
	data->btn_pressed = 0;
	data->led_state = 0;

	// Принудительно гасим светодиод на старте (Запись FALSE в PD13)
	gpio_bits_write(GPIOD, GPIO_PINS_13, FALSE);
}

void GPIO_Control_Process(S_GpioTest *data) {
	// На Artery кнопка выдает высокий уровень (TRUE) при нажатии
	if (gpio_input_data_bit_read(GPIOA, GPIO_PINS_0) == TRUE) {
		data->btn_pressed = 1;
	} else {
		data->btn_pressed = 0;
	}

	// Логика «светодиод повторяет кнопку»
	if (data->btn_pressed) {
		gpio_bits_write(GPIOD, GPIO_PINS_13, TRUE);
		data->led_state = 1;
	} else {
		gpio_bits_write(GPIOD, GPIO_PINS_13, FALSE);
		data->led_state = 0;
	}
}
