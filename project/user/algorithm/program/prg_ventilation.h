#ifndef USER_ALGORITHM_PROGRAM_PRG_VENTILATION_H_
#define USER_ALGORITHM_PROGRAM_PRG_VENTILATION_H_

#include <stdbool.h>
#include <stdint.h>

struct S_App;

typedef struct {
    uint32_t step_count; /* Счётчик циклов программы */
} S_PrgVentilation;

void PrgVentilation_Init(S_PrgVentilation *prg);
void PrgVentilation(struct S_App *app);

#endif /* USER_ALGORITHM_PROGRAM_PRG_VENTILATION_H_ */