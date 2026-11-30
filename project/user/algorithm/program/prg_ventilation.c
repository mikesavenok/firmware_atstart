#include "algorithm/program/prg_ventilation.h"
#include "algorithm/app.h"
#include "algorithm/retain.h"
#include <string.h> /* Для системной функции memset */

/* Начальная инициализация переменных программы вентиляции */
void PrgVentilation_Init(S_PrgVentilation *prg)
{
    if (prg == NULL)
    {
        return;
    }

    memset(prg, 0, sizeof(*prg)); /* Обнуляем всю память структуры prg в ОЗУ */

    /* Привязываем уставки приточной заслонки из энергонезависимой структуры stRetain */
    fbDamper_Init(&prg->fbDamperSupply, &stRetain.stDamperSupply);
}

/* Основной цикл программы вентиляции (аналог PRG_Ventilation в CODESYS) */
void PrgVentilation(S_App *app)
{
    if (app == NULL) /* Защита от передачи пустого указателя */
    {
        return;
    }

    /* 1. Передаём на входы блока команды из общей структуры приложения */
    app->ventilation.fbDamperSupply.in_xRemoteStart = app->xRemoteStartDamperSupply;
    app->ventilation.fbDamperSupply.in_xResetAlarm  = app->xResetAlarmHmiSupply;

    /* Концевики и режимы (Standby, Preheat) пока не привязаны — оставляем в текущем состоянии
       (имитировать срабатывание концевиков можно вручную прямо в Live Watch) */

    /* 2. Выполняем один шаг расчёта приточной заслонки */
    fbDamper(&app->ventilation.fbDamperSupply);

    /* Увеличиваем счётчик циклов для контроля работы программы в отладчике */
    app->ventilation.step_count++;
}