/*
 * modbus_table.c
 *
 * Разбор чистого PDU (без адреса, без CRC и без MBAP-заголовка) и работа
 * с 4-сегментной таблицей ПЛК. Этим файлом пользуются и RTU-slave, и TCP-slave,
 * поэтому про транспорт здесь ничего нет.
 */

#include "modbus/modbus_table.h"
#include <string.h> // Для memset, memcpy

// =========================================================================
// Маленькие помощники, чтобы основной код читался как обычный текст
// =========================================================================

/* Собрать 16-битное число из двух байт: старший байт идёт первым (big-endian). */
static uint16_t modbus_get_u16(const uint8_t *buf)
{
    return (uint16_t)(((uint16_t)buf[0] << 8) | (uint16_t)buf[1]);
}

/* Положить 16-битное число в два байта: старший байт первым. */
static void modbus_put_u16(uint8_t *buf, uint16_t value)
{
    buf[0] = (uint8_t)(value >> 8);
    buf[1] = (uint8_t)(value & 0xFF);
}

/* Ответ-исключение Modbus: код функции со взведённым старшим битом + код ошибки.
   Возвращает длину такого ответа в байтах (всегда 2). */
static uint16_t modbus_exception(uint8_t *response, uint8_t function, uint8_t code)
{
    response[0] = (uint8_t)(function | 0x80);
    response[1] = code;
    return 2;
}

// =========================================================================
// 1. Инициализация таблицы и работа с мьютексом
// =========================================================================
void ModbusTable_Init(S_ModbusSlaveTable *table)
{
    if (table == NULL) {
        return;
    }

    // Обнуляем все четыре сегмента: таблица должна стартовать с чистого листа
    memset(table->coils, 0, sizeof(table->coils));
    memset(table->discrete_inputs, 0, sizeof(table->discrete_inputs));
    memset(table->input_registers, 0, sizeof(table->input_registers));
    memset(table->holding_registers, 0, sizeof(table->holding_registers));

    // Мьютекс создаём до запуска планировщика — так безопаснее
    table->mutex = xSemaphoreCreateMutex();

    table->total_requests = 0;
    table->exception_count = 0;
}

bool ModbusTable_Lock(S_ModbusSlaveTable *table)
{
    if (table == NULL || table->mutex == NULL) {
        return false;
    }

    // Ждём мьютекс сколько нужно (portMAX_DELAY): доступ к таблице короткий
    return (xSemaphoreTake(table->mutex, portMAX_DELAY) == pdTRUE);
}

void ModbusTable_Unlock(S_ModbusSlaveTable *table)
{
    if (table != NULL && table->mutex != NULL) {
        xSemaphoreGive(table->mutex);
    }
}

// =========================================================================
// 2. Чтение: 0x01 катушки, 0x02 дискретные входы
// =========================================================================
static uint16_t modbus_read_bits(const uint8_t *request, uint16_t request_len,
                                 uint8_t *response, uint16_t response_max,
                                 const uint8_t *bits, uint16_t bits_count)
{
    // Запрос: код функции(1) + начальный адрес(2) + количество(2) — ровно 5 байт.
    // Лишние байты в конце — это уже не тот запрос, который описан стандартом
    if (request_len != 5) {
        return modbus_exception(response, request[0], MODBUS_EX_ILLEGAL_DATA_VALUE);
    }

    uint16_t start = modbus_get_u16(&request[1]);
    uint16_t quantity = modbus_get_u16(&request[3]);

    // Лимит функций 0x01/0x02 — от 1 до 2000 бит за один запрос
    if (quantity < 1 || quantity > MODBUS_MAX_READ_BITS) {
        return modbus_exception(response, request[0], MODBUS_EX_ILLEGAL_DATA_VALUE);
    }

    // Проверяем границы сегмента: запрос не должен выйти за конец массива
    if ((uint32_t)start + (uint32_t)quantity > (uint32_t)bits_count) {
        return modbus_exception(response, request[0], MODBUS_EX_ILLEGAL_DATA_ADDRESS);
    }

    uint16_t byte_count = (uint16_t)((quantity + 7) / 8); // сколько байт данных в ответе
    if ((uint16_t)(2 + byte_count) > response_max) {
        return 0; // ответ не влезает в буфер — отвечать нечем
    }

    response[0] = request[0];   // код функции
    response[1] = (uint8_t)byte_count;

    // Сначала очищаем байты данных, потом выставляем нужные биты:
    // первый бит ответа — младший разряд первого байта данных
    memset(&response[2], 0, byte_count);
    for (uint16_t i = 0; i < quantity; i++) {
        if (bits[start + i] != 0) {
            response[2 + (i / 8)] |= (uint8_t)(1u << (i % 8));
        }
    }

    return (uint16_t)(2 + byte_count);
}

