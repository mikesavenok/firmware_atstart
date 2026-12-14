#ifndef USER_PLC_PROGRAM_PRG_VENTILATION_H_
#define USER_PLC_PROGRAM_PRG_VENTILATION_H_

#include <stdbool.h>
#include <stdint.h>
#include "plc/fb/damper.h" // Подключаем ФБ воздушной заслонки
#include "plc/fb/fan.h" // Подключаем ФБ вентилятора

struct S_App;  // это предварительное объявление, т.к. в PrgVentilation нужен указатель S_App *.  

typedef struct {
    uint32_t step_count;  // Счётчик циклов программы 
    S_Damper stParamDamperSupply;  // Экземпляр приточной воздушной заслонки
    S_Fan stParamFanSupply;  // Экземпляр ФБ Вентилятор
} S_PrgVentilation;

void PrgVentilation_Init(S_PrgVentilation *stPrgVentilation);
void PrgVentilation(struct S_App *stApp);

#endif /* USER_PLC_PROGRAM_PRG_VENTILATION_H_ */