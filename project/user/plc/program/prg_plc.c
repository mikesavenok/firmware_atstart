#include "plc/program/prg_plc.h"
#include "plc/app.h"
#include <string.h>

/* Начальная инициализация переменных программы */
void PrgPlc_Init(S_PrgPlc *stPrgPlc)
{
    if (stPrgPlc == NULL)
    {
        return;
    }

    memset(stPrgPlc, 0, sizeof(*stPrgPlc)); // Обнуляем всю память структуры stPrgPlc в ОЗУ    
}

/* Основной цикл программы PrgPlc (аналог PRG_PLC в CODESYS) */
void PrgPlc(S_App *stApp)
{
    if (stApp == NULL)
    {
        return;
    }

    /* Вызов библиотечных функциональных блоков. Структуры добавлены в .h файл */
    fbTon(&stApp->stPrgPlc.stTon); // TON
    fbTof(&stApp->stPrgPlc.stTof); // TOF
    fbTp(&stApp->stPrgPlc.stTp); // TP
    fbRs(&stApp->stPrgPlc.stRs); // RS
       
    stApp->stPrgPlc.step_count++; // Доступ к полям своей программы через общий указатель stApp
}