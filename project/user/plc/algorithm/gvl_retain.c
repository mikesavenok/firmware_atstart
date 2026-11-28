#include "plc/algorithm/gvl_retain.h"

/* Образец заводских настроек (хранится во FLASH, ОЗУ не занимает) */
static const S_GvlRetain s_defaults = {
    .version = 1u,

    .stDamperSupply = {
        .xUseLsClose     = false,
        .xUseLsOpen      = false,
        .uiTravelTimeSec = 45u,
        .uiDelayStartSec = 1u,
    },

    .stDamperExhaust = {
        .xUseLsClose     = false,
        .xUseLsOpen      = false,
        .uiTravelTimeSec = 45u,
        .uiDelayStartSec = 1u,
    },
};

/* Рабочая структура уставок в ОЗУ  */
S_GvlRetain gvl_retain;

/* Копирует только при прошивке платы */
void GvlRetain_LoadDefaults(void)
{
    gvl_retain = s_defaults;
}