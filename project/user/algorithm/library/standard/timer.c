#include "algorithm/library/standard/timer.h"
#include "task.h"

/* Таймер задержки включения (аналог TON из CODESYS)*/
void fbTon(S_Ton *stTon)
{
    TickType_t now = xTaskGetTickCount();

    if (stTon->IN == false) {
        stTon->Q = false;
        stTon->ET = 0u;
        stTon->tStart = now;
    } 
    else if (stTon->Q == true) {
        stTon->ET = stTon->PT;
    } 
    else {
        stTon->ET = (uint32_t)(now - stTon->tStart) * portTICK_PERIOD_MS; // portTICK_PERIOD_MS — макрос-константа внутри FreeRTOS

        if (stTon->ET >= stTon->PT) {
            stTon->ET = stTon->PT;
            stTon->Q  = true;
        }
    }
}

/* Таймер задержки ВЫключения (аналог TOF из CODESYS)*/
void fbTof(S_Tof *stTof)
{
    TickType_t now = xTaskGetTickCount();

    if (stTof->IN == true) {
        stTof->Q = true;
        stTof->ET = 0u;
        stTof->tStart = now;
    } 
    else if (stTof->Q == false) {
        stTof->ET = 0u;
    } 
    else {
        stTof->ET = (uint32_t)(now - stTof->tStart) * portTICK_PERIOD_MS;

        if (stTof->ET >= stTof->PT) {
            stTof->ET = stTof->PT;
            stTof->Q = false;
        }
    }
}

/* Импульсный таймер (аналог TP из CODESYS) */
void fbTp(S_Tp *stTp)
{
    TickType_t now = xTaskGetTickCount();

    /* 1. Если импульс не идёт и пойман передний фронт на IN (переход 0 -> 1) */
    if (stTp->Q == false && stTp->IN == true && stTp->prev_in == false) {
        stTp->tStart = now;
        stTp->ET = 0u;
        stTp->Q = (stTp->PT > 0u);
    }
    /* 2. Если импульс сейчас активен — отсчитываем время */
    else if (stTp->Q == true) {
        stTp->ET = (uint32_t)(now - stTp->tStart) * portTICK_PERIOD_MS;

        if (stTp->ET >= stTp->PT) {
            stTp->ET = stTp->PT;
            stTp->Q = false;
        }
    }
    /* 3. Если импульс закончился и вход сброшен — обнуляем счётчик */
    else if (stTp->IN == false) {
        stTp->ET = 0u;
    }

    stTp->prev_in = stTp->IN;
}