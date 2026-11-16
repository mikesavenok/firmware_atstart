/*
 * gpio_control.h
 *
 *  Created on: 2026 Jul 31
 *      Author: ozere
 */

#ifndef USER_GPIO_CONTROL_H_
#define USER_GPIO_CONTROL_H_

#include "at32f435_437_wk_config.h"

typedef struct {
	uint8_t btn_pressed;  // 1 - нажата, 0 - отпущена
	uint8_t led_state;    // 1 - горит, 0 - погашен
} S_GpioTest;

void GPIO_Control_Init(S_GpioTest *data);
void GPIO_Control_Process(S_GpioTest *data);

#endif /* USER_GPIO_CONTROL_H_ */
