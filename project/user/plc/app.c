#include "plc/app.h"
#include <string.h> /* Для системной функции memset */

/* Привязать шину и таблицу Modbus, инициализировать все программы приложения */
void App_Init(S_App *stApp, S_IoBus *stIoBus, S_ModbusTable *stModbusTable)
{
    if (stApp == NULL)
    {
        return;
    }

    memset(stApp, 0, sizeof(*stApp)); /* Обнуляем всю память структуры приложения в ОЗУ */

    /* Сохраняем ссылку на внешний слой: образ процесса iobus */
    stApp->stIoBus = stIoBus;

    /* Инициализируем каждую из трёх программ цикла */
    PrgPlc_Init(&stApp->stPrgPlc);
    PrgVentilation_Init(&stApp->stPrgVentilation);
    PrgModbus_Init(&stApp->stPrgModbus, stModbusTable); /* привязка таблицы Modbus к программе обмена */
}

/* Выполнить один полный цикл приложения ПЛК */
void App_Run(S_App *stApp)
{
    if (stApp == NULL)
    {
        return;
    }

    /* Выполняем три программы строго по очереди, как в задаче Task_100ms CODESYS */
    PrgPlc(stApp);
    PrgVentilation(stApp);
    PrgModbus(stApp);

    stApp->cycle_count++;
    stApp->cycle_count_u16 = (uint16_t)(stApp->cycle_count & 0xFFFFu); /* 16-битный счётчик для FC04 */
}