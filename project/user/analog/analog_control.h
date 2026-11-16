/*
 * analog_control.h
 *
 *  Created on: 2026 Jul 31
 *      Author: ozere
 */

#ifndef USER_ANALOG_CONTROL_H_
#define USER_ANALOG_CONTROL_H_

#define ADC_CHANNELS_COUNT 4 // Задел на масштабирование: задаем количество каналов АЦП

#include "at32f435_437_wk_config.h"

// Структура аналогового контроля
typedef struct {
	uint16_t dac_value; // Значение для выдачи на PA4 (0..4095)
	volatile uint16_t adc_raw[ADC_CHANNELS_COUNT]; // Массив сырых данных (0..4095)
	float voltage_v[ADC_CHANNELS_COUNT]; // Массив рассчитанных Вольт (0..3.3)
} S_AnalogControl;

// Прототипы функций контроля
void Analog_Control_Init(S_AnalogControl *data);
void Analog_Control_Process(S_AnalogControl *data);

#endif /* USER_ANALOG_CONTROL_H_ */
