#include "algorithm/program/prg_modbus.h"
#include "algorithm/app.h"
#include <string.h>

/* Начальная инициализация переменных программы обмена по Modbus */
void PrgModbus_Init(S_PrgModbus *prg)
{
    if (prg == NULL)
    {
        return;
    }

    memset(prg, 0, sizeof(*prg)); /* Обнуляем всю память структуры prg в ОЗУ */
}

/* Основной цикл обмена алгоритма с картой регистров (аналог PRG_ModbusTCP) */
void PrgModbus(S_App *app)
{
    if (app == NULL || app->map == NULL)
    {
        return;
    }

    /* Команды и уставки от SCADA/панели -> переменные алгоритма */
    ModbusMap_ReadFromTable(app->map);

    /* Результаты алгоритма -> регистры для SCADA/панели */
    ModbusMap_WriteToTable(app->map);

    /* Увеличиваем счётчик циклов для контроля работы программы в отладчике */
    app->modbus.step_count++;
}