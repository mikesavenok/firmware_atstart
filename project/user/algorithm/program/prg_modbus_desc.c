/*
 * prg_modbus_desc.c
 *
 * Таблица дескрипторов переменных карты (адреса, размеры, описания) для
 * автогенерации CSV и документации. Не участвует в цикле реального времени.
 */

#include "algorithm/program/prg_modbus.h"
#include <stddef.h> /* Для системного оператора offsetof (смещение поля в структуре) */

/* Адрес считает компилятор: offsetof внутри блока + смещение блока в сегменте,
   делённое на размер регистра. Поэтому список переменных и карта адресов
   физически не могут разойтись — они строятся из одного X-списка. */

static const S_ModbusRegDesc s_holding_real[] = {
#define MODBUS_DESC_HOLDING_REAL(type, name, var, desc) \
    { #var, desc, (uint16_t)(offsetof(S_ModbusHoldingReal, name) / 2u), 2u },
    MODBUS_HOLDING_REAL_LIST(MODBUS_DESC_HOLDING_REAL)
#undef MODBUS_DESC_HOLDING_REAL
};

static const S_ModbusRegDesc s_holding_int[] = {
#define MODBUS_DESC_HOLDING_INT(type, name, var, desc)                        \
    { #var, desc,                                                             \
      (uint16_t)((sizeof(S_ModbusHoldingReal) + offsetof(S_ModbusHoldingInt, name)) / 2u), 1u },
    MODBUS_HOLDING_INT_LIST(MODBUS_DESC_HOLDING_INT)
#undef MODBUS_DESC_HOLDING_INT
};

static const S_ModbusRegDesc s_input_real[] = {
#define MODBUS_DESC_INPUT_REAL(type, name, var, desc) \
    { #var, desc, (uint16_t)(offsetof(S_ModbusInputReal, name) / 2u), 2u },
    MODBUS_INPUT_REAL_LIST(MODBUS_DESC_INPUT_REAL)
#undef MODBUS_DESC_INPUT_REAL
};

static const S_ModbusRegDesc s_input_int[] = {
#define MODBUS_DESC_INPUT_INT(type, name, var, desc)                          \
    { #var, desc,                                                             \
      (uint16_t)((sizeof(S_ModbusInputReal) + offsetof(S_ModbusInputInt, name)) / 2u), 1u },
    MODBUS_INPUT_INT_LIST(MODBUS_DESC_INPUT_INT)
#undef MODBUS_DESC_INPUT_INT
};

/* Биты: адрес = номер бита (не байта), поэтому смещение берём как есть. */
static const S_ModbusRegDesc s_coils[] = {
#define MODBUS_DESC_COIL(type, name, var, desc) \
    { #var, desc, (uint16_t)offsetof(S_ModbusCoil, name), 1u },
    MODBUS_COIL_LIST(MODBUS_DESC_COIL)
#undef MODBUS_DESC_COIL
};

static const S_ModbusRegDesc s_contacts[] = {
#define MODBUS_DESC_CONTACT(type, name, var, desc) \
    { #var, desc, (uint16_t)offsetof(S_ModbusContact, name), 1u },
    MODBUS_CONTACT_LIST(MODBUS_DESC_CONTACT)
#undef MODBUS_DESC_CONTACT
};

#define MODBUS_COUNT_OF(array) ((uint16_t)(sizeof(array) / sizeof((array)[0])))

/* Возвращает массив дескрипторов выбранного сегмента и записывает число элементов в *count */
const S_ModbusRegDesc *PrgModbus_GetFields(E_ModbusFunction function, uint16_t *count)
{
    static const S_ModbusRegDesc *const lists[MODBUS_FUNCTION_COUNT] = {
        s_holding_real,
        s_holding_int,
        s_input_real,
        s_input_int,
        s_coils,
        s_contacts,
    };
    static const uint16_t sizes[MODBUS_FUNCTION_COUNT] = {
        MODBUS_COUNT_OF(s_holding_real),
        MODBUS_COUNT_OF(s_holding_int),
        MODBUS_COUNT_OF(s_input_real),
        MODBUS_COUNT_OF(s_input_int),
        MODBUS_COUNT_OF(s_coils),
        MODBUS_COUNT_OF(s_contacts),
    };

    /* Проверяем номер сегмента до индексации, чтобы не выйти за границы массива */
    if ((uint32_t)function >= (uint32_t)MODBUS_FUNCTION_COUNT)
    {
        if (count != NULL)
        {
            *count = 0u;
        }

        return NULL;
    }

    if (count != NULL)
    {
        *count = sizes[function];
    }

    return lists[function];
}
