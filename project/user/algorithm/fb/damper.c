#include "algorithm/fb/damper.h"
#include <string.h> /* Для системной функции memset */

/* Инициализация блока заслонки и привязка структуры энергонезависимых параметров */
void fbDamper_Init(S_Damper *stDamper, const S_ParamDamper *stParamDamper)
{
    if (stDamper == NULL) /* Защита от передачи пустого указателя */
    {
        return;
    }

    memset(stDamper, 0, sizeof(*stDamper)); /* Обнуляем всю память структуры блока заслонки в ОЗУ */

    /* Сохраняем ссылку на настройки (stDamperSupply или stDamperExhaust) */
    stDamper->in_stParamDamper = stParamDamper;
}

/* Выполнить один шаг функционального блока заслонки */
void fbDamper(S_Damper *stDamper)
{
    if (stDamper == NULL || stDamper->in_stParamDamper == NULL) /* Проверка указателей перед работой */
    {
        return;
    }

    /* 1. Цепь 3 на схеме FBD: формирование команды пуска заслонки (out_xStart) */
    stDamper->tonStart.IN = ((!stDamper->in_xStandbyGeneral) && (!stDamper->in_xPreheat)) || stDamper->in_xRemoteStart;
    stDamper->tonStart.PT = (uint32_t)stDamper->in_stParamDamper->uiDelayStartSec * 1000u; /* Перевод секунд в мс */
    fbTon(&stDamper->tonStart); /* Вызов таймера задержки открытия */
    stDamper->out_xStart = stDamper->tonStart.Q;

    /* 2. Цепь 1 на схеме FBD: контроль открытия заслонки (out_xAlarmOpen) */
    stDamper->tonAlarmOpen.IN = stDamper->in_stParamDamper->xUseLsOpen && (!stDamper->in_xLsOpen) && stDamper->out_xStart;
    stDamper->tonAlarmOpen.PT = (uint32_t)stDamper->in_stParamDamper->uiTravelTimeSec * 1000u; /* Перевод секунд в мс */
    fbTon(&stDamper->tonAlarmOpen); /* Вызов таймера контроля времени открытия */

    stDamper->rsAlarmOpen.SET    = stDamper->tonAlarmOpen.Q;
    stDamper->rsAlarmOpen.RESET1 = stDamper->in_xResetAlarm;
    fbRs(&stDamper->rsAlarmOpen); /* Вызов RS-триггера фиксации аварии (RESET1 доминирует) */
    stDamper->out_xAlarmOpen = stDamper->rsAlarmOpen.Q1;

    /* 3. Цепь 2 на схеме FBD: контроль закрытия заслонки (out_xAlarmClose) */
    stDamper->tonAlarmClose.IN = stDamper->in_stParamDamper->xUseLsClose && (!stDamper->in_xLsClose) && (!stDamper->out_xStart);
    stDamper->tonAlarmClose.PT = (uint32_t)stDamper->in_stParamDamper->uiTravelTimeSec * 1000u; /* Перевод секунд в мс */
    fbTon(&stDamper->tonAlarmClose); /* Вызов таймера контроля времени закрытия */
    stDamper->out_xAlarmClose = stDamper->tonAlarmClose.Q;
}