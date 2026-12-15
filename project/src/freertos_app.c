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
#include "modbus/modbus_rtu_slave.h" // слой Modbus RTU Slave (адрес + CRC + таблица)
#include "modbus/modbus_tcp_slave.h" // слой Modbus TCP Slave (netconn, порт 502)
#include "iobus/io_bus.h"        // образ процесса: slot[0] — бортовые IO, slot[1..15] — модули
#include "plc/program/prg_plc.h" // Инициализация главной программы
#include "plc/program/prg_ventilation.h" // Инициализация программы вентиляции
#include "plc/program/prg_modbus.h" // Инициализация программы Modbus

/* add user code end private includes */

/* private typedef -----------------------------------------------------------*/
/* add user code begin private typedef */

/* add user code end private typedef */

/* private define ------------------------------------------------------------*/
/* add user code begin private define */
/* Стеки задач в словах (StackType_t = 4 байта). */
/* Modbus RTU: буферы кадра лежат в stComPort1 / stModbusRtuSlave1, крупных локальных
   массивов нет — 512 слов (2 КБ) хватает с запасом. */
#define APP_MODBUS_RTU_STACK_WORDS  ( 512u )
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
extern S_ComPort stComPort1; // физический порт RS-485 (USART1 + DMA), определён в main.c
extern S_ModbusRtuSlave stModbusRtuSlave1; // Modbus RTU Slave, определён в main.c
extern S_ModbusTcpSlave stModbusTcpSlave1; // Modbus TCP Slave, определён в main.c
extern S_IoBus stIoBus;  // образ процесса iobus, определён в main.c

extern S_PrgPlc stPrgPlc; // Экземпляр главной программы, определён в main.c 
extern S_PrgVentilation stPrgVentilation; // Экземпляр программы вентиляции, определён в main.c 
extern S_PrgModbus stPrgModbus; // Экземпляр программы Modbus, определён в main.c 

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
TaskHandle_t iobus_task_handle;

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

/* Задача циклического выполнения прикладного алгоритма ПЛК (период 10 мс) */
void codesys_task_func(void *pvParameters)
{
    (void)pvParameters;
    TickType_t last_wake = xTaskGetTickCount();

    for (;;)
    {
      /* Один цикл ПЛК: PrgPlc -> PrgVentilation -> PrgModbus */
        PrgPlc(&stPrgPlc);
        PrgVentilation(&stPrgVentilation);
        PrgModbus(&stPrgModbus);

        /* Период цикла 10 мс */
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(10));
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
  /* create iobus_task task */
  xTaskCreate(iobus_task_func,
              "iobus_task",
              512,
              NULL,
              1,
              &iobus_task_handle);
}

/**
  * @brief  freertos init and begin run.
  * @param  none
  * @retval none
  */
void wk_freertos_init(void)
{
  /* add user code begin freertos_init 0 */

  // Задача опроса Modbus RTU: стек 512 слов (2 КБ), приоритет 2
  xTaskCreate(modbus_task_func, "modbus_task", APP_MODBUS_RTU_STACK_WORDS, NULL, 2, NULL);

  // Задача прикладного алгоритма ПЛК: стек 512 слов (2 КБ), приоритет 3
  xTaskCreate(codesys_task_func, "codesys_task", 512u, NULL, 3, NULL);

  // Modbus TCP Slave на порту 502: пул из MODBUS_TCP_MAX_CLIENTS задач-слотов
  // (каждая спит в netconn_accept() на общем listen-сокете), приоритет 2
  for (uint8_t i = 0u; i < MODBUS_TCP_MAX_CLIENTS; i++)
  {
    const uint32_t name_count = (uint32_t)(sizeof(app_modbus_tcp_task_names) /
                                           sizeof(app_modbus_tcp_task_names[0]));
    const char *task_name = (i < name_count) ? app_modbus_tcp_task_names[i] : "modbus_tcp";

    xTaskCreate(ModbusTcpSlave_Task, task_name, APP_MODBUS_TCP_STACK_WORDS,
                &stModbusTcpSlave1.worker_params[i], 2, NULL);
  }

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
  * @brief iobus_task function.
  * @param  none
  * @retval none
  */
void iobus_task_func(void *pvParameters)
{
  /* add user code begin iobus_task_func 0 */
  (void)pvParameters;
  /* add user code end iobus_task_func 0 */

  /* add user code begin iobus_task_func 2 */

  /* add user code end iobus_task_func 2 */

  /* Infinite loop */
  while(1)
  {
  /* add user code begin iobus_task_func 1 */

    /* Опрос входов платы/модулей и запись выходов в железо */
    IoBus_UpdateInputs(&stIoBus);
    IoBus_WriteOutputs(&stIoBus);

    vTaskDelay(pdMS_TO_TICKS(5));
  /* add user code end iobus_task_func 1 */
  }
}


/* add user code begin 2 */

/* add user code end 2 */

