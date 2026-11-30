#ifndef USER_ALGORITHM_FB_DAMPER_H_
#define USER_ALGORITHM_FB_DAMPER_H_

#include "algorithm/struct.h"
#include "algorithm/library/standard/timer.h"
#include "algorithm/library/standard/trigger.h"
#include <stdbool.h>
#include <stdint.h>

/* Функциональный блок управления воздушной заслонкой (аналог Damper из CODESYS) */
typedef struct {
    /* Входы (VAR_INPUT) */
    const S_ParamDamper *in_stParamDamper; /* Указатель на энергонезависимые настройки заслонки */
    bool in_xStandbyGeneral;               /* Сигнал перехода в дежурный режим (СТОП от блока Standby) */
    bool in_xPreheat;                      /* Сигнал активного режима предварительного прогрева калорифера */
    bool in_xLsOpen;                       /* Физический концевой выключатель: заслонка ОТКРЫТА */
    bool in_xLsClose;                      /* Физический концевой выключатель: заслонка ЗАКРЫТА */
    bool in_xRemoteStart;                  /* Команда дистанционного ручного пуска из SCADA/HMI */
    bool in_xResetAlarm;                   /* Команда сброса зафиксированных аварий от кнопки "Сброс" */

    /* Выходы (VAR_OUTPUT) */
    bool out_xStart;                       /* Команда на физический привод: открыть заслонку */
    bool out_xAlarmOpen;                   /* Аварийный флаг: заслонка не открылась по таймеру контроля */
    bool out_xAlarmClose;                  /* Аварийный флаг: заслонка не закрылась по таймеру контроля */

    /* Внутренние экземпляры ФБ (VAR) */
    S_Ton tonStart;                        /* Таймер задержки открытия заслонки */
    S_Ton tonAlarmClose;                   /* Таймер задержки формирования аварии "Засл. не закрыта" */
    S_Ton tonAlarmOpen;                    /* Таймер задержки формирования аварии "Засл. не открыта" */
    S_Rs  rsAlarmOpen;                     /* Триггер фиксации аварии "Засл. не открыта" */
} S_Damper;

/* Инициализация блока заслонки и привязка структуры параметров */
void fbDamper_Init(S_Damper *stDamper, const S_ParamDamper *stParamDamper);

/* Выполнить один шаг функционального блока заслонки */
void fbDamper(S_Damper *stDamper);

#endif /* USER_ALGORITHM_FB_DAMPER_H_ */