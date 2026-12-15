#include "plc/program/prg_ventilation.h"
#include "plc/retain.h"
#include <string.h> /* Для системной функции memset */

/* Начальная инициализация переменных программы вентиляции */
void PrgVentilation_Init(S_PrgVentilation *stPrgVentilation, const S_PrgPlc *stPrgPlc)
{
    if (stPrgVentilation == NULL || stPrgPlc == NULL)
    {
        return;
    }

    memset(stPrgVentilation, 0, sizeof(*stPrgVentilation)); /* Обнуляем всю память структуры stPrgVentilation в ОЗУ */

    stPrgVentilation->in_stPrgPlc = stPrgPlc; // Связь с главной программой

    /* Привязываем уставки приточной заслонки из энергонезависимой структуры stRetain */
    fbDamper_Init(&stPrgVentilation->stDamperSupply, &stRetain.stParamDamperSupply);
}

/* Основной цикл программы вентиляции (аналог PRG_Ventilation в CODESYS) */
void PrgVentilation(S_PrgVentilation *stPrgVentilation)
{
    if (stPrgVentilation == NULL) /* Защита от передачи пустого указателя */
    {
        return;
    }
    
    fbDamper(&stPrgVentilation->stDamperSupply); // Выполняем один шаг расчёта приточной заслонки 

    stPrgVentilation->step_count++; // Увеличиваем счётчик циклов для контроля работы программы в отладчике
}