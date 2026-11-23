/*
 * discrete_control.h
 *
 *  Created on: 2026 Jul 31
 *      Author: ozere
 */

#ifndef USER_DISCRETE_CONTROL_H_
#define USER_DISCRETE_CONTROL_H_

#include "at32f435_437_wk_config.h"

/* Дискретные входы DI1..DI8: PE7..PE14 (входы с pull-down, см. wk_gpio_config).
   DI1 = PE7 -> бит 0, ..., DI8 = PE14 -> бит 7 */
#define DI_PORT            GPIOE
#define DI_PINS            (GPIO_PINS_7 | GPIO_PINS_8 | GPIO_PINS_9 | GPIO_PINS_10 | \
                            GPIO_PINS_11 | GPIO_PINS_12 | GPIO_PINS_13 | GPIO_PINS_14)
#define DI_FIRST_PIN_INDEX 7 /* номер младшего разряда порта E, занятого под DI */

/* Дискретные выходы DO1..DO8: PD12 (DO1) и PG2..PG8 (DO2..DO8) */
#define DO_PORT_D          GPIOD
#define DO_PINS_D          GPIO_PINS_12
#define DO_PORT_G          GPIOG
#define DO_PINS_G          (GPIO_PINS_2 | GPIO_PINS_3 | GPIO_PINS_4 | GPIO_PINS_5 | \
                            GPIO_PINS_6 | GPIO_PINS_7 | GPIO_PINS_8)

/* Светодиоды на плате: LED1 = PD13, LED2 = PD14, LED3 = PD15 */
#define LED_PORT           GPIOD
#define LED1_PIN           GPIO_PINS_13
#define LED2_PIN           GPIO_PINS_14
#define LED3_PIN           GPIO_PINS_15

// Структура дискретных каналов
typedef struct {
	uint8_t btn_pressed;  // 1 - нажата, 0 - отпущена (кнопка PA0)
	uint8_t led_state;    // 1 - LED1 горит, 0 - погашен
	uint8_t di_state;     // Состояние DI1..DI8 в битах 0..7
	uint8_t do_state;     // Задание DO1..DO8 в битах 0..7
} S_DiscreteControl;

void Discrete_Control_Init(S_DiscreteControl *data);
void Discrete_Control_Process(S_DiscreteControl *data);
void Discrete_Control_ApplyOutputs(S_DiscreteControl *data);

#endif /* USER_DISCRETE_CONTROL_H_ */