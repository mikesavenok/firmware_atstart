#ifndef USER_PLC_FB_FAN_H_
#define USER_PLC_FB_FAN_H_

#include "plc/struct.h"
#include "plc/library/standard/timer.h"
#include "plc/library/standard/trigger.h"
#include <stdbool.h>
#include <stdint.h>

/* Функциональный блок управления вентилятором (Fan из CODESYS) */
typedef struct {
    /* Входы (VAR_INPUT) */
    const S_ParamFan *in_stParamFan;  // Структура настроек вентилятора
    bool in_xStandbyGeneral;  // Внешний сигнал перехода в дежурный режим (от блока Standby)
    bool in_xPreheat;  // Сигнал активного режима предварительного прогрева калорифера
    bool in_xReadyDamper;  // Разрешение пуска от заслонки (физический концевой выключатель)
    bool in_xAutoLocal;  // Включен автоматический режим вентилятора
    bool in_xWork;  // Физический сигнал подтверждения работы контактора
    bool in_xDp;  // Физический сигнал от датчика перепада давления
    bool in_xAlarmVfd;  // Сигнал аварии/неисправности с частотного преобразователя (ПЧ)
    bool in_xRemoteStart;  // Пуск в дистанционном режиме
    bool in_xResetAlarm;  // Команда сброса аварий

    /* Выходы (VAR_OUTPUT) */
    bool out_xStart;  // Команда на пуск двигателя вентилятора
    float out_rFanSpeed;  // Задание частоты вращения на ПЧ вентилятора (0..100%)
    float out_rFanPhys;  // Управляющий сигнал на вентилятор, В или мА
    bool out_xStandby;  // Дежурный режим вентилятора   
    bool out_xAlarmWork;  // Флаг аварии: отказ контактора (нет подтверждения работы)
    bool out_xAlarmDp;  // Флаг аварии: отсутствие перепада давления воздуха
    bool out_xAlarmVfd;  // Флаг аварии: неисправность частотного преобразователя 
    bool out_xAlarmDamper;  // Флаг аварии: во время работы вентилятора    
    bool out_xNotAuto;  // Флаг останова: тумблер управления переведен в ручной режим 

    /* Внутренние переменные и экземпляры ФБ (VAR) */
    S_Rs stRsAlarmWork; // Триггер аварии нет Работы
    S_Rs stRsAlarmDp; // Триггер аварии нет dP
    S_Rs stRsAlarmVfd; // Триггер аварии ПЧ
    S_Rs stRsAlarmDamper; // Триггер аварии заслонки 
    S_Ton stTonStart; // Таймер задержки пуска вентилятора 
    S_Ton stTonNotAuto; // Таймер задержки включения дежурного режима по отсутствию АВТ режима
    S_Ton stTonAlarmWork; // Таймер задержки формирования отказа - Нет работы вентилятора
    S_Ton stTonAlarmDp; // Таймер задержки формирования отказа - Нет dP вентилятора
    S_Ton stTonAlarmVfd; // Таймер задержки формирования отказа - Авария ПЧ вентилятора 
    S_Tof stTofReadyDamper; // Таймер задержки отключения сигнала - Заслонка открыта
    bool xReadyDamper; // Заслонка открыта
    bool xRemoteStart; // Пуск в дистанционном режиме 
} S_Fan;

/* Инициализация блока вентилятора и привязка структуры параметров */
void fbFan_Init(S_Fan *stFan, const S_ParamFan *stParamFan);

/* Выполнить один шаг функционального блока вентилятора */
void fbFan(S_Fan *stFan);

#endif /* USER_PLC_FB_FAN_H_ */