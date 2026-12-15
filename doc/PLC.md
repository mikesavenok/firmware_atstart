# Структура прикладной программы ПЛК

Прикладной уровень — `project/user/plc/` (аналог Application в CODESYS). Модули
и программы оформлены как FB/PRG: структура `S_<Имя>` — память экземпляра (VAR),
функции `<Имя>_Init`/`<Имя>` с первым аргументом указателем на неё — методы.

## Экземпляры (стиль GVL)

| где объявлен | что |
|---|---|
| `retain.c` | `stRetain` — уставки (`S_ParamDamper`, `S_ParamFan`, ...), заводские значения `stRetainDefaults` во FLASH |
| `main.c` | `stIoBus` (образ процесса iobus), `stModbusTable1` (общая таблица RTU/TCP), `stComPort1`, `stModbusRtuSlave1`, `stModbusTcpSlave1`, `stPrgPlc`, `stPrgVentilation`, `stPrgModbus` |

Агрегатора `S_App` нет: программы — самостоятельные глобалы, в `freertos_app.c`
и `prg_modbus.c` объявлены через `extern` в user-блоках (то же для `stIoBus`).
Доступ к экземпляру — только через публичные функции модуля (первый аргумент —
`&stPrgPlc` и т. п.).

## Инициализация (`main.c`, user-блок 2)

1. Железо и связь: `ComPort_Init(&stComPort1, ...)` → `ModbusTable_Init(&stModbusTable1)`
   → `ModbusTcpSlave_Init(&stModbusTcpSlave1, &stModbusTable1, 1)` →
   `ModbusRtuSlave_Init(&stModbusRtuSlave1, &stComPort1, &stModbusTable1, 1)`.
2. Шина: `IoBus_Init(&stIoBus, NULL)` → `IoBus_ConfigureBase(&stIoBus, ...)`.
3. Алгоритм: `Retain_LoadDefaults()` → `PrgPlc_Init(&stPrgPlc, &stIoBus)` →
   `PrgVentilation_Init(&stPrgVentilation, &stPrgPlc)` →
   `PrgModbus_Init(&stPrgModbus, &stModbusTable1)`.
4. `PrgModbus_WriteToTable(&stPrgModbus)` — публикация заводских уставок в таблицу
   и теневую копию до старта задач → `wk_freertos_init()`.

## Задачи (`freertos_app.c`)

| задача | период | приор. | содержимое |
|---|---|---|---|
| `codesys_task` | 10 мс | 3 | `PrgPlc(&stPrgPlc)` → `PrgVentilation(&stPrgVentilation)` → `PrgModbus(&stPrgModbus)` |
| `modbus_task` | кадр / 1 с | 2 | `ModbusRtuSlave_ProcessRequest` + `ComPort_ReleaseFrame` |
| `modbus_tcp0..2` | событие | 2 | `ModbusTcpSlave_Task`, по слоту на клиента |
| `iobus_task` | 5 мс | 1 | `IoBus_UpdateInputs` → `IoBus_WriteOutputs` |

Мьютексы не вложены: `IoBus_Lock` и `ModbusTable_Lock` берутся каждый в своей
задаче. Других писателей в переменные алгоритма, кроме `codesys_task`, нет.

## Роли программ

| программа | поля экземпляра | к чему обращается |
|---|---|---|
| `PrgPlc` (`prg_plc.*`) | `S_IoBus *`, общие флаги (`xRemoteStartDamperSupply`, `xResetAlarmHmiSupply`, ...), тестовые TON/TOF/TP/RS, `reserve_real`, `step_count` | `stIoBus` — единственный владелец входов/выходов железа |
| `PrgVentilation` (`prg_ventilation.*`) | `const S_PrgPlc *in_stPrgPlc`, `stDamperSupply`, `stFanSupply`, `step_count` | `stRetain` (уставка, указатель из `fbDamper_Init`), `PrgPlc` (сигналы, только чтение) |
| `PrgModbus` (`prg_modbus.*`) | `S_ModbusTable *`, теневая копия `prev_holding`/`prev_coils`, счётчики `step_count`/`apply_count` | только `stModbusTable1`; читает и пишет `stRetain`, `stPrgPlc`, `stPrgVentilation` |

## Поток данных

- Железо → `iobus_task` → `stIoBus` → `PrgPlc` (готовые значения датчиков и флаги)
  → `PrgVentilation` (алгоритм, уставки из `stRetain`) → `PrgModbus` → `stModbusTable1`
  → RTU/TCP → SCADA/панель.
- SCADA → таблица → `PrgModbus` (`prg_modbus_read_from_table`, только изменившееся)
  → переменные алгоритма → тот же цикл → `stIoBus` → `iobus_task` → выходы.
- Обмен — последним в цикле, поэтому команда панели видна алгоритму на следующем
  цикле (10 мс). Запись SCADA, пришедшую во время цикла, `PrgModbus_WriteToTable`
  не затирает (слияние по `prev_holding`/`prev_coils`).

## Карта Modbus

X-списки в `prg_modbus.h` (`FC01_COIL_LIST`, `FC02_CONTACT_LIST`,
`FC03_HOLDING_*_LIST`, `FC04_INPUT_*_LIST`) — единственный источник раскладки:
из них строятся структуры сегментов, обращения в обмене и дескрипторы
(`prg_modbus_desc.c`, адрес через `offsetof`). Пути короткие: `stRetain.*`,
`stPrgPlc.*`, `stPrgVentilation.*`. Подробности и правила добавления — `README.md`.

## Что ещё не замкнуто

- `PrgPlc` пока не читает DI/пишет DO в `stIoBus` — проводка заслонки
  (`in_xLsOpen`/`in_xLsClose` из `slot[0]`, `out_xStart` → DO слота 0) впереди.
  `S_IoBus` остаётся только у `PrgPlc`, вентиляция получает готовые сигналы через
  `const S_PrgPlc *`.
- `stFanSupply` в цикл `PrgVentilation` не включён (`fbFan` в разработке).
- `stRetain` живёт только в ОЗУ (`Retain_LoadDefaults`), сохранение во FLASH — этап 4
  в `README.md`.
