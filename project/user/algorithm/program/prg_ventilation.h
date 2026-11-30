#ifndef USER_ALGORITHM_PROGRAM_PRG_VENTILATION_H_
#define USER_ALGORITHM_PROGRAM_PRG_VENTILATION_H_

#include <stdbool.h>
#include <stdint.h>
#include "algorithm/fb/damper.h" /* Подключаем описание ФБ воздушной заслонки */

struct S_App;

typedef struct {
    uint32_t step_count; /* Счётчик циклов программы */
    S_Damper fbDamperSupply; /* Экземпляр приточной воздушной заслонки */
} S_PrgVentilation;

void PrgVentilation_Init(S_PrgVentilation *prg);
void PrgVentilation(struct S_App *app);

#endif /* USER_ALGORITHM_PROGRAM_PRG_VENTILATION_H_ */