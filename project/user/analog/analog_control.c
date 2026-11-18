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
#include "wk_dma.h"

void Analog_Control_Init(S_AnalogControl *data) {
	data->dac_value = 0;

	// Обнуляем массивы перед запуском DMA
	for (int i = 0; i < ADC_CHANNELS_COUNT; i++) {
		data->adc_raw[i] = 0;
		data->voltage_v[i] = 0.0f;
	}

	// 1. Включаем АЦП и проводим обязательную аппаратную калибровку нуля
	adc_enable(ADC1, TRUE);
	adc_calibration_init(ADC1);
	while (adc_calibration_status_get(ADC1) == SET)
		;

	// 2. Сначала отключаем канал (он был включен в main.c), чтобы разблокировать регистры DMA
	dma_channel_enable(DMA1_CHANNEL1, FALSE);

	// Привязываем DMA1_CHANNEL1: из регистра результата ADC1->odt в массив data->adc_raw (ADC_CHANNELS_COUNT элементов)
	wk_dma_channel_config(DMA1_CHANNEL1,
	                      (uint32_t)&(ADC1->odt),
	                      (uint32_t)data->adc_raw,
	                      ADC_CHANNELS_COUNT);
	dma_channel_enable(DMA1_CHANNEL1, TRUE);

	// 3. Даем один стартовый импульс — дальше Repeat Mode + Circular DMA работают сами в фоне
	adc_ordinary_software_trigger_enable(ADC1, TRUE);

	// 4. Включаем ЦАП (канал 1 на PA4) и выставляем безопасный 0 В
	dac_enable(DAC1_SELECT, TRUE);
	dac_1_data_set(DAC1_12BIT_RIGHT, 0);
}

void Analog_Control_Process(S_AnalogControl *data) {
	// Выдаем актуальное значение на ЦАП
	dac_1_data_set(DAC1_12BIT_RIGHT, data->dac_value);

	// Пересчитываем в Вольты уже готовые значения, которые DMA положил в adc_raw
	for (int i = 0; i < ADC_CHANNELS_COUNT; i++) {
		data->voltage_v[i] = ((float)data->adc_raw[i] * 3.3f) / 4095.0f;
	}
}