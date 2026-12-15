#include "plc/retain.h"

/* Образец заводских настроек (хранится во FLASH, ОЗУ не занимает) */
static const S_Retain stRetainDefaults = {
    .version = 1u,

    /* ЗАСЛОНКА ПРИТОЧНАЯ */
    .stParamDamperSupply = { 
        .xUseLsClose = false,
        .xUseLsOpen = false,
        .uiTravelTimeSec = 45u,
        .uiDelayStartSec = 1u,
    },

    /* ВЕНТИЛЯТОР ПРИТОЧНЫЙ */
    .stParamFanSupply = {
        .rSignalOutMax = 10.0f,
        .rSignalOutMin = 0.0f,
        .rSpeedFan = 70.0f,
        .uiDelayAlarmFanSec = 5u,
        .uiDelayStartSec = 3u,
        .uiTimeOutDpSec = 30u,
        .uiTimeOutWorkSec = 7u,
        .xCheckLsDamper = true,
        .xUseAlarmFan = true,
        .xUseDp = true,
        .xUseWork = true,
    },
};

/* Рабочая структура уставок в ОЗУ */
S_Retain stRetain;

/* Копирует заводские настройки из FLASH в рабочую структуру ОЗУ */
void Retain_LoadDefaults(void)
{
    stRetain = stRetainDefaults; /* Копирование всей структуры целиком */
}