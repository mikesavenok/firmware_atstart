/*
 * pls_prg.h
 * PLS_PRG1 — программа обработки ПЛК (аналог POU типа PROGRAM в CODESYS):
 * таймеры TON/TOF/TP, входы и уставки — из карты регистров.
 */

#ifndef USER_PLC_ALGORITHM_PLS_PRG_H_
#define USER_PLC_ALGORITHM_PLS_PRG_H_

#include "iobus/io_modules.h"
#include "modbus/modbus_map.h"
#include "plc/library/standard/timer.h"
#include <stdbool.h>
#include <stdint.h>

/* Экземпляр программы (один на ПЛК, определён в main.c — stPlsPrg). */
typedef struct {
    /* VAR_IN_OUT: образ процесса iobus (понадобится заслонке) */
    S_IoBus *io;
    /* VAR_IN_OUT: карта переменных алгоритма для SCADA */
    S_ModbusMap *map;

    /* VAR: экземпляры ФБ библиотеки */
    S_Ton ton;
    S_Tof tof;
    S_Tp tp;

    uint32_t step_count; /* сколько шагов программы отработано */
} S_PlsPrg;

/* Привязать программу к образу процесса и карте. Вызывать после
   ModbusMap_Init() и IoBus_ConfigureBase(), до запуска планировщика. */
void PlsPrg_Init(S_PlsPrg *prg, S_IoBus *io, S_ModbusMap *map);

/* Один шаг программы: входы таймеров из карты, вызовы ФБ, выходы обратно
   в карту. Вызывать раз в цикл ПЛК (10 мс) между ModbusMap_Apply() и
   ModbusMap_Publish(). */
void PlsPrg_Step(S_PlsPrg *prg);

#endif /* USER_PLC_ALGORITHM_PLS_PRG_H_ */