// =========================================================================
// 3. Чтение: 0x03 регистры хранения, 0x04 входные регистры
// =========================================================================
static uint16_t modbus_read_registers(const uint8_t *request, uint16_t request_len,
                                      uint8_t *response, uint16_t response_max,
                                      const uint16_t *registers, uint16_t registers_count)
{
    // Запрос: код функции(1) + начальный адрес(2) + количество(2) — ровно 5 байт
    if (request_len != 5) {
        return modbus_exception(response, request[0], MODBUS_EX_ILLEGAL_DATA_VALUE);
    }

    uint16_t start = modbus_get_u16(&request[1]);
    uint16_t quantity = modbus_get_u16(&request[3]);

    // Лимит функций 0x03/0x04 — от 1 до 125 регистров за один запрос
    if (quantity < 1 || quantity > MODBUS_MAX_READ_REGISTERS) {
        return modbus_exception(response, request[0], MODBUS_EX_ILLEGAL_DATA_VALUE);
    }

    if ((uint32_t)start + (uint32_t)quantity > (uint32_t)registers_count) {
        return modbus_exception(response, request[0], MODBUS_EX_ILLEGAL_DATA_ADDRESS);
    }

    uint16_t byte_count = (uint16_t)(quantity * 2); // один регистр = 2 байта
    if ((uint16_t)(2 + byte_count) > response_max) {
        return 0;
    }

    response[0] = request[0];
    response[1] = (uint8_t)byte_count;

    for (uint16_t i = 0; i < quantity; i++) {
        modbus_put_u16(&response[2 + i * 2], registers[start + i]);
    }

    return (uint16_t)(2 + byte_count);
}

// =========================================================================
// 4. Запись: 0x05 одна катушка, 0x06 один регистр
// =========================================================================
static uint16_t modbus_write_single_coil(const uint8_t *request, uint16_t request_len,
                                         uint8_t *response, uint16_t response_max,
                                         uint8_t *coils, uint16_t coils_count)
{
    // Запрос: функция(1) + адрес(2) + значение(2) — ровно 5 байт
    if (request_len != 5) {
        return modbus_exception(response, request[0], MODBUS_EX_ILLEGAL_DATA_VALUE);
    }

    uint16_t address = modbus_get_u16(&request[1]);
    uint16_t value = modbus_get_u16(&request[3]);

    // По стандарту 0xFF00 = включить, 0x0000 = выключить, всё остальное — ошибка
    if (value != 0xFF00 && value != 0x0000) {
        return modbus_exception(response, request[0], MODBUS_EX_ILLEGAL_DATA_VALUE);
    }

    if (address >= coils_count) {
        return modbus_exception(response, request[0], MODBUS_EX_ILLEGAL_DATA_ADDRESS);
    }

    coils[address] = (value == 0xFF00) ? 1 : 0;

    // Ответ на 0x05 — точное эхо запроса (те же 5 байт)
    if (response_max < 5) {
        return 0;
    }
    memcpy(response, request, 5);
    return 5;
}

