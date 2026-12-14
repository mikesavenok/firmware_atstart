#include "plc/program/prg_ventilation.h"
#include "plc/app.h"
#include "plc/retain.h"
#include <string.h> /* Для системной функции memset */

/* Начальная инициализация переменных программы вентиляции */
void PrgVentilation_Init(S_PrgVentilation *stPrgVentilation)
{
    if (stPrgVentilation == NULL)
    {
        return;
    }

    memset(stPrgVentilation, 0, sizeof(*stPrgVentilation)); /* Обнуляем всю память структуры stPrgVentilation в ОЗУ */

    /* Привязываем уставки приточной заслонки из энергонезависимой структуры stRetain */
    fbDamper_Init(&stPrgVentilation->stParamDamperSupply, &stRetain.stParamDamperSupply);
}

/* Основной цикл программы вентиляции (аналог PRG_Ventilation в CODESYS) */
void PrgVentilation(S_App *stApp)
{
    if (stApp == NULL) /* Защита от передачи пустого указателя */
    {
        return;
    }

    /* 1. Передаём на входы блока команды из общей структуры приложения */
    //stApp->stPrgVentilation.stParamDamperSupply.in_xRemoteStart = stApp->xRemoteStartDamperSupply;
    //stApp->stPrgVentilation.stParamDamperSupply.in_xResetAlarm  = stApp->xResetAlarmHmiSupply;

    /* Концевики и режимы (Standby, Preheat) пока не привязаны — оставляем в текущем состоянии
       (имитировать срабатывание концевиков можно вручную прямо в Live Watch) */

    /* 2. Выполняем один шаг расчёта приточной заслонки */
    fbDamper(&stApp->stPrgVentilation.stParamDamperSupply);

    /* Увеличиваем счётчик циклов для контроля работы программы в отладчике */
    stApp->stPrgVentilation.step_count++;
}