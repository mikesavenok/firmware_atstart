#include "algorithm/program/prg_modbus.h"
#include "algorithm/app.h"
#include <string.h> /* Для системной функции memset */

/* Начальная инициализация переменных программы обмена по Modbus */
void PrgModbus_Init(S_PrgModbus *prg)
{
    if (prg == NULL)
    {
        return;
    }

    memset(prg, 0, sizeof(*prg)); /* Обнуляем структуру программы в ОЗУ */
}

/* Основной цикл обмена алгоритма с таблицей Modbus (аналог PRG_ModbusTCP) */
void PrgModbus(S_App *app)
{
    if (app == NULL || app->map == NULL)
    {
        return;
    }

    /* 1. Забираем из таблицы Modbus изменения от SCADA/панели напрямую в stRetain и stApp */
    ModbusMap_ReadFromTable(app->map);

    /* 2. Публикуем все актуальные данные из stRetain и stApp в таблицу Modbus */
    ModbusMap_WriteToTable(app->map);

    /* Счётчик циклов для контроля работы программы в отладчике */
    app->modbus.step_count++;
}