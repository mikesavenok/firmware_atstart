/*
 * analog_control.h
 *
 *  Created on: 2026 Jul 31
 *      Author: ozere
 */

#ifndef USER_ANALOG_CONTROL_H_
#define USER_ANALOG_CONTROL_H_

/* Количество и порядок каналов должны совпадать с настройкой ADC1 в wk_adc1_init():
   rank 1..6 = IN3, IN6, IN8, IN9, IN10, IN12 */
#define ADC_CHANNELS_COUNT 6

/* Индекс в adc_raw[] -> пин МК -> вход АЦП:
     0 -> PA3 (ADC1_IN3)    3 -> PB1 (ADC1_IN9)
     1 -> PA6 (ADC1_IN6)    4 -> PC0 (ADC1_IN10)
     2 -> PB0 (ADC1_IN8)    5 -> PC2 (ADC1_IN12) */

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