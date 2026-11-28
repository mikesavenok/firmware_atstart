/* add user code begin Header */
/**
  ******************************************************************************
  * File Name          : freertos_app.c
  * Description        : Code for freertos applications
  */
/* add user code end Header */

/* Includes ------------------------------------------------------------------*/
#include "freertos_app.h"

/* private includes ----------------------------------------------------------*/
/* add user code begin private includes */
#include "port/com_port.h"
#include "modbus/modbus_map.h"       // карта переменных алгоритма для SCADA/панели
#include "modbus/modbus_rtu_slave.h" // слой Modbus RTU Slave (адрес + CRC + таблица)
#include "modbus/modbus_tcp_slave.h" // слой Modbus TCP Slave (netconn, порт 502)
#include "iobus/io_modules.h"        // образ процесса: slot[0] — бортовые IO, slot[1..15] — модули
#include "plc/algorithm/pls_prg.h"       // программа обработки PLS_PRG1
#include "plc/library/standard/timer.h" // МЭК библиотека

/* add user code end private includes */

/* private typedef -----------------------------------------------------------*/
/* add user code begin private typedef */

/* add user code end private typedef */

/* private define ------------------------------------------------------------*/
/* add user code begin private define */
/* Стеки задач в словах (StackType_t = 4 байта). */
/* Modbus RTU: буферы кадра лежат в stComPort1 / stModbusRtuSlave1, крупных локальных
   массивов нет — 256 слов (1 КБ) хватает. */
#define APP_MODBUS_RTU_STACK_WORDS  ( 256u )
/* Сторож приёма RTU: раз в секунду задача просыпается сама (даже если кадров нет)
   и проверяет порт. Если USART «залип» на флагах ошибок (Reset платы в середине
   посылки), ComPort_ReArm() снимет их и перезапустит DMA — приём оживёт сам. */
#define APP_MODBUS_RTU_WAIT_MS  ( 1000u )
/* Modbus TCP: netconn и LwIP вызывают друг друга глубоко, 1 КБ (256 слов) им мало,
   поэтому 512 слов (2 КБ). Переполнение ловит configCHECK_FOR_STACK_OVERFLOW. */
#define APP_MODBUS_TCP_STACK_WORDS  ( 512u )

/* add user code end private define */

/* private macro -------------------------------------------------------------*/
/* add user code begin private macro */

/* add user code end private macro */

/* private variables ---------------------------------------------------------*/
/* add user code begin private variables */
extern S_ComPort stComPort1;         // физический порт RS-485 (USART1 + DMA), определён в main.c
extern S_ModbusMap stModbusMap;      // карта переменных алгоритма для SCADA, определена в main.c
extern S_ModbusRtuSlave stModbusRtuSlave1; // Modbus RTU Slave, определён в main.c
extern S_ModbusTcpSlave stModbusTcpSlave1; // Modbus TCP Slave, определён в main.c
extern S_IoBus stIoBus;              // образ процесса iobus, определён в main.c
extern S_PlsPrg stPlsPrg;            // программа обработки PLS_PRG1, определена в main.c

/* Codesys */
uint32_t codesys_task_period_ms = 20u; // Период вызова задачи (можно менять на лету)
uint32_t cycle_count = 0u; // Счётчик проходов задачи
S_Ton stTestTon = { .PT = 2000u }; // TON 
S_Tof stTestTof = { .PT = 3000u }; // TOF 
S_Tp  stTestTp  = { .PT = 1000u }; // TP 

/* Имена задач слотов Modbus TCP: суффикс = индекс слота, чтобы в отладчике и в
   vApplicationStackOverflowHook сразу было видно, какая задача упала. */
static const char *const app_modbus_tcp_task_names[] = { "modbus_tcp0", "modbus_tcp1", "modbus_tcp2" };

/* add user code end private variables */

/* private function prototypes --------------------------------------------*/
/* add user code begin function prototypes */

/* add user code end function prototypes */

/* private user code ---------------------------------------------------------*/
/* add user code begin 0 */

/* add user code end 0 */

/* task handler */
TaskHandle_t my_task01_handle;

/* Idle task control block and stack */
static StackType_t idle_task_stack[configMINIMAL_STACK_SIZE];
static StackType_t timer_task_stack[configTIMER_TASK_STACK_DEPTH];

static StaticTask_t idle_task_tcb;
static StaticTask_t timer_task_tcb;

