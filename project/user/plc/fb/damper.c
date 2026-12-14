#include "plc/fb/damper.h"
#include <string.h> /* Для системной функции memset */

/* Инициализация блока заслонки и привязка структуры энергонезависимых параметров */
void fbDamper_Init(S_Damper *stDamper, const S_ParamDamper *stParamDamper)
{
    if (stDamper == NULL) /* Защита от передачи пустого указателя */
    {
        return;
    }

    memset(stDamper, 0, sizeof(*stDamper)); /* Обнуляем всю память структуры блока заслонки в ОЗУ */

    /* Сохраняем ссылку на настройки (stParamDamperSupply или stDamperExhaust) */
    stDamper->in_stParamDamper = stParamDamper;
}

/* Выполнить один шаг функционального блока заслонки */
void fbDamper(S_Damper *stDamper)
{
    if (stDamper == NULL || stDamper->in_stParamDamper == NULL) /* Проверка указателей перед работой */
    {
        return;
    }

    /* 1. Формирование команды пуска заслонки (out_xStart) */
    stDamper->stTonStart.IN = ((!stDamper->in_xStandbyGeneral) &&
                            (!stDamper->in_xPreheat) &&
                            (!stDamper->in_xRemoteStart) &&
                            (!stDamper->out_xAlarmOpen));

    stDamper->stTonStart.PT = (uint32_t)stDamper->in_stParamDamper->uiDelayStartSec * 1000u; /* Перевод секунд в мс */
    fbTon(&stDamper->stTonStart); /* Вызов таймера задержки открытия */
    stDamper->out_xStart = stDamper->stTonStart.Q || stDamper->in_xRemoteStart;

    /* 2. Формирование сигнала готовности заслонки */
    stDamper->out_xReady = ((stDamper->stTonStart.Q) && (stDamper->in_xLsOpen || !stDamper->in_stParamDamper->xUseLsOpen));  

    /* 3. Контроль открытия заслонки (out_xAlarmOpen) */
    stDamper->stTonAlarmOpen.IN = (stDamper->in_stParamDamper->xUseLsOpen) &&
                                 (!stDamper->in_xLsOpen) &&
                                 (stDamper->stTonStart.Q);

    stDamper->stTonAlarmOpen.PT = (uint32_t)stDamper->in_stParamDamper->uiTravelTimeSec * 1000u; /* Перевод секунд в мс */    
    fbTon(&stDamper->stTonAlarmOpen); /* Вызов таймера контроля времени открытия */

    stDamper->stRsAlarmOpen.SET = stDamper->stTonAlarmOpen.Q;
    stDamper->stRsAlarmOpen.RESET1 = stDamper->in_xResetAlarm;
    fbRs(&stDamper->stRsAlarmOpen); /* Вызов RS-триггера фиксации аварии (RESET1 доминирует) */
    stDamper->out_xAlarmOpen = stDamper->stRsAlarmOpen.Q1;

    /* 4. Контроль закрытия заслонки (out_xAlarmClose) */
    stDamper->stTonAlarmClose.IN = (stDamper->in_stParamDamper->xUseLsClose) &&
                                 (!stDamper->in_xLsClose) &&
                                 (!stDamper->stTonStart.Q);

    stDamper->stTonAlarmClose.PT = (uint32_t)stDamper->in_stParamDamper->uiTravelTimeSec * 1000u; /* Перевод секунд в мс */
    fbTon(&stDamper->stTonAlarmClose); /* Вызов таймера контроля времени закрытия */
    stDamper->out_xAlarmClose = stDamper->stTonAlarmClose.Q;
}