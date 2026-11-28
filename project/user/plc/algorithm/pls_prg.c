/*
 * pls_prg.c
 * PLS_PRG1 — цикл программы: входы таймеров из карты, вызовы ФБ, выходы
 * обратно в карту. Обмен с таблицей Modbus делает ModbusMap_Apply/Publish.
 */

#include "plc/algorithm/pls_prg.h"
#include <string.h>

/* Входы и уставки таймеров — из карты (уже прочитаны ModbusMap_Apply). */
static void pls_prg_read_inputs(S_PlsPrg *prg)
{
    prg->ton.IN = prg->map->fc01_ton_in;
    prg->ton.PT = prg->map->fc03_ton_pt;
    prg->tof.IN = prg->map->fc01_tof_in;
    prg->tof.PT = prg->map->fc03_tof_pt;
    prg->tp.IN = prg->map->fc01_tp_in;
    prg->tp.PT = prg->map->fc03_tp_pt;
}

/* Выходы и прошедшее время — в карту (ModbusMap_Publish заберёт). */
static void pls_prg_write_outputs(S_PlsPrg *prg)
{
    prg->map->fc02_ton_q = prg->ton.Q;
    prg->map->fc04_ton_et = (uint16_t)prg->ton.ET;
    prg->map->fc02_tof_q = prg->tof.Q;
    prg->map->fc04_tof_et = (uint16_t)prg->tof.ET;
    prg->map->fc02_tp_q = prg->tp.Q;
    prg->map->fc04_tp_et = (uint16_t)prg->tp.ET;
}

void PlsPrg_Init(S_PlsPrg *prg, S_IoBus *io, S_ModbusMap *map)
{
    if (prg == NULL)
    {
        return;
    }

    memset(prg, 0, sizeof(*prg));
    prg->io = io;
    prg->map = map;
}

void PlsPrg_Step(S_PlsPrg *prg)
{
    if (prg == NULL || prg->map == NULL)
    {
        return;
    }

    pls_prg_read_inputs(prg);

    /* Вызовы ФБ — как в CODESYS: раз в цикл программы */
    fbTon(&prg->ton);
    fbTof(&prg->tof);
    fbTp(&prg->tp);

    pls_prg_write_outputs(prg);

    prg->step_count++;
}
