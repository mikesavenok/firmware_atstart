#include "algorithm/retain.h"

/* Образец заводских настроек (хранится во FLASH, ОЗУ не занимает) */
static const S_Retain stRetainDefaults = {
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

/* Рабочая структура уставок в ОЗУ */
S_Retain stRetain;

/* Копирует заводские настройки из FLASH в рабочую структуру ОЗУ */
void Retain_LoadDefaults(void)
{
    stRetain = stRetainDefaults; /* Копирование всей структуры целиком */
}