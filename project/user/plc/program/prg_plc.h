#ifndef USER_PLC_PROGRAM_PRG_PLC_H_
#define USER_PLC_PROGRAM_PRG_PLC_H_

#include <stdbool.h>
#include <stdint.h>
#include "iobus/io_bus.h"
#include "plc/library/standard/timer.h"
#include "plc/library/standard/trigger.h"

typedef struct {    
    /* Связь с внешними слоями прошивки */
    S_IoBus *stIoBus; 

    /* Глобальные переменные */
    bool xRemoteStartDamperSupply;
    bool xRemoteStartDamperExhaust;
    bool xResetAlarmHmiSupply;

    /* Тест библиотеки STANDARD */
    S_Ton stTon;
    S_Tof stTof;
    S_Tp stTp;
    S_Rs stRs;

    float reserve_real; // Для карты модбас в prg_modbus.h
    uint32_t step_count; // Счётчик циклов программы  
} S_PrgPlc;

void PrgPlc_Init(S_PrgPlc *stPrgPlc, S_IoBus *stIoBus);
void PrgPlc(S_PrgPlc *stPrgPlc);

#endif /* USER_PLC_PROGRAM_PRG_PLC_H_ */