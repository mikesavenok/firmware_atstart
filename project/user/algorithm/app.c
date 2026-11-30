#include "algorithm/app.h"
#include <string.h>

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
}