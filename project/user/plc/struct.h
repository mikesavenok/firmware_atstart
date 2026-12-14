#ifndef USER_PLC_STRUCT_H_
#define USER_PLC_STRUCT_H_

#include <stdbool.h>
#include <stdint.h>

/* Параметры заслонки */
typedef struct {
    bool     xUseLsClose;  //Концевик закрытого положения
    bool     xUseLsOpen;  // Концевик открытого положения
    uint16_t uiTravelTimeSec;  // Время хода заслонки, сек
    uint16_t uiDelayStartSec;  // Задержка пуска, сек
} S_ParamDamper;

/* Энергонезависимые параметры вентилятора (аналог S_ParamFan в CODESYS) */
typedef struct {
    // Флаги конфигурации сигналов обратной связи
    bool xCheckLsDamper; // 1=ждать открытие заслонки, 0=запуск по таймеру
    bool xUseWork; // Использовать сигнал подтверждения контактора "Работа"
    bool xUseDp; // Использовать сигнал датчика перепада давления "Dp"
    bool xUseAlarmFan; // Использовать сигнал неисправности ПЧ вентилятора
    
    // Уставки времени и таймауты (секунды)
    uint16_t uiTimeOutWorkSec; // Время ожидания подтверждения контактора "Работа", секунд
    uint16_t uiTimeOutDpSec; // Время ожидания появления перепада давления "Dp", секунд
    uint16_t uiDelayAlarmFanSec; // Задержка фиксации аварии ПЧ при пуске, секунд
    uint16_t uiDelayStartSec; // Задержка пуска вентилятора после команды, секунд 
    
    // Технологические границы и уставки скорости
    float rSpeedFan; // Задание скорости вращения вентилятора (%)
    float rSignalOutMin; // Минимальное значение выходного сигнала (В или мА)
    float rSignalOutMax; // Максимальное значение выходного сигнала (В или мА)
} S_ParamFan;

#endif /* USER_PLC_STRUCT_H_ */