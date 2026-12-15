#include "plc/program/prg_plc.h"
#include <string.h>

/* Начальная инициализация переменных программы */
void PrgPlc_Init(S_PrgPlc *stPrgPlc, S_IoBus *stIoBus)
{
    if (stPrgPlc == NULL || stIoBus == NULL)
    {
        return;
    }

    memset(stPrgPlc, 0, sizeof(*stPrgPlc)); // Обнуляем всю память структуры stPrgPlc в ОЗУ  
    stPrgPlc->stIoBus = stIoBus;    
}

/* Основной цикл программы PrgPlc (аналог PRG_PLC в CODESYS) */
void PrgPlc(S_PrgPlc *stPrgPlc)
{
    if (stPrgPlc == NULL)
    {
        return;
    }

    /* Вызов библиотечных функциональных блоков. Структуры добавлены в .h файл */
    fbTon(&stPrgPlc->stTon); // TON
    fbTof(&stPrgPlc->stTof); // TOF
    fbTp(&stPrgPlc->stTp); // TP
    fbRs(&stPrgPlc->stRs); // RS
       
    stPrgPlc->step_count++; // Увеличиваем счетчик циклов
}