/* External Idle and Timer task static memory allocation functions */
extern void vApplicationGetIdleTaskMemory( StaticTask_t ** ppxIdleTaskTCBBuffer, StackType_t ** ppxIdleTaskStackBuffer, uint32_t *pulIdleTaskStackSize );
extern void vApplicationGetTimerTaskMemory( StaticTask_t ** ppxTimerTaskTCBBuffer, StackType_t ** ppxTimerTaskStackBuffer, uint32_t * pulTimerTaskStackSize );

/*
  vApplicationGetIdleTaskMemory gets called when configSUPPORT_STATIC_ALLOCATION
  equals to 1 and is required for static memory allocation support.
*/
void vApplicationGetIdleTaskMemory( StaticTask_t ** ppxIdleTaskTCBBuffer, StackType_t ** ppxIdleTaskStackBuffer, uint32_t *pulIdleTaskStackSize )
{
  *ppxIdleTaskTCBBuffer = &idle_task_tcb;
  *ppxIdleTaskStackBuffer = &idle_task_stack[0];
  *pulIdleTaskStackSize = (uint32_t)configMINIMAL_STACK_SIZE;
}
/*
  vApplicationGetTimerTaskMemory gets called when configSUPPORT_STATIC_ALLOCATION
  equals to 1 and is required for static memory allocation support.
*/
void vApplicationGetTimerTaskMemory( StaticTask_t ** ppxTimerTaskTCBBuffer, StackType_t ** ppxTimerTaskStackBuffer, uint32_t * pulTimerTaskStackSize )
{
  *ppxTimerTaskTCBBuffer = &timer_task_tcb;
  *ppxTimerTaskStackBuffer = &timer_task_stack[0];
  *pulTimerTaskStackSize = (uint32_t)configTIMER_TASK_STACK_DEPTH;
}

/* add user code begin 1 */
// [FreeRTOS] Хук срабатывает, если FreeRTOS нашёл испорченный «водяной знак» стека
// (configCHECK_FOR_STACK_OVERFLOW = 2 в FreeRTOSConfig.h). Отключаем прерывания и
// стоим: отладчик покажет и виновника (xStackOverflowTask), и имя задачи, и стек вызовов.
TaskHandle_t volatile xStackOverflowTask;
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    xStackOverflowTask = xTask;   // смотреть в Live Watch отладчика
    (void)pcTaskName;             // имя задачи видно в стеке вызовов
    taskDISABLE_INTERRUPTS();
    for (;;)
    {
    }
}

void modbus_task_func(void *pvParameters)
{
    (void)pvParameters;

    for (;;)
    {
        // [FreeRTOS] Задача СПИТ и не тратит ресурсы CPU, пока прерывание IDLE не нажмет семафор.
        // Раз в APP_MODBUS_RTU_WAIT_MS просыпаемся по таймауту — это сторож приёма:
        // если USART «залип» (в STS висят ошибки UART, и IDLE уже не придёт),
        // ComPort_ReArm() снимает флаги и перезапускает DMA. Счётчик — stComPort1.rx_rearms.
        if (xSemaphoreTake(stComPort1.rx_sem, pdMS_TO_TICKS(APP_MODBUS_RTU_WAIT_MS)) != pdTRUE)
        {
            ComPort_ReArm(&stComPort1);
            continue;
        }

        // Проснулись! Разбираем принятый кадр и отправляем ответ через DMA
        ModbusRtuSlave_ProcessRequest(&stModbusRtuSlave1,
                                      stComPort1.rx_buf,
                                      stComPort1.rx_len);

        // Кадр разобран — сообщаем драйверу, что приёмный буфер снова свободен
        ComPort_ReleaseFrame(&stComPort1);
    }
}

void codesys_task_func(void *pvParameters)
{
  (void)pvParameters;

    for (;;)
    {
      /* 1. Читаем вход и уставку из карты Modbus (пришли от SCADA / Modbus Poll) */
      stTestTon.IN = stModbusMap.fc01_ton_in;
      stTestTon.PT = stModbusMap.fc03_ton_pt;

      /* 2. Цикл в теримнах Codesys */
      fbTon(&stTestTon);
      fbTof(&stTestTof);
      fbTp(&stTestTp);

      /* 3. Передаём выход и прошедшее время обратно в карту Modbus */
      stModbusMap.fc02_ton_q  = stTestTon.Q;
      stModbusMap.fc04_ton_et = (uint16_t)stTestTon.ET;

      cycle_count++; // счетчик циклов мэк программы
      if (cycle_count >= 100) cycle_count = 0; // сброс счетчика       

      vTaskDelay(pdMS_TO_TICKS(codesys_task_period_ms));
    }

}

