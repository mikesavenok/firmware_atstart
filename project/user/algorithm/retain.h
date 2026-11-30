#ifndef USER_ALGORITHM_RETAIN_H_
#define USER_ALGORITHM_RETAIN_H_

#include "algorithm/struct.h"
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t version;           /* Версия карты уставок */
    uint32_t crc;               /* Контрольная сумма (для FLASH/FRAM) */

    S_ParamDamper stDamperSupply;
    S_ParamDamper stDamperExhaust;
} S_Retain;

extern S_Retain stRetain; /* Объявление структуры уставок для остальных файлов */

/* Сброс уставок на заводские значения по умолчанию */
void Retain_LoadDefaults(void);

#endif /* USER_ALGORITHM_RETAIN_H_ */