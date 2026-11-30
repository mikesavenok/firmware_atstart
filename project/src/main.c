/* add user code begin Header */
/**
  **************************************************************************
  * @file     main.c
  * @brief    main program
  **************************************************************************
  * Copyright (c) 2025, Artery Technology, All rights reserved.
  *
  * The software Board Support Package (BSP) that is made available to
  * download from Artery official website is the copyrighted work of Artery.
  * Artery authorizes customers to use, copy, and distribute the BSP
  * software and its related documentation for the purpose of design and
  * development in conjunction with Artery microcontrollers. Use of the
  * software is governed by this copyright notice and the following disclaimer.
  *
  * THIS SOFTWARE IS PROVIDED ON "AS IS" BASIS WITHOUT WARRANTIES,
  * GUARANTEES OR REPRESENTATIONS OF ANY KIND. ARTERY EXPRESSLY DISCLAIMS,
  * TO THE FULLEST EXTENT PERMITTED BY LAW, ALL EXPRESS, IMPLIED OR
  * STATUTORY OR OTHER WARRANTIES, GUARANTEES OR REPRESENTATIONS,
  * INCLUDING BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY,
  * FITNESS FOR A PARTICULAR PURPOSE, OR NON-INFRINGEMENT.
  *
  **************************************************************************
  */
/* add user code end Header */

/* Includes ------------------------------------------------------------------*/
#include "at32f435_437_wk_config.h"
#include "wk_adc.h"
#include "wk_dac.h"
#include "wk_emac.h"
#include "wk_i2c.h"
#include "wk_usart.h"
#include "wk_dma.h"
#include "wk_gpio.h"
#include "wk_system.h"
#include "freertos_app.h"
#include "wk_lwip.h"

/* private includes ----------------------------------------------------------*/
/* add user code begin private includes */
#include "discrete/discrete_control.h"
#include "analog/analog_control.h"
#include "port/com_port.h"
#include "modbus/modbus_table.h"
#include "modbus/modbus_map.h"
#include "modbus/modbus_rtu_slave.h"
#include "modbus/modbus_tcp_slave.h"
#include "iobus/io_board.h"
#include "algorithm/app.h" /* Единое пространство приложения ПЛК (GVL + программы) */
#include "algorithm/retain.h" /* Загрузка заводских энергонезависимых уставок */

/* add user code end private includes */

/* private typedef -----------------------------------------------------------*/
/* add user code begin private typedef */

/* add user code end private typedef */

/* private define ------------------------------------------------------------*/
/* add user code begin private define */

/* add user code end private define */

/* private macro -------------------------------------------------------------*/
/* add user code begin private macro */

/* add user code end private macro */

/* private variables ---------------------------------------------------------*/
/* add user code begin private variables */
S_DiscreteControl stDiscreteControl; // структура дискретных каналов
S_AnalogControl stAnalogControl; // структура аналогового канала
S_ComPort stComPort1;           // физический порт RS-485 №1 (USART1 + DMA1, буферы и семафор)
S_ModbusTable stModbusTable1;   // общая 4-сегментная таблица ПЛК (одна для RTU и TCP)
S_ModbusMap stModbusMap;             // карта переменных алгоритма: именованные поля поверх сегментов
S_ModbusRtuSlave stModbusRtuSlave1;  // Modbus RTU Slave на порту №1
S_ModbusTcpSlave stModbusTcpSlave1;  // Modbus TCP Slave на порту 502 (сокеты создаются в задаче)
S_IoBus stIoBus;                     // образ процесса iobus: slot[0] — бортовые IO, slot[1..15] — модули
S_App stApp; // Главный экземпляр приложения ПЛК

/* add user code end private variables */

/* private function prototypes --------------------------------------------*/
/* add user code begin function prototypes */

/* add user code end function prototypes */

/* private user code ---------------------------------------------------------*/
/* add user code begin 0 */

/* add user code end 0 */

/**
  * @brief main function.
  * @param  none
  * @retval none
  */
