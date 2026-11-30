#include "algorithm/program/prg_plc.h"
#include "algorithm/app.h"
#include <string.h>

/* Начальная инициализация переменных программы */
void PrgPlc_Init(S_PrgPlc *prg)
{
    if (prg == NULL)
    {
        return;
    }

    memset(prg, 0, sizeof(*prg)); /* Обнуляем всю память структуры prg в ОЗУ */
}

/* Основной цикл программы PrgPlc (аналог PRG_PLC в CODESYS) */
void PrgPlc(S_App *app)
{
    if (app == NULL)
    {
        return;
    }

    /* Доступ к полям своей программы через общий указатель app */
    app->plc.step_count++;
}