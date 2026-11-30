#ifndef USER_ALGORITHM_PROGRAM_PRG_MODBUS_H_
#define USER_ALGORITHM_PROGRAM_PRG_MODBUS_H_

#include <stdbool.h>
#include <stdint.h>

struct S_App;

typedef struct {
    uint32_t step_count; /* Счётчик циклов программы */
} S_PrgModbus;

void PrgModbus_Init(S_PrgModbus *prg);
void PrgModbus(struct S_App *app);

#endif /* USER_ALGORITHM_PROGRAM_PRG_MODBUS_H_ */