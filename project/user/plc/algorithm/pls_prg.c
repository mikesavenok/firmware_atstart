/*
 * pls_prg.c
 *
 * PLS_PRG1 — каркас программы обработки ПЛК: единственное место, где каналы
 * iobus (slot[0] — бортовые IO платы) связаны с переменными карты регистров.
 *
 * Цепочка одного шага:
 *   slot[0].in_di / in_ai  ->  логика  ->  map->out_*  (для SCADA)
 *                                     \->  slot[0].out_do / out_ao  (на пины)
 */

#include "plc/algorithm/pls_prg.h"

/* Привязка к бортовым каналам платы (слот 0). Если у исполнения платы каналов
   нет, чтение вернёт 0, а запись в выходы просто не дойдёт до пинов —
   это обрабатывает io_board.c по счётчикам каналов слота. */
#define PLS_PRG_DI_ALARM 0u   /* DI1 — внешняя авария */
#define PLS_PRG_DO_RUN 0u     /* DO1 — «программа работает» */
#define PLS_PRG_DO_FAULT 1u   /* DO2 — «авария» */
#define PLS_PRG_AI_PROCESS 0u /* AI1 — измеряемая величина */

/* Биты маски аварий в map->out_alarm (то, что читает SCADA). */
#define PLS_PRG_ALARM_DI 0x0001u    /* авария по DI1 */
#define PLS_PRG_ALARM_IOBUS 0x0002u /* не отвечает модуль расширения */

/* АЦП платы: 12 бит, опорное напряжение 3.3 В. */
#define PLS_PRG_ADC_VREF 3.3f
#define PLS_PRG_ADC_FULL 4095.0f

// =========================================================================
// Доступ к каналам образа процесса
// =========================================================================

/* Бортовой слот (slot 0). NULL, если программа ещё не привязана к шине. */
static S_IoSlot *pls_prg_base_slot(const S_PlsPrg *prg)
{
    if (prg->io == NULL)
    {
        return NULL;
    }

    return &prg->io->slots[KIOS_SLOT_BASE];
}

/* Дискретный вход бортового слота; 0, если такого канала нет. */
static uint8_t pls_prg_read_di(const S_PlsPrg *prg, uint8_t index)
{
    const S_IoSlot *base = pls_prg_base_slot(prg);

    if (base == NULL || index >= base->in_di_count)
    {
        return 0u;
    }

    return (base->in_di[index] != 0u) ? 1u : 0u;
}

/* Аналоговый вход бортового слота в вольтах; 0.0, если канала нет. */
static float pls_prg_read_ai_volts(const S_PlsPrg *prg, uint8_t index)
{
    const S_IoSlot *base = pls_prg_base_slot(prg);

    if (base == NULL || index >= base->in_ai_count)
    {
        return 0.0f;
    }

    return ((float)base->in_ai[index] * PLS_PRG_ADC_VREF) / PLS_PRG_ADC_FULL;
}

/* Выдать значение на дискретный выход бортового слота. */
static void pls_prg_write_do(S_PlsPrg *prg, uint8_t index, bool value)
{
    S_IoSlot *base = pls_prg_base_slot(prg);

    if (base == NULL || index >= base->out_do_count)
    {
        return;
    }

    base->out_do[index] = value ? 1u : 0u;
}

// =========================================================================
// Логика программы
// =========================================================================

/* Команды «Пуск»/«Стоп» из карты — это уровни, а не импульсы, поэтому ловим
   фронт: пока SCADA держит бит, повторного пуска не будет. */
static void pls_prg_apply_commands(S_PlsPrg *prg)
{
    const bool start_edge = prg->map->fc01_start_request && !prg->prev_start_request;
    const bool stop_edge = prg->map->fc01_stop_request && !prg->prev_stop_request;

    prg->prev_start_request = prg->map->fc01_start_request;
    prg->prev_stop_request = prg->map->fc01_stop_request;

    if (stop_edge)
    {
        prg->state = PLS_PRG_STATE_IDLE;
        return;
    }

    if (start_edge)
    {
        prg->state = PLS_PRG_STATE_RUN;
    }
}

