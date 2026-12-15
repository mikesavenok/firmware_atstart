#ifndef USER_PLC_PROGRAM_PRG_VENTILATION_H_
#define USER_PLC_PROGRAM_PRG_VENTILATION_H_

#include <stdbool.h>
#include <stdint.h>
#include "plc/program/prg_plc.h" // Подключаем данные из главной программы
#include "plc/fb/damper.h" // Подключаем ФБ воздушной заслонки
#include "plc/fb/fan.h" // Подключаем ФБ вентилятора 

typedef struct {
    const S_PrgPlc *in_stPrgPlc; // Входные сигналы и флаги из PrgPlc (только чтение)  

    S_Damper stDamperSupply;  // Экземпляр приточной воздушной заслонки
    S_Fan stFanSupply;  // Экземпляр ФБ Вентилятор

    uint32_t step_count;  // Счётчик циклов программы 
    
} S_PrgVentilation;

void PrgVentilation_Init(S_PrgVentilation *stPrgVentilation, const S_PrgPlc *stPrgPlc);
void PrgVentilation(S_PrgVentilation *stPrgVentilation);

#endif /* USER_PLC_PROGRAM_PRG_VENTILATION_H_ */