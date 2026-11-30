#ifndef USER_ALGORITHM_STRUCT_H_
#define USER_ALGORITHM_STRUCT_H_

#include <stdbool.h>
#include <stdint.h>

/* Параметры заслонки */
typedef struct {
    bool     xUseLsClose;     /* Концевик закрытого положения */
    bool     xUseLsOpen;      /* Концевик открытого положения */
    uint16_t uiTravelTimeSec; /* Время хода заслонки, сек */
    uint16_t uiDelayStartSec; /* Задержка пуска, сек */
} S_ParamDamper;

#endif /* USER_ALGORITHM_STRUCT_H_ */