static uint16_t modbus_write_single_register(const uint8_t *request, uint16_t request_len,
                                             uint8_t *response, uint16_t response_max,
                                             uint16_t *registers, uint16_t registers_count)
{
    // Запрос: функция(1) + адрес(2) + значение(2) — ровно 5 байт
    if (request_len != 5) {
        return modbus_exception(response, request[0], MODBUS_EX_ILLEGAL_DATA_VALUE);
    }

    uint16_t address = modbus_get_u16(&request[1]);

    if (address >= registers_count) {
        return modbus_exception(response, request[0], MODBUS_EX_ILLEGAL_DATA_ADDRESS);
    }

    registers[address] = modbus_get_u16(&request[3]);

    // Ответ на 0x06 — тоже точное эхо запроса
    if (response_max < 5) {
        return 0;
    }
    memcpy(response, request, 5);
    return 5;
}

// =========================================================================
// 5. Запись: 0x0F несколько катушек, 0x10 несколько регистров
// =========================================================================
static uint16_t modbus_write_multiple_coils(const uint8_t *request, uint16_t request_len,
                                            uint8_t *response, uint16_t response_max,
                                            uint8_t *coils, uint16_t coils_count)
{
    // Запрос: функция(1) + адрес(2) + количество(2) + число байт(1) + данные(N)
    if (request_len < 6) {
        return modbus_exception(response, request[0], MODBUS_EX_ILLEGAL_DATA_VALUE);
    }

    uint16_t start = modbus_get_u16(&request[1]);
    uint16_t quantity = modbus_get_u16(&request[3]);
    uint8_t byte_count = request[5];

    // Лимит функции 0x0F — от 1 до 1968 катушек за один запрос (MODBUS_MAX_WRITE_BITS)
    if (quantity < 1 || quantity > MODBUS_MAX_WRITE_BITS) {
        return modbus_exception(response, request[0], MODBUS_EX_ILLEGAL_DATA_VALUE);
    }

    // Число байт данных должно соответствовать количеству катушек
    if (byte_count != (uint8_t)((quantity + 7) / 8)) {
        return modbus_exception(response, request[0], MODBUS_EX_ILLEGAL_DATA_VALUE);
    }

    // Кадр должен быть ровно той длины, которую объявил сам запрос: лишний хвост — ошибка
    if (request_len != (uint16_t)(6 + byte_count)) {
        return modbus_exception(response, request[0], MODBUS_EX_ILLEGAL_DATA_VALUE);
    }

    if ((uint32_t)start + (uint32_t)quantity > (uint32_t)coils_count) {
        return modbus_exception(response, request[0], MODBUS_EX_ILLEGAL_DATA_ADDRESS);
    }

    // Раскладываем биты: первый бит — младший разряд первого байта данных
    for (uint16_t i = 0; i < quantity; i++) {
        coils[start + i] = (uint8_t)((request[6 + (i / 8)] >> (i % 8)) & 0x01);
    }

    // Ответ на 0x0F: функция + начальный адрес + количество (5 байт)
    if (response_max < 5) {
        return 0;
    }
    memcpy(response, request, 5);
    return 5;
}

static uint16_t modbus_write_multiple_registers(const uint8_t *request, uint16_t request_len,
                                                uint8_t *response, uint16_t response_max,
                                                uint16_t *registers, uint16_t registers_count)
{
    if (request_len < 6) {
        return modbus_exception(response, request[0], MODBUS_EX_ILLEGAL_DATA_VALUE);
    }

    uint16_t start = modbus_get_u16(&request[1]);
    uint16_t quantity = modbus_get_u16(&request[3]);
    uint8_t byte_count = request[5];

    // Лимит функции 0x10 — от 1 до 123 регистров за один запрос (MODBUS_MAX_WRITE_REGISTERS)
    if (quantity < 1 || quantity > MODBUS_MAX_WRITE_REGISTERS) {
        return modbus_exception(response, request[0], MODBUS_EX_ILLEGAL_DATA_VALUE);
    }

    // Один регистр — это 2 байта данных
    if (byte_count != (uint8_t)(quantity * 2)) {
        return modbus_exception(response, request[0], MODBUS_EX_ILLEGAL_DATA_VALUE);
    }

    // Длина кадра должна совпадать с объявленной: лишний хвост — ошибка
    if (request_len != (uint16_t)(6 + byte_count)) {
        return modbus_exception(response, request[0], MODBUS_EX_ILLEGAL_DATA_VALUE);
    }

    if ((uint32_t)start + (uint32_t)quantity > (uint32_t)registers_count) {
        return modbus_exception(response, request[0], MODBUS_EX_ILLEGAL_DATA_ADDRESS);
    }

    for (uint16_t i = 0; i < quantity; i++) {
        registers[start + i] = modbus_get_u16(&request[6 + i * 2]);
    }

    if (response_max < 5) {
        return 0;
    }
    memcpy(response, request, 5);
    return 5;
}

