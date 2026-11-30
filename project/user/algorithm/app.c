#include "algorithm/app.h"
#include "algorithm/retain.h"
#include <string.h> /* Для системной функции memset */

/* Привязать шину и карту, инициализировать все программы приложения */
void App_Init(S_App *app, S_IoBus *io, S_ModbusMap *map)
{
    if (app == NULL)
    {
        return;
    }

    memset(app, 0, sizeof(*app)); /* Обнуляем всю память структуры приложения в ОЗУ */

    /* Сохраняем ссылки на внешние слои: шину ввода-вывода и карту Modbus */
    app->io = io;
    app->map = map; 

    /* Инициализируем каждую из трёх программ цикла */
    PrgPlc_Init(&app->plc);
    PrgVentilation_Init(&app->ventilation);
    PrgModbus_Init(&app->modbus);
}

/* Выполнить один полный цикл приложения ПЛК */
void App_Run(S_App *app)
{
    if (app == NULL)
    {
        return;
    }

    /* Выполняем три программы строго по очереди, как в задаче Task_100ms CODESYS */
    PrgPlc(app);
    PrgVentilation(app);
    PrgModbus(app);

    app->cycle_count++;
    app->cycle_count_u16 = (uint16_t)(app->cycle_count & 0xFFFFu); /* 16-битный счётчик для FC04 */
}