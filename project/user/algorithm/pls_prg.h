/*
 * pls_prg.h
 *
 * PLS_PRG1 — программа обработки ПЛК (аналог POU типа PROGRAM в CODESYS).
 *
 * Как устроены VAR_INPUT / VAR_OUTPUT программы:
 *   - они лежат в S_ModbusMap (in_setpoint, in_start_request ... out_actual,
 *     out_running ...) — ровно как переменные программы, привязанные к
 *     fbModbusTCPSlave. Поэтому SCADA видит их напрямую, без промежуточной
 *     копии;
 *   - в S_PlsPrg лежит только VAR (внутреннее состояние) и две ссылки
 *     VAR_IN_OUT: на образ процесса iobus и на карту регистров.
 *
 * Правило обмена: программа ТОЛЬКО читает in_* и пишет out_*; мьютекс таблицы
 * и транспорт её не касаются — это делает ModbusMap_Apply/Publish.
 */

#ifndef USER_ALGORITHM_PLS_PRG_H_
#define USER_ALGORITHM_PLS_PRG_H_

#include "iobus/io_modules.h"
#include "modbus/modbus_map.h"
#include <stdbool.h>
#include <stdint.h>

/* Состояние программы: аналог машинного автомата из CASE в МЭК. */
#define PLS_PRG_STATE_IDLE 0  /* готов, выходы сняты */
#define PLS_PRG_STATE_RUN 1   /* работает */
#define PLS_PRG_STATE_FAULT 2 /* авария, ждёт сброса */

/* Экземпляр программы (один на ПЛК, определен в main.c — stPlsPrg). */
typedef struct {
    /* VAR_IN_OUT: образ процесса iobus (slot[0] — бортовые каналы платы) */
    S_IoBus *io;
    /* VAR_IN_OUT: карта переменных алгоритма для SCADA */
    S_ModbusMap *map;

    /* VAR: внутреннее состояние программы */
    uint8_t state;             /* PLS_PRG_STATE_* */
    bool prev_start_request;   /* предыдущее значение бита «Пуск» (ловим фронт) */
    bool prev_stop_request;    /* предыдущее значение бита «Стоп» */
    uint32_t step_count;       /* сколько шагов программы отработано */
} S_PlsPrg;

/* Привязать программу к образу процесса и карте. Вызывать после
   ModbusMap_Init() и IoBus_ConfigureBase(), до запуска планировщика. */
void PlsPrg_Init(S_PlsPrg *prg, S_IoBus *io, S_ModbusMap *map);

/* Один шаг программы: прочитать входы образа процесса, отработать логику,
   выставить выходы в слот 0 и в карту. Вызывать раз в цикл ПЛК (10 мс)
   между ModbusMap_Apply() и ModbusMap_Publish(). */
void PlsPrg_Step(S_PlsPrg *prg);

#endif /* USER_ALGORITHM_PLS_PRG_H_ */
