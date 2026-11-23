/*
 * io_modules.h
 *
 * КАРКАС внутренней шины модулей расширения (KBus) на USART2.
 *
 * Модули не раскладываются в плоскую карту регистров: у каждого свой слот,
 * в котором лежит его паспорт (тип, адрес, имя из XML) и каналы di/do/ai/ao.
 * Так модуль можно добавить, убрать или заменить, не меняя код алгоритма.
 */

#ifndef USER_IOBUS_IO_MODULES_H_
#define USER_IOBUS_IO_MODULES_H_

#include "port/com_port.h"
#include <stdbool.h>
#include <stdint.h>

/* Сколько слотов модулей поддерживаем на одной шине. */
#define KIOS_MODULES_MAX 16

/* Длина строки с именем модуля (берётся из его паспорта в XML). */
#define KIOS_NAME_MAX 24

/* Максимум каналов одного типа в одном модуле. */
#define KIOS_CHANNELS_MAX 16

/* Тип модуля пока неизвестен (слот пустой). */
#define KIOS_MODULE_TYPE_UNKNOWN 0

/* Пустой слот — это нули во всех полях: на это опирается memset() в IoBus_Init(). */
_Static_assert(KIOS_MODULE_TYPE_UNKNOWN == 0, "empty slot must be all-zero");

/* Карточка одного модуля расширения. */
typedef struct {
    bool is_online;                 /* true — модуль отвечает на шине */
    uint16_t module_type;           /* тип модуля из паспорта (XML) */
    uint8_t address;                /* адрес модуля на шине KBus */
    char name[KIOS_NAME_MAX];       /* человекочитаемое имя, например "DI8-DO8" */

    uint8_t di_count;               /* сколько дискретных входов реально есть */
    uint8_t do_count;               /* сколько дискретных выходов реально есть */
    uint8_t ai_count;               /* сколько аналоговых входов реально есть */
    uint8_t ao_count;               /* сколько аналоговых выходов реально есть */

    /* Дискретные каналы — по одному байту на канал (0/1), как coils и
       discrete_inputs в modbus_table.h: на 16 слотов это 512 байт вместо 1024.
       Упаковку «8 каналов в байт» не делаем: на шине каналы всё равно
       передаются байтами состояния, а код алгоритма читается проще. */
    uint8_t di[KIOS_CHANNELS_MAX];          /* значения дискретных входов */
    uint8_t do_channels[KIOS_CHANNELS_MAX]; /* задания дискретных выходов */
    uint16_t ai[KIOS_CHANNELS_MAX];         /* значения аналоговых входов */
    uint16_t ao[KIOS_CHANNELS_MAX];         /* задания аналоговых выходов */

    uint32_t comm_errors;           /* сколько раз модуль не ответил (таймауты) */
} S_IoModule;

/* Шина модулей расширения: порт + слоты модулей. */
typedef struct {
    S_ComPort *port;                /* физический порт шины (USART2 + DMA) */
    uint8_t count;                  /* сколько слотов реально занято */
    S_IoModule modules[KIOS_MODULES_MAX]; /* сами слоты */
} S_IoBus;

/* Привязать шину к порту и обнулить все слоты. */
void IoBus_Init(S_IoBus *bus, S_ComPort *port);

/* КАРКАС: опросить шину и заполнить паспорта модулей. Возвращает число найденных. */
uint8_t IoBus_Scan(S_IoBus *bus);

/* КАРКАС: циклический обмен. Отдаёт модулям свежие выходы (do_channels, ao)
   и забирает входы (di, ai), обновляет is_online и comm_errors.
   Вызывать из задачи алгоритма каждый цикл ПЛК.
   Возвращает true, если ответили все модули из bus->modules[0..count-1]. */
bool IoBus_Poll(S_IoBus *bus);

#endif /* USER_IOBUS_IO_MODULES_H_ */
