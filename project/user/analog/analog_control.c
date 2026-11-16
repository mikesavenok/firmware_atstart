/*
 * analog_control.c
 *
 *  Created on: 2026 Jul 31
 *      Author: ozere
 */

#include "analog/analog_control.h"

// Подключаем автосгенерированные заголовки периферии
#include "wk_adc.h"
#include "wk_dac.h"

// Создаем статический массив соответствия: индекс массива -> физический канал АЦП
static const uint8_t adc_hardware_channels[ADC_CHANNELS_COUNT] = {
		ADC_CHANNEL_1,  // Индекс 0 (Будет считываться в adc_raw[0])
		ADC_CHANNEL_2,  // Индекс 1 (Будет считываться в adc_raw[1])
		ADC_CHANNEL_3   // Индекс 2 (Будет считываться в adc_raw[2])
		};

void Analog_Control_Init(S_AnalogControl *data) {
	data->dac_value = 0;

	// Обнуляем массивы через цикл
	for (int i = 0; i < ADC_CHANNELS_COUNT; i++) {
		data->adc_raw[i] = 0;
		data->voltage_v[i] = 0.0f;
	}

	adc_enable(ADC1, TRUE);
	adc_calibration_init(ADC1);
	while (adc_calibration_status_get(ADC1) == SET)
		;

	dac_enable(DAC1_SELECT, TRUE);
	dac_1_data_set(DAC1_12BIT_RIGHT, 0);
}

void Analog_Control_Process(S_AnalogControl *data) {
	// Выдаем значение на ЦАП
	dac_1_data_set(DAC1_12BIT_RIGHT, data->dac_value);

	// ПОСЛЕДОВАТЕЛЬНЫЙ ОПРОС ВСЕХ КАНАЛОВ ИЗ НАШЕГО МАССИВА
	for (int i = 0; i < ADC_CHANNELS_COUNT; i++) {

		// Переключаем мультиплексор АЦП на физический канал из нашего списка
		adc_ordinary_channel_set(ADC1, adc_hardware_channels[i], 1,
				ADC_SAMPLETIME_24_5);

		// Запускаем преобразование
		adc_ordinary_software_trigger_enable(ADC1, TRUE);

		// Ждем флаг
		while (adc_flag_get(ADC1, ADC_OCCE_FLAG) == RESET)
			;
		adc_flag_clear(ADC1, ADC_OCCE_FLAG);

		// Складываем данные строго в свою ячейку массива
		data->adc_raw[i] = adc_ordinary_conversion_data_get(ADC1);
		data->voltage_v[i] = ((float) data->adc_raw[i] * 3.3f) / 4095.0f;
	}
}
