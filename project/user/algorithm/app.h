#ifndef USER_ALGORITHM_APP_H_
#define USER_ALGORITHM_APP_H_

#include "iobus/io_bus.h"
#include "modbus/modbus_table.h"
#include "algorithm/retain.h"
#include "algorithm/program/prg_plc.h"
#include "algorithm/program/prg_ventilation.h"
#include "algorithm/program/prg_modbus.h"
#include <stdbool.h>
#include <stdint.h>

/* Единое пространство приложения ПЛК (аналог GVL + программы в CODESYS) */
typedef struct S_App {
    /* Связь с внешними слоями прошивки */
    S_IoBus *io; /* VAR_IN_OUT: образ процесса iobus (slot[0] — бортовые IO) */

    /* Глобальные переменные (аналог GVL в CODESYS) */
    bool xRemoteStartDamperSupply;
    bool xRemoteStartDamperExhaust;
    bool xResetAlarmHmiSupply;

    /* Экземпляры трёх программ цикла */
    S_PrgPlc         plc;
    S_PrgVentilation ventilation;
    S_PrgModbus      modbus;

    /* Диагностика и служебные поля для карты Modbus */
    uint32_t cycle_count;     /* Общий счётчик циклов приложения */
    uint16_t cycle_count_u16; /* 16-битный счётчик циклов ПЛК (для FC04) */
    float    reserve_real;    /* Временный резерв для непустого сегмента REAL */
} S_App;

/* Привязать шину и таблицу Modbus, инициализировать все программы */
void App_Init(S_App *app, S_IoBus *io, S_ModbusTable *table);

/* Выполнить один цикл приложения (PrgPlc -> PrgVentilation -> PrgModbus) */
void App_Run(S_App *app);

#endif /* USER_ALGORITHM_APP_H_ */