/* Маска аварий: внешний DI1 и пропажа связи с модулями расширения. */
static uint16_t pls_prg_alarm_mask(const S_PlsPrg *prg)
{
    uint16_t alarm = 0u;

    if (pls_prg_read_di(prg, PLS_PRG_DI_ALARM) != 0u)
    {
        alarm |= PLS_PRG_ALARM_DI;
    }

    /* Бортовой слот «на связи» всегда, поэтому сравниваем с count + 1:
       если ответили не все слоты — на шине пропал модуль. */
    if (prg->io != NULL && prg->io->out_online_count < (uint8_t)(prg->io->count + 1u))
    {
        alarm |= PLS_PRG_ALARM_IOBUS;
    }

    return alarm;
}

/* Авария по DI1 останавливает программу; снимается только командой «Сброс» —
   квитирование, как у аварийного останова в ПЛК. */
static void pls_prg_apply_fault(S_PlsPrg *prg)
{
    if ((prg->map->fc04_alarm & PLS_PRG_ALARM_DI) != 0u)
    {
        prg->state = PLS_PRG_STATE_FAULT;
        return;
    }

    if (!prg->map->fc01_reset_request || prg->state != PLS_PRG_STATE_FAULT)
    {
        return;
    }

    prg->state = PLS_PRG_STATE_IDLE;
}

/* Выходы программы: сначала в карту для SCADA, затем на пины платы. */
static void pls_prg_update_outputs(S_PlsPrg *prg)
{
    const bool running = (prg->state == PLS_PRG_STATE_RUN);
    const bool fault = (prg->state == PLS_PRG_STATE_FAULT);

    prg->map->fc02_running = running;
    prg->map->fc02_fault = fault;
    prg->map->fc02_ready = !fault;
    prg->map->fc04_status = (int16_t)prg->state;
    prg->map->fc04_actual = pls_prg_read_ai_volts(prg, PLS_PRG_AI_PROCESS);

    /* Регулятора пока нет: выход повторяет задание. По этому «passthrough»
       в SCADA сразу видно, что цепочка «уставка -> карта -> программа ->
       карта» жива, ещё до появления ПИ-регулятора. */
    prg->map->fc04_output = prg->map->fc03_setpoint;

    /* Обратная связь на железо: «работает» и «авария» видны на DO1/DO2 */
    pls_prg_write_do(prg, PLS_PRG_DO_RUN, running);
    pls_prg_write_do(prg, PLS_PRG_DO_FAULT, fault);
}

// =========================================================================
// Публичный API
// =========================================================================
void PlsPrg_Init(S_PlsPrg *prg, S_IoBus *io, S_ModbusMap *map)
{
    if (prg == NULL)
    {
        return;
    }

    prg->io = io;
    prg->map = map;
    prg->state = PLS_PRG_STATE_IDLE;
    prg->prev_start_request = false;
    prg->prev_stop_request = false;
    prg->step_count = 0u;

    if (map == NULL)
    {
        return;
    }

    /* Выходы на старте сняты: алгоритм выставит их на первом же шаге */
    map->fc02_running = false;
    map->fc02_fault = false;
    map->fc02_ready = false;
    map->fc04_status = (int16_t)PLS_PRG_STATE_IDLE;
    map->fc04_alarm = 0u;
}

void PlsPrg_Step(S_PlsPrg *prg)
{
    if (prg == NULL || prg->map == NULL)
    {
        return;
    }

    /* 1. Аварии, команды, квитирование */
    prg->map->fc04_alarm = pls_prg_alarm_mask(prg);
    pls_prg_apply_commands(prg);
    pls_prg_apply_fault(prg);

    /* 2. Выходы: карта (SCADA) и пины платы */
    pls_prg_update_outputs(prg);

    prg->step_count++;
}

