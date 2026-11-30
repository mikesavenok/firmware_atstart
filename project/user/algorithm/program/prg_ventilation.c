#include "algorithm/program/prg_ventilation.h"
#include "algorithm/app.h"
#include <string.h>

/* Начальная инициализация переменных программы вентиляции */
void PrgVentilation_Init(S_PrgVentilation *prg)
{
    if (prg == NULL)
    {
        return;
    }

    memset(prg, 0, sizeof(*prg)); /* Обнуляем всю память структуры prg в ОЗУ */
}

/* Основной цикл программы вентиляции (аналог PRG_Ventilation в CODESYS) */
void PrgVentilation(S_App *app)
{
    if (app == NULL)
    {
        return;
    }

    /* Увеличиваем счётчик циклов для контроля работы программы в отладчике */
    app->ventilation.step_count++;
}