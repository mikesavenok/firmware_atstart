#include "plc/fb/fan.h"
#include <string.h> /* Для системной функции memset */

#define DELAY_OFF_READY_DAMPER 5u

/* Инициализация блока вентилятора и привязка структуры параметров */
void fbFan_Init(S_Fan *stFan, const S_ParamFan *stParamFan)
{
    if (stFan == NULL) // Защита от передачи пустого указателя
    {
        return;
    }

    memset(stFan, 0, sizeof(*stFan)); // Обнуляем всю память структуры блока Вентилятора в ОЗУ

    stFan->in_stParamFan = stParamFan; // Передаем ссылку на настройки вентилятора из энергонезависимой памяти (retain)
}

/* Выполнить один шаг функционального блока заслонки */
void fbFan(S_Fan *stFan)
{
    if (stFan == NULL || stFan->in_stParamFan == NULL) // Проверка указателей перед работой
    {
        return;
    }
    
    /* 1. Сигнал готовности приточной заслонки (xReadyDamper) */    
    stFan->stTofReadyDamper.PT = (uint32_t)DELAY_OFF_READY_DAMPER * 1000u; // Задаем время таймера отключения готовности заслонки. Перевод секунд в мс 
    
    stFan->stTofReadyDamper.IN = stFan->in_xReadyDamper ||  // Условие запуска таймера TOF
                                (!stFan->in_stParamFan->xCheckLsDamper);    
    
    fbTof(&stFan->stTofReadyDamper);  // Вызов библиотечного блока TOF с передачей параметров    
    stFan->xReadyDamper = stFan->stTofReadyDamper.Q;  // Флаг готовности приточной заслонки

    /* 2. Аварии готовности заслонки (out_xAlarmDamper) */    
    stFan->stRsAlarmDamper.SET = (stFan->stTonStart.Q &&   // Условие фиксация аварии 
                                (!stFan->xReadyDamper));   

    stFan->stRsAlarmDamper.RESET1 = stFan->in_xResetAlarm;  // Вход сброса RS триггера (сброс аварии)    
    fbRs(&stFan->stRsAlarmDamper);  // Вызов библиотечного блока RS с передачей параметров     
    stFan->out_xAlarmDamper = stFan->stRsAlarmDamper.Q1;  // Флаг аварии готовности заслонки 

    /* 3. Пуск вентилятора (out_xStart) */                   
    stFan->stTonStart.PT = (uint32_t)stFan->in_stParamFan->uiDelayStartSec * 1000u; // Задаем время таймера пуска вентилятора. Перевод секунд в мс    
    
    stFan->stTonStart.IN = ((!stFan->in_xStandbyGeneral) &&  // Условие запуска таймера TON
                            (!stFan->in_xPreheat) &&
                            (!stFan->out_xStandby) &&
                            (!stFan->in_xRemoteStart) &&
                            stFan->xReadyDamper);  
    
    fbTon(&stFan->stTonStart);  // Вызов библиотечного блока TON с передачей параметров                                          
    stFan->out_xStart =  stFan->stTonStart.Q || stFan->in_xRemoteStart;  // Флаг пуска вентилятора                     

    /* 4. Авария - нет работы вентилятора (out_xAlarmWork) */     
    stFan->stTonAlarmWork.PT = (uint32_t)stFan->in_stParamFan->uiTimeOutWorkSec * 1000u;  // Задаем время таймера фиксации аварии. Перевод секунд в мс
    
    stFan->stTonAlarmWork.IN = (stFan->in_stParamFan->xUseWork && // Условие запуска таймера TON
                            (!stFan->in_xWork) &&
                            stFan->stTonStart.Q );

    fbTon(&stFan->stTonAlarmWork);  // Вызов библиотечного блока TON с передачей параметров                    
    stFan->stRsAlarmWork.SET = stFan->stTonAlarmWork.Q; // Вход RS триггера (фиксация аварии)
    stFan->stRsAlarmWork.RESET1 = stFan->in_xResetAlarm; // Вход сброса RS триггера (сброс аварии)    
    fbRs(&stFan->stRsAlarmWork); // Вызов библиотечного блока RS с передачей параметров     
    stFan->out_xAlarmWork = stFan->stRsAlarmWork.Q1; // Флаг аварии нет работы вентилятора 

    /* 5. Авария - нет перепада давления (out_xAlarmDp) */  
    stFan->stTonAlarmDp.PT = (uint32_t)stFan->in_stParamFan->uiTimeOutDpSec * 1000u;  //Задаем время таймера фиксации аварии. Перевод секунд в мс
    
    stFan->stTonAlarmDp.IN = (stFan->in_stParamFan->xUseDp &&  // Условие запуска таймера TON
                            (!stFan->in_xDp) &&
                            stFan->stTonStart.Q );

    fbTon(&stFan->stTonAlarmDp);  // Вызов библиотечного блока TON с передачей параметров                    
    stFan->stRsAlarmDp.SET = stFan->stTonAlarmDp.Q;  // Вход RS триггера (фиксация аварии)      
    stFan->stRsAlarmDp.RESET1 = stFan->in_xResetAlarm; // Вход сброса RS триггера (сброс аварии)   
    fbRs(&stFan->stRsAlarmDp);  // Вызов библиотечного блока RS с передачей параметров 
    stFan->out_xAlarmDp = stFan->stRsAlarmDp.Q1;  // Флаг аварии нет Dp 
    
    /* 6. Авария ПЧ (out_xAlarmVfd) */  
    stFan->stTonAlarmVfd.PT = (uint32_t)stFan->in_stParamFan->uiDelayAlarmFanSec * 1000u;  //Задаем время таймера фиксации аварии. Перевод секунд в мс
    
    stFan->stTonAlarmVfd.IN = (stFan->in_stParamFan->xUseAlarmFan &&  // Условие запуска таймера TON
                            (!stFan->in_xAlarmVfd));
                            
    fbTon(&stFan->stTonAlarmVfd);  // Вызов библиотечного блока TON с передачей параметров                    
    stFan->stRsAlarmVfd.SET = stFan->stTonAlarmVfd.Q;  // Вход RS триггера (фиксация аварии)      
    stFan->stRsAlarmVfd.RESET1 = stFan->in_xResetAlarm; // Вход сброса RS триггера (сброс аварии)   
    fbRs(&stFan->stRsAlarmVfd);  // Вызов библиотечного блока RS с передачей параметров 
    stFan->out_xAlarmVfd = stFan->stRsAlarmVfd.Q1;  // Флаг аварии ПЧ
    
    /* 7. Контроль внешнего выключателя автоматического режима (out_xNotAuto) */
    stFan->stTonNotAuto.PT = 1000u;  //Задаем время таймера фиксации аварии. Перевод секунд в мс    
    stFan->stTonNotAuto.IN = (!stFan->in_xAutoLocal);  // Условие запуска таймера TON                     
    fbTon(&stFan->stTonNotAuto);  // Вызов библиотечного блока TON с передачей параметров                   
    stFan->out_xNotAuto = stFan->stTonNotAuto.Q;  // Флаг Нет автоматического режима
    
    /* 8. Формируем общий сигнал дежурного режима Вентилятора */
    stFan->out_xStandby = stFan->out_xAlarmWork ||
                        stFan->out_xAlarmDp ||
                        stFan->out_xAlarmVfd ||
                        stFan->out_xAlarmDamper ||
                        stFan->out_xNotAuto;    
                        
    /* 9. Если нет пуска скорость вентилятора  = 0.0 */
                        
}
