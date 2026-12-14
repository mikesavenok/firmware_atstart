#ifndef USER_PLC_PROGRAM_PRG_PLC_H_
#define USER_PLC_PROGRAM_PRG_PLC_H_

#include <stdbool.h>
#include <stdint.h>
#include "plc/library/standard/timer.h"
#include "plc/library/standard/trigger.h"

struct S_App; /* Предварительное объявление общей структуры приложения */

typedef struct {    
    S_Ton stTon;
    S_Tof stTof;
    S_Tp stTp;
    S_Rs stRs;

    uint32_t step_count; /* Счётчик циклов программы */    
} S_PrgPlc;

void PrgPlc_Init(S_PrgPlc *stPrgPlc);
void PrgPlc(struct S_App *stApp);

#endif /* USER_PLC_PROGRAM_PRG_PLC_H_ */