int main(void)
{
  /* add user code begin 1 */

  /* add user code end 1 */

  /* system clock config. */
  wk_system_clock_config();

  /* config periph clock. */
  wk_periph_clock_config();

  /* init clkout1 function. */
  wk_clkout1_init();

  /* nvic config. */
  wk_nvic_config();

  /* timebase config for
     void wk_delay_ms(uint32_t delay); */
  wk_timebase_init();

  /* init gpio function. */
  wk_gpio_config();

  /* init adc-common function. */
  wk_adc_common_init();

  /* init adc1 function. */
  wk_adc1_init();

  /* init dma1 channel1 */
  wk_dma1_channel1_init();
  /* config dma channel transfer parameter */
  /* user need to modify define values DMAx_CHANNELy_XXX_BASE_ADDR 
     and DMAx_CHANNELy_BUFFER_SIZE in at32xxx_wk_config.h */
  wk_dma_channel_config(DMA1_CHANNEL1, 
                        (uint32_t)&ADC1->odt, 
                        DMA1_CHANNEL1_MEMORY_BASE_ADDR, 
                        DMA1_CHANNEL1_BUFFER_SIZE);
  dma_channel_enable(DMA1_CHANNEL1, TRUE);

  /* init dma1 channel2 */
  wk_dma1_channel2_init();
  /* config dma channel transfer parameter */
  /* user need to modify define values DMAx_CHANNELy_XXX_BASE_ADDR 
     and DMAx_CHANNELy_BUFFER_SIZE in at32xxx_wk_config.h */
  wk_dma_channel_config(DMA1_CHANNEL2, 
                        (uint32_t)&USART1->dt, 
                        DMA1_CHANNEL2_MEMORY_BASE_ADDR, 
                        DMA1_CHANNEL2_BUFFER_SIZE);
  dma_channel_enable(DMA1_CHANNEL2, TRUE);

  /* init dma1 channel3 */
  wk_dma1_channel3_init();
  /* config dma channel transfer parameter */
  /* user need to modify define values DMAx_CHANNELy_XXX_BASE_ADDR 
     and DMAx_CHANNELy_BUFFER_SIZE in at32xxx_wk_config.h */
  wk_dma_channel_config(DMA1_CHANNEL3, 
                        (uint32_t)&USART1->dt, 
                        DMA1_CHANNEL3_MEMORY_BASE_ADDR, 
                        DMA1_CHANNEL3_BUFFER_SIZE);
  dma_channel_enable(DMA1_CHANNEL3, TRUE);

  /* init dma1 channel4 */
  wk_dma1_channel4_init();
  /* config dma channel transfer parameter */
  /* user need to modify define values DMAx_CHANNELy_XXX_BASE_ADDR 
     and DMAx_CHANNELy_BUFFER_SIZE in at32xxx_wk_config.h */
  wk_dma_channel_config(DMA1_CHANNEL4, 
                        (uint32_t)&USART2->dt, 
                        DMA1_CHANNEL4_MEMORY_BASE_ADDR, 
                        DMA1_CHANNEL4_BUFFER_SIZE);
  dma_channel_enable(DMA1_CHANNEL4, TRUE);

  /* init dma1 channel5 */
  wk_dma1_channel5_init();
  /* config dma channel transfer parameter */
  /* user need to modify define values DMAx_CHANNELy_XXX_BASE_ADDR 
     and DMAx_CHANNELy_BUFFER_SIZE in at32xxx_wk_config.h */
  wk_dma_channel_config(DMA1_CHANNEL5, 
                        (uint32_t)&USART2->dt, 
                        DMA1_CHANNEL5_MEMORY_BASE_ADDR, 
                        DMA1_CHANNEL5_BUFFER_SIZE);
  dma_channel_enable(DMA1_CHANNEL5, TRUE);

  /* init dma1 channel6 */
  wk_dma1_channel6_init();
  /* config dma channel transfer parameter */
  /* user need to modify define values DMAx_CHANNELy_XXX_BASE_ADDR 
     and DMAx_CHANNELy_BUFFER_SIZE in at32xxx_wk_config.h */
  wk_dma_channel_config(DMA1_CHANNEL6, 
                        (uint32_t)&USART3->dt, 
                        DMA1_CHANNEL6_MEMORY_BASE_ADDR, 
                        DMA1_CHANNEL6_BUFFER_SIZE);
  dma_channel_enable(DMA1_CHANNEL6, TRUE);

  /* init dma1 channel7 */
  wk_dma1_channel7_init();
  /* config dma channel transfer parameter */
  /* user need to modify define values DMAx_CHANNELy_XXX_BASE_ADDR 
     and DMAx_CHANNELy_BUFFER_SIZE in at32xxx_wk_config.h */
  wk_dma_channel_config(DMA1_CHANNEL7, 
                        (uint32_t)&USART3->dt, 
                        DMA1_CHANNEL7_MEMORY_BASE_ADDR, 
                        DMA1_CHANNEL7_BUFFER_SIZE);
  dma_channel_enable(DMA1_CHANNEL7, TRUE);

  /* init usart1 function. */
  wk_usart1_init();

  /* init usart2 function. */
  wk_usart2_init();

  /* init usart3 function. */
  wk_usart3_init();

  /* init dac function. */
  wk_dac_init();

  /* init i2c1 function. */
  wk_i2c1_init();

  /* init emac function. */
  wk_emac_init();

  /* init lwip function. */
  wk_lwip_init();

  /* add user code begin 2 */
  Discrete_Control_Init(&stDiscreteControl);
  Analog_Control_Init(&stAnalogControl);

   // Связываем программный объект stComPort1 с железом (USART1 + DMA1 каналы 2 и 3)
   ComPort_Init(&stComPort1, USART1, DMA1_CHANNEL2, DMA1_CHANNEL3, DMA1_FDT3_FLAG);

   // Готовим общую таблицу: катушки, дискретные входы, входные и хранные регистры + мьютекс
   ModbusTable_Init(&stModbusTable1);

   // Карта переменных алгоритма: те же сегменты, но доступ по именам полей
   // (аналог fbModbusTCPSlave: ADR + SIZEOF). В регистре 8 кладётся тестовое
   // число 1234 — по нему сразу видно в Modbus Poll, что связь есть.
   ModbusMap_Init(&stModbusMap, &stModbusTable1);

   // Modbus TCP Slave (порт 502) на той же таблице; сокет создаётся уже в задаче
   ModbusTcpSlave_Init(&stModbusTcpSlave1, &stModbusTable1, 1);

   // Modbus RTU Slave с сетевым адресом 1 работает поверх порта и общей таблицы
   ModbusRtuSlave_Init(&stModbusRtuSlave1, &stComPort1, &stModbusTable1, 1);

   // Образ процесса iobus: слот 0 — бортовые каналы платы (исполнение платы без
   // бортовых IO задаётся четырьмя нулями), слоты 1..15 — модули расширения.
   // Порт шины расширения ещё не создан (USART2), поэтому NULL: обмен — каркас.
   IoBus_Init(&stIoBus, NULL);
   IoBus_ConfigureBase(&stIoBus, IO_BOARD_DI_COUNT, IO_BOARD_DO_COUNT,
                        IO_BOARD_AI_COUNT, IO_BOARD_AO_COUNT);

   Retain_LoadDefaults(); // Загружаем заводские уставки в stRetain до публикации карты Modbus

   App_Init(&stApp, &stIoBus, &stModbusMap); // Инициализация приложения и привязка шины и карты

   ModbusMap_WriteToTable(&stModbusMap); // Публикуем заводские уставки из stRetain в таблицу и теневую копию до старта задач

   /* add user code end 2 */

  /* init freertos function. */
  wk_freertos_init();

  while(1)
  {
    /* add user code begin 3 */

      /* add user code end 3 */
  }
}

  /* add user code begin 4 */

  /* add user code end 4 */
