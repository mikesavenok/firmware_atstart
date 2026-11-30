#ifndef USER_ALGORITHM_GVL_RETAIN_H_
#define USER_ALGORITHM_GVL_RETAIN_H_

#include "algorithm/struct.h"
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t version;           /* Версия карты уставок */
    uint32_t crc;               /* Контрольная сумма (для FLASH/FRAM) */

    S_ParamDamper stDamperSupply;
    S_ParamDamper stDamperExhaust;
} S_GvlRetain;

extern S_GvlRetain gvl_retain; /* Объявление переменной для остальных файлов. Создание в .c  */

/* Сброс уставок на заводские значения по умолчанию */
void GvlRetain_LoadDefaults(void);

#endif /* USER_ALGORITHM_GVL_RETAIN_H_ */