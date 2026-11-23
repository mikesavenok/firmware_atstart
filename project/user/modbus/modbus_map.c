/*
 * modbus_map.c
 *
 * Перенос данных между таблицей Modbus и переменными алгоритма PLS_PRG1.
 * Транспорта и протокола здесь нет: только копирование под мьютексом таблицы
 * (её же читают задачи RTU и TCP, поэтому общий доступ обязателен).
 *
 * Шина iobus в карту не входит — алгоритм сам решает, какие из его переменных
 * должны быть видны снаружи.
 */

#include "modbus/modbus_map.h"
#include <string.h> // Для memset

/* Тестовое число в регистре 8: по нему сразу видно, что связь с SCADA есть. */
#define MODBUS_MAP_TEST_VALUE 1234u

// =========================================================================
// Инициализация
// =========================================================================
void ModbusMap_Init(S_ModbusMap *map, S_ModbusSlaveTable *table)
{
    if (map == NULL || table == NULL)
    {
        return;
    }

    // Обнуляем всё состояние карты: указатели на сегменты привяжем заново
    memset(map, 0, sizeof(*map));

    // Привязываем union'ы к тем же массивам, с которыми работает протокол:
    // отдельной копии данных нет, меняются только «очки», через которые смотрим
    map->table = table;
    map->coils = (U_ModbusCoils *)table->coils;
    map->contacts = (U_ModbusInputContacts *)table->discrete_inputs;
    map->holding = (U_ModbusHoldingRegisters *)table->holding_registers;
    map->input = (U_ModbusInputRegisters *)table->input_registers;

    map->holding->p.u16_test_value = MODBUS_MAP_TEST_VALUE;
}

// =========================================================================
// SCADA -> алгоритм
// =========================================================================
void ModbusMap_Apply(S_ModbusMap *map)
{
    if (map == NULL || map->table == NULL)
    {
        return;
    }

    if (ModbusTable_Lock(map->table) == false)
    {
        return;
    }

    // Уставки и команды: SCADA пишет их в holding_registers с адреса 0
    map->in_setpoint = map->holding->p.r_setpoint;
    map->in_kp = map->holding->p.r_kp;
    map->in_ki = map->holding->p.r_ki;
    map->in_mode = map->holding->p.i_mode;
    map->in_command = map->holding->p.u16_command;

    // Битовые команды: coils с адреса 0. Уровни, а не импульсы: сбрасывает
    // их сама SCADA (или алгоритм — когда отработает команду)
    map->in_start_request = (map->coils->p.start != 0u);
    map->in_stop_request = (map->coils->p.stop != 0u);
    map->in_reset_request = (map->coils->p.reset != 0u);

    // Сброс счётчика циклов по команде от SCADA — так видно, что запись
    // действительно доходит (и что мьютекс не заперт)
    if (map->in_reset_request)
    {
        map->cycle_count = 0u;
    }

    map->apply_count++;

    ModbusTable_Unlock(map->table);
}

// =========================================================================
// Алгоритм -> SCADA
// =========================================================================
void ModbusMap_Publish(S_ModbusMap *map)
{
    if (map == NULL || map->table == NULL)
    {
        return;
    }

    if (ModbusTable_Lock(map->table) == false)
    {
        return;
    }

    // Результаты алгоритма: input_registers (FC04) с адреса 0
    map->input->p.r_actual = map->out_actual;
    map->input->p.r_output = map->out_output;
    map->input->p.i_status = map->out_status;
    map->input->p.u16_alarm = map->out_alarm;

    // Счётчик циклов растёт — по нему в SCADA видно, что ПЛК жив и
    // карта публикуется, даже пока алгоритм не написан
    map->cycle_count++;
    map->input->p.u16_cycle_count = (uint16_t)(map->cycle_count & 0xFFFFu);

    // Битовые статусы алгоритма: discrete_inputs (FC02) с адреса 0
    map->contacts->p.running = map->out_running ? 1u : 0u;
    map->contacts->p.fault = map->out_fault ? 1u : 0u;
    map->contacts->p.ready = map->out_ready ? 1u : 0u;

    ModbusTable_Unlock(map->table);
}
