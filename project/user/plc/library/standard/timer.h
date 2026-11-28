#ifndef USER_PLC_LIBRARY_STANDARD_TIMER_H_
#define USER_PLC_LIBRARY_STANDARD_TIMER_H_

#include <stdbool.h>
#include <stdint.h>
#include "FreeRTOS.h"

/* Таймер задержки включения (аналог TON из CODESYS) */
typedef struct {
    bool     IN; /* вход запуска таймера */
    uint32_t PT; /* уставка времени, мс */
    bool     Q;  /* выход таймера */
    uint32_t ET; /* прошедшее время, мс */
    TickType_t tStart; /* время момента запуска */
} S_Ton;

/* Таймер задержки выключения (аналог TOF из CODESYS) */
typedef struct {
    bool     IN; /* вход управления таймером */
    uint32_t PT; /* уставка времени, мс */
    bool     Q;  /* выход таймера */
    uint32_t ET; /* прошедшее время, мс */
    TickType_t tStart; /* время момента запуска */
} S_Tof;

/* Импульсный таймер (аналог TP из CODESYS) */
typedef struct {
    bool     IN;      /* вход запуска импульса */
    uint32_t PT;      /* длительность импульса, мс */
    bool     Q;       /* выход импульса */
    uint32_t ET;      /* прошедшее время, мс */
    bool     prev_in; /* прошлое состояние входа IN (для ловли фронта) */
    TickType_t tStart; /* время момента запуска */
} S_Tp;

/* Таймер задержки включения TON */
void fbTon(S_Ton *stTon);

/* Таймер задержки выключения TOF с интервалом dt_ms */
void fbTof(S_Tof *stTon);

/* Формирует выходной импульс заданной длины по переднему фронту входного сигнала */
void fbTp(S_Tp *stTon);

#endif /* USER_PLC_LIBRARY_STANDARD_TIMER_H_ */