// =========================================================================
// 6. Главная функция: разобрать PDU запроса и собрать PDU ответа
// =========================================================================
uint16_t ModbusTable_ProcessPdu(S_ModbusSlaveTable *table,
                                const uint8_t *request, uint16_t request_len,
                                uint8_t *response, uint16_t response_max)
{
    // Без таблицы и без буферов работать не с чем
    if (table == NULL || request == NULL || response == NULL) {
        return 0;
    }

    // В PDU должен быть хотя бы код функции, и он не может быть длиннее 253 байт
    if (request_len < 1 || request_len > MODBUS_PDU_MAX_SIZE || response_max < 2) {
        return 0;
    }

    // Таблицу могут одновременно трогать задача RTU, задача TCP и задача алгоритма,
    // поэтому на время разбора захватываем мьютекс (вторая задача подождёт)
    if (ModbusTable_Lock(table) == false) {
        return 0;
    }

    uint16_t response_len;

    // Код функции — это первый байт PDU. Выбираем обработчик по нему.
    switch (request[0])
    {
        case MODBUS_FC_READ_COILS:
            response_len = modbus_read_bits(request, request_len, response, response_max,
                                            table->coils, MODBUS_COILS_COUNT);
            break;

        case MODBUS_FC_READ_DISCRETE_INPUTS:
            response_len = modbus_read_bits(request, request_len, response, response_max,
                                            table->discrete_inputs, MODBUS_DISCRETE_INPUTS_COUNT);
            break;

        case MODBUS_FC_READ_HOLDING_REGISTERS:
            response_len = modbus_read_registers(request, request_len, response, response_max,
                                                 table->holding_registers,
                                                 MODBUS_HOLDING_REGISTERS_COUNT);
            break;

        case MODBUS_FC_READ_INPUT_REGISTERS:
            response_len = modbus_read_registers(request, request_len, response, response_max,
                                                 table->input_registers,
                                                 MODBUS_INPUT_REGISTERS_COUNT);
            break;

        case MODBUS_FC_WRITE_SINGLE_COIL:
            response_len = modbus_write_single_coil(request, request_len, response,
                                                    response_max, table->coils,
                                                    MODBUS_COILS_COUNT);
            break;

        case MODBUS_FC_WRITE_SINGLE_REGISTER:
            response_len = modbus_write_single_register(request, request_len, response,
                                                        response_max, table->holding_registers,
                                                        MODBUS_HOLDING_REGISTERS_COUNT);
            break;

        case MODBUS_FC_WRITE_MULTIPLE_COILS:
            response_len = modbus_write_multiple_coils(request, request_len, response,
                                                       response_max, table->coils,
                                                       MODBUS_COILS_COUNT);
            break;

        case MODBUS_FC_WRITE_MULTIPLE_REGISTERS:
            response_len = modbus_write_multiple_registers(request, request_len, response,
                                                           response_max, table->holding_registers,
                                                           MODBUS_HOLDING_REGISTERS_COUNT);
            break;

        default:
            // Такой функции нет — отвечаем исключением 0x01
            response_len = modbus_exception(response, request[0],
                                            MODBUS_EX_ILLEGAL_FUNCTION);
            break;
    }

    if (response_len > 0) {
        table->total_requests++;

        // Старший бит кода функции означает, что это ответ-исключение
        if ((response[0] & 0x80) != 0) {
            table->exception_count++;
        }
    }

    ModbusTable_Unlock(table);
    return response_len;
}