/* add user code end 1 */

/**
  * @brief  initializes all task.
  * @param  none
  * @retval none
  */
void freertos_task_create(void)
{
  /* create my_task01 task */
  xTaskCreate(my_task01_func,
              "my_task01",
              256,
              NULL,
              0,
              &my_task01_handle);
}

/**
  * @brief  freertos init and begin run.
  * @param  none
  * @retval none
  */
void wk_freertos_init(void)
{
  /* add user code begin freertos_init 0 */

  // Вторая задача: приоритет 3 выше, чем у my_task01 (0), — обмен по RS-485 не ждёт цикла ввода-вывода
  xTaskCreate(modbus_task_func, "modbus_task", APP_MODBUS_RTU_STACK_WORDS, NULL, 3, NULL);
  // Modbus TCP Slave на порту 502: пул из MODBUS_TCP_MAX_CLIENTS задач-слотов
  // (каждая спит в netconn_accept() на общем listen-сокете), приоритет 3
  for (uint8_t i = 0u; i < MODBUS_TCP_MAX_CLIENTS; i++)
  {
    const uint32_t name_count = (uint32_t)(sizeof(app_modbus_tcp_task_names) /
                                           sizeof(app_modbus_tcp_task_names[0]));
    const char *task_name = (i < name_count) ? app_modbus_tcp_task_names[i] : "modbus_tcp";

    xTaskCreate(ModbusTcpSlave_Task, task_name, APP_MODBUS_TCP_STACK_WORDS,
                &stModbusTcpSlave1.worker_params[i], 3, NULL);
  }

  // Третья задача для алгоритма Codesys  
  xTaskCreate(codesys_task_func, "codesys_task", 128, NULL, 1, NULL);

  /* add user code end freertos_init 0 */

  /* enter critical */
  taskENTER_CRITICAL();

  freertos_task_create();
	
  /* add user code begin freertos_init 1 */

  /* add user code end freertos_init 1 */

  /* exit critical */
  taskEXIT_CRITICAL();

  /* start scheduler */
  vTaskStartScheduler();
}

/**
  * @brief my_task01 function.
  * @param  none
  * @retval none
  */
void my_task01_func(void *pvParameters)
{
  /* add user code begin my_task01_func 0 */
  (void)pvParameters;

  /* add user code end my_task01_func 0 */

  /* add user code begin my_task01_func 2 */

  /* add user code end my_task01_func 2 */

  /* Infinite loop */
  while(1)
  {
  /* add user code begin my_task01_func 1 */
    // =====================================================================
    // ЦИКЛ ПЛК (10 мс) — та же последовательность, что в любом ПЛК:
    //
    //     while (1) { ReadInputs(); PLC_PRG(); WriteOutputs(); }
    //
    // Modbus (ModbusMap_Apply/Publish) — это «драйвер SCADA», он стоит вокруг
    // программы и в саму схему ПЛК не входит.
    // =====================================================================

    // ReadInputs(): образ входов
    //   slot[0]     <- ножки платы (DI1..DI8, ADC1)
    //   slot[1..15] <- модули расширения по RS-485 (обмен — каркас)
    IoBus_UpdateInputs(&stIoBus);

    // Драйвер SCADA, вход: регистры -> in_* (уставки, команды)
    ModbusMap_Apply(&stModbusMap);

    // PLC_PRG(): программа обработки PLS_PRG1
    //   читает in_* и slot[0].in_*, пишет out_* и slot[0].out_do[]
    PlsPrg_Step(&stPlsPrg);

    // WriteOutputs(): образ выходов -> ножки платы (DO1..DO8, ЦАП PA4)
    IoBus_WriteOutputs(&stIoBus);

    // Драйвер SCADA, выход: out_* -> регистры (их читает SCADA)
    ModbusMap_Publish(&stModbusMap);

    vTaskDelay(10); // период цикла ПЛК
  /* add user code end my_task01_func 1 */
  }
}


/* add user code begin 2 */

/* add user code end 2 */

