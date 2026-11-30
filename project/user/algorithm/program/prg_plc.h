#ifndef USER_ALGORITHM_PROGRAM_PRG_PLC_H_
#define USER_ALGORITHM_PROGRAM_PRG_PLC_H_

#include <stdbool.h>
#include <stdint.h>

struct S_App; /* Предварительное объявление общей структуры приложения */

typedef struct {
    bool     xStart;     /* Тестовый флаг пуска */
    uint32_t step_count; /* Счётчик циклов программы */
} S_PrgPlc;

void PrgPlc_Init(S_PrgPlc *prg);
void PrgPlc(struct S_App *app);

#endif /* USER_ALGORITHM_PROGRAM_PRG_PLC_H_ */