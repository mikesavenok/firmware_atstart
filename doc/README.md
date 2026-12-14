# AT32F437ZMT7_WorkBench — заметки по проекту

ПЛК на AT-START-F437 (AT32F437ZMT7 + DM9162, RMII): 3× RS-485 (Modbus RTU),
6× ADC, DAC, 8 DO, 8 DI, Ethernet 100 Мбит + LwIP, FreeRTOS.

**Cline: начинай с раздела «Где остановились».**

## Где остановились (30.11.2026: прикладной слой Modbus слит в одну программу `PRG_ModbusTCP` — прослойка `modbus/modbus_map.*` убрана. X-списки `X(тип, имя_тега, переменная_алгоритма, описание)`, структуры сегментов и `_Static_assert` живут в `plc/program/prg_modbus.h`, логика обмена — в `prg_modbus.c` (`PrgModbus_Init`, `PrgModbus_WriteToTable`, цикл `PrgModbus`), дескрипторы — в `prg_modbus_desc.c`; в `project/user/modbus/` осталась только системная таблица `S_ModbusTable` (`modbus_table.h/.c`). `S_ModbusMap` и указатель `S_App *map` удалены: экземпляр один — `S_PrgModbus` (`table`, `prev_holding`, `prev_coils`, `step_count`, `apply_count`); `App_Init(&stApp, &stIoBus, &stModbusTable1)` привязывает таблицу, `main.c` публикует уставки вызовом `PrgModbus_WriteToTable(&stApp.modbus)`. Сами X-списки по-прежнему связывают сегменты сетевой таблицы напрямую с полями `stRetain`/`stApp` (дублей `fcNN_*` нет); единый слой уставок `S_Retain` (`retain.h/.c` — `stRetain`, `Retain_LoadDefaults()`), который публикуется в таблицу в `main.c` до старта задач; первый живой ФБ — `fb/damper` (`S_Damper` + `fbRs`/`fbTon`), подключён в `PrgVentilation` и проверен в Modbus Poll. Логика ФБ переносится из проверенного проекта CODESYS один в один, без «улучшений» — см. строку «Правило переноса ФБ» и раздел правил. Ранее 30.11.2026: приложение ПЛК разложено под CODESYS в `project/user/plc/` — `S_App` (`app.h/.c`) держит ссылки на шину и карту и три программы `PrgPlc` → `PrgVentilation` → `PrgModbus`, которые `App_Run` вызывает подряд; обмен с картой (`ModbusMap_ReadFromTable`/`WriteToTable`) перенесён внутрь `PrgModbus`; `codesys_task` (10 мс, приоритет 3) только крутит `App_Run`, iobus вынесен в отдельную задачу 5 мс (приоритет 1) под мьютексом `IoBus_Lock`, Modbus RTU/TCP — приоритет 2; карта регистров получила теневую копию `prev_holding`/`prev_coils`: `ReadFromTable` переносит в карту только то, что изменила сеть, `WriteToTable` при слиянии не затирает команды SCADA, пришедшие во время цикла. Ранее 28.11.2026: проект был разложен под CODESYS — `project/user/plc/` с `plc/` (GVL, структуры, программы) и `library/standard/` (библиотека МЭК), добавлены `gvl_retain` (заводские уставки в `const`) и `S_ParamDamper`; `doc/registers.csv` печатается без столбца «Переменная в программе» (5 столбцов). Этапы 24.11.2026 и ранее (карта на X-списках, тест-значение в регистре 511, образ процесса iobus `slot[0..15]`, карта SCADA из 4 буферов с адреса 0, Modbus TCP на три клиента, защита приёмника USART1, регенерация WorkBench от 18.11) — в `git log`.

| Что | Состояние |
|---|---|
| Сборка | OK, `build/Debug`, 0 ошибок, 0 предупреждений, FLASH 96096 B, RAM 124368 B (прошивка — см. `BUILD_FLASH.md`); `-Wunused-parameter` в сгенерированных `wk_emac.c`/`wk_lwip.c`/`ethernetif.c` были и раньше |
| Перегенерация WorkBench | Выполнена: ADC1 = 6 каналов, DI = PE7..PE14 (pull-down), DO = PD12 + PG2..PG8, LED = PD13..PD15, USART3 = PB10/PB11/PB14, FreeRTOS heap 64 КБ, `wk_clkout1_init()` |
| Ethernet (EMAC + LwIP + DM9162) | Проверено на железе: Up/100 Mbps, `ping 192.168.30.239` 4/4, порт 502 отвечает. Автовосстановление после обрыва кабеля: `eth_link_thread` (`wk_lwip.c`, 500 мс) → `ethernetif_update_config()` → `wk_eth_emac_restart()` (`ethernetif.c`, user-блок): `emac_stop()`, снятие `RBU/TBU/RPS/TPS/NIS/AIS`, переустановка адресов дескрипторов TX/RX, перевзвод RX-прерываний, `emac_start()`. `emac_dma_software_reset_set()` не использовать — он обнуляет `DMA_BMR` из `wk_emac_init()`. Счётчики: `wk_eth_link_up_count`, `wk_eth_link_down_count`, `wk_eth_emac_restarts`. Проверено с Modbus Poll (19.11.2026): после обрыва кабеля и после пропадания/возврата питания платы TCP-опрос возобновляется без перезагрузки и без ручного переподключения клиента |
| Modbus RTU (USART1, slave 1) | Слои переписаны (`port/com_port` → `modbus/modbus_rtu_slave` → `modbus/modbus_table`); раньше работало: `01 03 00 00 00 01 84 0A` → `01 03 02 04 D2 3A D9`. Приёмник USART1 защищён от залипания по флагам ошибок UART (см. «Что важно помнить»): Reset платы в середине посылки больше не убивает приём до следующей перезагрузки. Проверено на железе (19.11.2026, прошивка + чтение регистров через OpenOCD): `USART1_CTRL3 = 0x40C1` (`errien`/`dmaren`/`dmaten`/`rs485en` = 1), `USART1_CTRL1 = 0x201C` (`uen`/`ren`/`ten`/`idleien` = 1), `USART1_STS = 0x00C0` (только `tdc`/`tdbe`, флагов ошибок нет), `stComPort1.rx_errors = 0`, `rx_dropped = 0`; Modbus TCP регресс 60/60. Осталось проверить на стенде Reset платы во время опроса в Modbus Poll (115200 8N1, slave 1) — приём должен восстановиться сам, `rx_errors` растёт |
| USART2 / USART3 (RS-485) | Настроены, на железе не проверялись |
| Таблица Modbus | 4 сегмента: `coils` 0..1967, `discrete_inputs` 0..1999, `input_registers` 0..511, `holding_registers` 0..511; общая для RTU и TCP, мьютекс внутри. Регистровые сегменты больше одного пакета — SCADA читает блоками по 125 с адреса 0 |
| Карта регистров (прямая привязка) | `project/user/plc/program/prg_modbus.h` (программа `PRG_ModbusTCP`, как в CODESYS): по списку на сегмент и тип, строка — `X(тип, имя_тега, переменная_алгоритма, описание)`. Из одной строки компилятор строит поле структуры сегмента, обращение в `ReadFromTable`/`WriteToTable` и строку дескриптора (адрес через `offsetof`), поэтому сетевая таблица и переменная алгоритма физически не могут разойтись. Дублей `fcNN_*` нет: в списках стоят сами `stRetain.*` (уставки) и `stApp.*` (команды и статусы). Дескрипторы — `prg_modbus_desc.c` (`PrgModbus_GetFields`, вне цикла реального времени). Обмен с сегментами — `memcpy` под мьютексом (union'ов и `reserve[]` нет, за размером следит `_Static_assert`). `prg_modbus_read_from_table()` (static) — регистры SCADA → поля карты (переносится только то, что изменилось в таблице относительно теневой копии `prev_holding`/`prev_coils`), `PrgModbus_WriteToTable()` — поля карты → регистры: под мьютексом таблицы сегменты FC03/FC01 перечитываются, и поле, изменённое сетью за время цикла, забирается в карту, а не перезаписывается (команда панели не теряется). Состав (30.11.2026): FC01 — два бита настроек и две команды приточной заслонки, FC02 — `out_xStart` заслонки, `out_xAlarmOpen`, `out_xAlarmClose`, FC03 — `reserve_real` (выравнивание блока REAL) + время хода и задержка пуска заслонки, FC04 — `reserve_in_real` + `cycle_count`. Полная карта адресов — `doc/registers.csv` (UTF-8 с BOM, разделитель «;», открывается в Excel; 5 столбцов: функция, адрес, переменная в карте, тип, описание) — генерируется при сборке (`cmake/gen_registers.cmake`, чистый CMake, без Python). Новые X-строки — только в конец своего сегмента (иначе сдвигаются адреса SCADA); `;` в описании недопустим — сборка падает в `gen_registers.cmake` («разобрано N строк X(), а в файле M»), запятые и тире можно |
| Шина iobus и Modbus | Намеренно разделены: у iobus своя адресация (слот + тип канала + номер), в Modbus попадают только переменные алгоритма, поэтому замена/добавление модуля не сдвигает адреса для SCADA |
| Тест-значение | регистр хранения 511 = 1234, пишет `PrgModbus_Init()` (`MODBUS_MAP_TEST_VALUE`/`MODBUS_MAP_TEST_ADDR` в `prg_modbus.c`, адрес = последний регистр сегмента; Modbus Poll: 03, адрес 511, quantity 1) |
| Образ процесса iobus | `project/user/iobus/io_bus.h/.c`: `S_IoBus` = `slots[0..15]` (`KIOS_SLOTS_MAX` 16). `slot[0]` — бортовые каналы платы (`IoBus_ConfigureBase`; исполнение платы без бортовых IO — четыре нуля, код тот же), `slot[1..15]` — модули RS-485 (номер слота = адрес на шине, адрес 0 на линии не используется). Направления названы глазами программы: `in_di/in_ai` — прочитано с железа, `out_do/out_ao` — выдано в железо. Цикл: `IoBus_UpdateInputs` → `IoBus_WriteOutputs` (обмен слотами 1..15 — заготовка `IoBus_Poll`, `stIoBus.port == NULL`). Мьютекс `bus->mutex` создаётся в `IoBus_Init`, работа со слотом 0 идёт под `IoBus_Lock`/`IoBus_Unlock`, опрос RS-485 — вне мьютекса, чтобы ожидание ответа не тормозило цикл ПЛК |
| Бортовые каналы = `slot[0]` | `project/user/iobus/io_board.h/.c`: пины платы ↔ каналы слота. DI1..DI8 (PE7..PE14) → `in_di[0..7]`, ADC1 (6 каналов) → `in_ai[0..5]` (код 0..4095), `out_do[0..7]` → DO1..DO8 (PD12, PG2..PG8), `out_ao[0]` → ЦАП PA4. Драйверы ножек прежние: `Discrete_Control_Process()`/`Analog_Control_Process()` вызываются отсюда, а не из задачи напрямую |
| Modbus TCP Server (порт 502) | `project/user/modbus/modbus_tcp_slave.c`, пул из трёх задач `modbus_tcp0..2` (512 слов, приоритет 2, константа `MODBUS_TCP_MAX_CLIENTS`): один listen-сокет, каждая задача спит в `netconn_accept()` и обслуживает своего клиента; разбор потока MBAP и ответ на той же `stModbusTable1`; проверено на железе (`00 01 00 00 00 06 01 03 00 00 00 0A` → 20 байт данных). Idle-таймаут клиента 10 с (`MODBUS_TCP_IDLE_TIMEOUT_MS`), при `ERR_TIMEOUT` и упавшем линке сокет освобождается сразу, чтобы SCADA переподключилась после возврата кабеля без ожидания таймаута. Проверено с Modbus Poll: при обрыве кабеля цикл опроса продолжается после восстановления линка, при пропадании питания платы клиент переподключается сам (TCP-сессия рвётся, `netconn_accept` принимает новую). Многоклиентность проверена на железе (PowerShell-тест, три `TcpClient`): 60 из 60 запросов FC03 при трёх одновременных подключениях, 4-й клиент ждёт в accept-очереди (backlog = `MODBUS_TCP_MAX_CLIENTS`) и получает ответ, как только освобождается слот. Диагностика в Live Watch: `accept_count` (растёт — accept работает), `accepted_errors` + `last_accept_err` (ERR_MEM = кончились пулы), `clients[n].total_requests` (растёт — кадры разбираются в слоте n), `client_close_count` + `clients[n].last_recv_err`/`last_write_err` (почему закрыт клиент) |
| Приложение `S_App` (PRG_Main) | `project/user/plc/app.h/.c`: VAR — `S_IoBus *io` (VAR_IN_OUT), глобальные флаги (задел GVL: `xRemoteStartDamperSupply`, `xRemoteStartDamperExhaust`, `xResetAlarmHmiSupply`) и экземпляры трёх программ (`plc`, `ventilation`, `modbus`). `App_Init(app, io, table)` привязывает шину и таблицу Modbus (таблица живёт в `app->modbus.table`), `App_Run` вызывает `PrgPlc` → `PrgVentilation` → `PrgModbus` (порядок как список PRG в конфигурации задачи CODESYS). Экземпляр — `stApp` в `main.c`. `cycle_count` и `cycle_count_u16` считаются в конце `App_Run` (в FC04 публикуется `cycle_count_u16`), отдельного счётчика в `S_PrgModbus` нет (`step_count` — циклы программы обмена, `apply_count` — переносы изменений из таблицы) |
| Программы цикла | `plc/program/`: `prg_plc` (`xStart`, `step_count` — задел), `prg_ventilation` (экземпляр `stDamperSupply`: `in_xRemoteStart`/`in_xResetAlarm` пробрасываются из `S_App`, затем `fbDamper`), `prg_modbus` (программа `PRG_ModbusTCP`: X-списки карты, структуры сегментов, `S_PrgModbus`; цикл `PrgModbus` — чтение изменённого из таблицы → публикация FC01..FC04, `step_count`/`apply_count`). Каждая — `S_<Имя>` + `<Имя>_Init`/`<Имя>`, первый аргумент `S_App *` |
| Структура PLC (стиль CODESYS) | `project/user/plc/`: `app.h/.c`, `struct.h`, `retain.h/.c`, `fb/damper.*`, `library/standard/timer.*` и `trigger.*`, `program/` (три `prg_*` и `prg_modbus_desc.c`). Соответствие проекту CODESYS — раздел «Целевая структура (как в CODESYS)». Include — от `project/user`: `#include "plc/program/prg_plc.h"` |
| Библиотека таймеров | `plc/library/standard/timer.h/.c`: `S_Ton`/`S_Tof`/`S_Tp` + `fbTon`/`fbTof`/`fbTp`; вызываются из ФБ (`fbDamper` — три `fbTon`), своего цикла не имеют — шаг раз в цикл задачи; время — `xTaskGetTickCount()` × `portTICK_PERIOD_MS`, точность равна периоду вызывающей задачи, поэтому у TON/TOF/TP (и у всех ФБ) должен быть один и тот же цикл |
| Единый слой уставок (GVL_Retain) | `plc/retain.h/.c`: `S_Retain` (`version`, `crc`, `S_ParamDamper` приточной и вытяжной заслонки), рабочая структура `stRetain` — единственный достоверный источник уставок: на неё смотрят и карта Modbus (X-списки), и ФБ (`fbDamper_Init(..., &stRetain.stDamperSupply)`). Заводские значения — `static const stRetainDefaults` (FLASH, ОЗУ не занимает), `Retain_LoadDefaults()` копирует образ в ОЗУ и вызывается в `main.c` до `App_Init` и до `PrgModbus_WriteToTable(&stApp.modbus)` — таблица и теневая копия стартуют с заводскими значениями. Сохранение во FLASH — следующий этап |
| Правило переноса ФБ | Логика ФБ в `plc/fb/` — дубликат проверенного проекта CODESYS один в один, без «улучшений» и переделок поведения (пример: в `fbDamper` авария «не открыта» фиксируется `fbRs`, а «не закрыта» — только `fbTon`, как в оригинальном FBD; менять нельзя). Портируется структура цепей, таймеры, триггеры и уставки; допускается только механическая замена конструкций МЭК на наши `S_*`/`fb*` |
| Задачи FreeRTOS | `codesys_task` — 10 мс (`vTaskDelayUntil`), приоритет 3: `App_Run(&stApp)`. `iobus_task` — 5 мс, приоритет 1: `IoBus_UpdateInputs` → `IoBus_WriteOutputs` (борт под `IoBus_Lock`, RS-485 вне мьютекса). `modbus_task` (RTU) — приоритет 2: семафор приёма, по таймауту `APP_MODBUS_RTU_WAIT_MS` — сторож `ComPort_ReArm`. `modbus_tcp0..2` — приоритет 2: по клиенту на слот. Мьютексы не вложены: `IoBus_Lock` и `ModbusTable_Lock` берутся каждый в своём слое |
| Каркасы Modbus RTU Master, шина расширения | Заготовки без экземпляров (код вырезается `--gc-sections`): `modbus_rtu_master`, `IoBus_Scan`/`IoBus_Poll`. Выходы модулей расширения уходят в шину кадром «выходы + входы» в начале следующего цикла (RS-485 полудуплексная): задержка один цикл |
| Защита стека задач | `configCHECK_FOR_STACK_OVERFLOW = 2` + `vApplicationStackOverflowHook()`; виновная задача — в `xStackOverflowTask` |

Следующий этап:
1. `plc/fb/` — остальные ФБ строго по оригиналу CODESYS (DailyTimer, ExhaustUnit,
   Fan, Fan_origin, Heater, Pump, Pump_origin, SafetyManager, Season, StandbyManager,
   SupplyUnit, WeeklyTimer): `S_<Имя>` + `fb<Имя>_Init`/`fb<Имя>`, входы `in_*`,
   выходы `out_*`, внутренние функции — `static` в `snake_case`.
2. Проводка заслонки: `in_xLsOpen`/`in_xLsClose` из `slot[0]`, `in_xStandbyGeneral` из
   StandbyManager, `in_xPreheat` из Heater, `out_xStart` → DO слота 0. Пока концевики и
   режимы не привязаны, их можно имитировать только в Live Watch.
3. `struct.h`/`retain.c` — остальные `S_Param*` (Fan, Heater, Pid, Pump, Season, Standby)
   и структуры регистров `S_HoldingReg`, `S_HoldingRegisters`, `S_InputRegisters`.
4. Сохранение `stRetain` во FLASH: запись по явной команде SCADA с `crc`/`version`,
   загрузка при старте, `Retain_LoadDefaults()` — только для пустой/битой области.
5. Проверка заслонки на железе (Modbus Poll, TCP 192.168.30.239:502 или RTU 115200 8N1
   slave 1): `FC05` адрес 2 (дист. пуск) → `FC02` адрес 0 = 1 через `FC03` адрес 3
   (задержка пуска) секунд; при `FC01` адрес 0 = 1 и `FC03` адрес 2 = 5 без концевика
   `FC02` адрес 1 = 1 через 5 с (авария фиксируется), снятие `FC01` адрес 3 (сброс) её
   гасит; `FC02` адрес 2 (не закрыта) не фиксируется — как в оригинальном FBD;
   `FC04` адрес 2 (`cycle_count`) считает циклы 10 мс.
6. `gvl.h/.c` — экземпляры ФБ и рабочие переменные, если начнут расти вне `S_App`.
7. Шина модулей расширения: порт USART2 (`S_ComPort`) в `IoBus_Init`, затем
   `IoBus_Scan` (паспорта модулей → `slot[1..15]`) и `IoBus_Poll` (кадр «выходы +
   входы»). После — ПИ-регулятор в `prg_ventilation`, RTU Master, KBus.

Modbus TCP с тремя одновременными клиентами готов и проверен (19.11.2026): при
регенерации `lwipopts.h` заново выставить `MEM_SIZE` 12288 и пулы
`MEMP_NUM_TCP_PCB` 16 / `MEMP_NUM_NETCONN` 10 / `MEMP_NUM_NETBUF` 12.

## Целевая структура (как в CODESYS)

Дерево Application повторяем один к одному. Фактическое состояние (30.11.2026):

```
project/user/plc/
    app.h/.c                PRG_Main: S_App (VAR_IN_OUT шины, GVL-флаги, три PRG)
    struct.h                Struct: S_ParamDamper
    retain.h/.c             GVL_Retain: stRetain + образец stRetainDefaults (FLASH)
    fb/
        damper.h/.c         fbDamper: S_Damper (3× fbTon + fbRs, уставки S_ParamDamper)
    library/standard/
        timer.h/.c          библиотека МЭК: S_Ton/S_Tof/S_Tp + fbTon/fbTof/fbTp
        trigger.h/.c        S_Rs + fbRs (RS с приоритетом сброса)
    program/
        prg_plc.h/.c        PRG_PLC (задел: xStart, step_count)
        prg_ventilation.h/.c PRG_Ventilation (экземпляр stDamperSupply)
        prg_modbus.h/.c     PRG_ModbusTCP: X-списки карты, сегменты, S_PrgModbus, обмен
        prg_modbus_desc.c   дескрипторы карты (адреса/описания для registers.csv)
```

| CODESYS | У нас |
|---|---|
| FunctionalBlocks: DailyTimer, Damper, ExhaustUnit, Fan, Fan_origin, Heater, Pump, Pump_origin, SafetyManager, Season, StandbyManager, SupplyUnit, WeeklyTimer | `plc/fb/<имя>.h/.c` — `S_<Имя>` + `fb<Имя>_Init`/`fb<Имя>`; готов `Damper` (`fb/damper.*`), остальные — следующий этап. Логика — точный дубликат CODESYS |
| Programs: PRG_Main, PRG_ModbusTCP, PRG_Ventilation | `plc/app.*` (PRG_Main), `plc/program/prg_modbus.*` (X-списки карты, сегменты, обмен), `plc/program/prg_ventilation.*`, `plc/program/prg_plc.*`; дескрипторы карты — `plc/program/prg_modbus_desc.c` |
| Struct: S_HoldingReg, S_HoldingRegisters, S_InputRegisters, S_ParamDamper, S_ParamFan, S_ParamHeater, S_ParamPid, S_ParamPump, S_ParamSeason, S_ParamStandby | `plc/struct.h` (сейчас только `S_ParamDamper`) |
| GVL, GVL_Constant, GVL_Retain | `S_App` в `plc/app.h` (GVL-флаги и `cycle_count`), `plc/retain.h/.c` (`S_Retain`, `stRetain`); отдельного файла констант нет — константы добавлять по мере появления |
| Task configuration | задачи в `project/src/freertos_app.c`: `codesys_task` (10 мс → `App_Run`), `iobus_task` (5 мс), `modbus_task`/`modbus_tcp0..2`; отдельного `task_10ms.h/.c` нет |

Текущий срез (30.11.2026): `App_Run` = `PrgPlc` → `PrgVentilation` → `PrgModbus`, в конце
считаются `cycle_count`/`cycle_count_u16`. `PrgPlc` пока только считает `step_count`,
`PrgVentilation` крутит `stDamperSupply`, `PrgModbus` — единственное место обмена с таблицей
Modbus (`prg_modbus_read_from_table` переносит изменённое сетью, `PrgModbus_WriteToTable`
публикует FC01..FC04 и обновляет теневую копию). Обмен стоит в конце цикла — команда
панели, принятая в текущем цикле, видна алгоритму на следующем (как PRG_ModbusTCP
последней в списке).

Правила, чтобы новый код не пришлось переделывать:
* FB = `S_<Имя>` + `fb<Имя>_Init`/`fb<Имя>` (вызов как в CODESYS —
  `fbDamper(&app->ventilation.stDamperSupply);`), PRG = `S_<Имя>` + `<Имя>_Init`/`<Имя>`;
  первый аргумент — указатель на свою структуру (VAR_IN_OUT), внутренние функции —
  `static` в `snake_case`;
* **логика ФБ — точный дубликат проверенного проекта CODESYS**: цепи, таймеры, фиксация
  аварий и уставки не меняются и не «улучшаются»; допустима только механическая замена
  конструкций МЭК на наши `S_*`/`fb*`, расхождение сначала правится в CODESYS;
* поля структур: `in_*` — VAR_INPUT, `out_*` — VAR_OUTPUT; переменные карты объявляются
  только в X-списках `plc/program/prg_modbus.h`
  (`X(тип, имя_тега, переменная_алгоритма, описание)`) и указывают прямо на
  `stRetain.*`/`stApp.*`;
* к таблице Modbus обращается только `PrgModbus`: чтение изменённого —
  `prg_modbus_read_from_table` (static), публикация — `PrgModbus_WriteToTable`, обе под
  мьютексом таблицы (`ModbusTable_Lock`);
* include — от `project/user`: `#include "plc/fb/damper.h"`;
* задача и программы не делят данные напрямую: `IoBus` — под `IoBus_Lock`,
  карта — под `ModbusTable_Lock` (вложенных захватов нет);
* новый `.c` — в `CMakeLists.txt` (`target_sources`).

`doc/plc_structure.png` — устаревший эскиз дерева (путь `project/user/plc/`,
`pls_prg`); актуален список выше.

## Modbus TCP — кратко

`modbus_tcp_slave.c`: пул из `MODBUS_TCP_MAX_CLIENTS` (3) задач-слотов на одном
listen-сокете 502 (backlog = число слотов). Слот 0 создаёт сокет в своей задаче
(`modbus_tcp_start_listener`; до старта планировщика `netconn_new()` нельзя), все
задачи спят в `netconn_accept()` — LwIP будит ровно одну на подключение. Клиента
обслуживает `modbus_tcp_serve_client()`: склейка потока в `rx_buf` слота по
`length` из MBAP (фрагментация + pipelining), unit id свой/`0x00`/`0xFF`, ответ
через `modbus_tcp_send_all()` — только `netconn_write_partly()`: с заданным
send_timeout макрос `netconn_write()` возвращает `ERR_VAL` и не отправляет ничего
(`api_lib.c`). Разбор кадра вынесен в `modbus_tcp_process_frame()` и
`modbus_tcp_process_rx_buffer()`. Таймауты recv/send 5 с, закрытие после 10 с
тишины (`MODBUS_TCP_IDLE_TIMEOUT_MS`) и сразу при потере линка — полуоткрытый
сокет (кабель выдернули, FIN/RST нет) не вешает задачу. В `lwipopts.h`
(user-блок 1): `LWIP_SO_RCVTIMEO`/`LWIP_SO_SNDTIMEO` = 1, `MEM_SIZE` 12288, пулы
`MEMP_NUM_TCP_PCB` 16 / `MEMP_NUM_NETCONN` 10 (TIME_WAIT тоже ест `tcp_pcb`).

Почтовые ящики и пулы LwIP (user-блок 1, дублируются через `#undef` — WorkBench
генерирует свои значения выше): `TCPIP_MBOX_SIZE` 16, `DEFAULT_ACCEPTMBOX_SIZE` 8,
`DEFAULT_TCP_RECVMBOX_SIZE` 8, `MEMP_NUM_NETBUF` 12 (по умолчанию 2!),
`MEMP_NUM_TCPIP_MSG_INPKT` 16. `TCPIP_THREAD_PRIO` = 4 — выше прикладных задач (3),
но ниже приёма Ethernet `eth_rxpkt` (5). Если `lwipopts.h` перегенерируют, те же
значения нужно выставить в GUI WorkBench (LwIP → Options), иначе конфиг разойдётся.
`TCPIP_THREAD_STACKSIZE` = 1024 — это глубина стека в словах (4 КБ): порт
`sys_thread_new()` передаёт значение прямо в `xTaskCreate()`.

## Быстрые команды

```powershell
cmake --preset Debug
cmake --build build/Debug

# прошивка через AT-Link
& C:\AT32IDE\OpenOCD\bin\openocd.exe -s C:\AT32IDE\OpenOCD\share\openocd\scripts `
  -f interface/atlink.cfg -f target/at32f437xM.cfg `
  -c "program {build/Debug/AT32F437ZMT7_WorkBench.elf} verify reset exit"

# проверка сети (Wi-Fi ПК в той же подсети -> привязываем источник)
ping -S 192.168.30.244 192.168.30.239
```

## Что важно помнить

* Ручных правок после регенерации WorkBench нет: источник PLL — это `pllrcs`
  в `.ATWP` (0 = HEXT, в GUI Clock — точка на `hext`), остальное (адрес PHY,
  таймаут сброса EMAC DMA, автосогласование, пины RMII/USART3) живёт в user-блоках
  и в `.ATWP`. Подробности — §3.1 в `../BOARD_ETH_NOTES.md`.
* `com_port` держит два приёмных буфера: `dma_rx_buf` (туда пишет DMA) и `rx_buf`
  (копия готового кадра для задачи). Задача обязана вызвать `ComPort_ReleaseFrame()`
  после разбора кадра, иначе следующие кадры отбрасываются — счётчик
  `stComPort1.rx_dropped`. Буфер кадра один: если Master пришлёт второй запрос,
  не дождавшись ответа, он будет отброшен (для RTU Slave это норма).
* Ошибки приёмника UART (PERR/FERR/NERR) сами не снимаются: в DMA-режиме UART с
  залипшим флагом ошибки перестаёт запрашивать приём, и RTU «умирает» до
  перезагрузки (ловилось при Reset платы / обрыве кабеля посреди посылки).
  Лечение в `com_port.c`: `com_port_clear_errors()` — одна последовательность
  «чтение sts + чтение dt» — вызывается в `ComPort_Init()` до включения DMA и в
  `ComPort_IRQHandler()` по каждому IDLE. Прерывание `USART_ERR_INT`
  (`ctrl3.errien`) намеренно выключено: в DMA-режиме оно даёт шторм прерываний, а
  целостность кадра проверяется выше по CRC16 (`modbus_rtu_slave.c`).
* **ROERR — не ошибка линии.** При схеме «DMA + прерывание IDLE» на AT32
  переполнение приёмника взводится штатно один раз на кадр — на границе
  «последний байт + пауза в линии» (`last_rx_sts = 0xD8`), хотя кадр приходит
  целиком (`rx_len` верный, CRC сходится). Поэтому `ROERR` не входит в счётчики
  `rx_errors` / `rx_perr` / `rx_ferr` / `rx_nerr` — в норме они стоят в 0. Как
  признак залипания он остался в `com_port_rx_error_pending()`: по нему сторож
  `ComPort_ReArm()` перевооружает приём.
* Что смотреть по линии в Live Watch: `stComPort1.idle_count` (растёт — кадры
  доходят до UART), `crc_errors` в модуле RTU (реально битые кадры), `rx_rearms`
  (сработал сторож приёма), `tx_timeouts` (ответ не уложился в
  `COM_PORT_TX_TIMEOUT_MS`), `rx_dropped` (кадр пришёл, пока не разобран
  предыдущий). Если `idle_count` стоит, а Master опрашивает — байты до UART не
  доходят: искать линию/передатчик, а не прошивку (на стенде так было, когда при
  обесточивании платы USB-порт на ПК перечислился и Modbus Poll потерял
  COM-порт: «Write error: I/O error»).
* DE/RE держит железо: у USART1..3 в `wk_usart.c` включён RS-485 режим
  (`usart_rs485_mode_enable`, DE = PA12 / PD4 / PB14, задержки 0/0), поэтому
  `ComPort_Send()` ждёт только завершения DMA — направление снимается аппаратно
  после последнего стоп-бита. Если DE станет обычным GPIO, перед снятием пина
  нужно дождаться `USART_TDC_FLAG`.
* `modbus_table` разделяет две разные ошибки: количество больше лимита протокола
  (`MODBUS_MAX_READ_BITS` 2000, `MODBUS_MAX_READ_REGISTERS` 125,
  `MODBUS_MAX_WRITE_BITS` 1968, `MODBUS_MAX_WRITE_REGISTERS` 123) -> 0x03 Illegal
  Data Value; выход за границу сегмента -> 0x02 Illegal Data Address. Эти лимиты
  намеренно не связаны с размерами массивов `MODBUS_*_COUNT`. Длина PDU тоже
  проверяется строго: `!= 5` для 0x01..0x06 и `!= 6 + byte_count` для 0x0F/0x10,
  то есть кадр с лишним «хвостом» отвергается, а не выполняется.
* MAC и PHY автосогласуются (`auto_nego = ON`), скорость/дуплекс MAC выставляются
  в link-up колбэке LwIP через `wk_emac_speed_config()`.
* Wi-Fi адаптер ПК находится в 192.168.30.0/24, поэтому `ping` — только с `-S`,
  либо отключить Wi-Fi.
* Стиль кода в `project/user/**`: глубина вложенности `if`/`for`/`while`/
  `do-while` в одной функции — не более 2 уровней; вместо «лестниц» — ранние
  выходы (`return`/`continue`/`break`) и небольшие `static`-функции в
  `snake_case` (публичный API модуля остаётся в `CamelCase`, например
  `ModbusTcpSlave_Task`). Правило продублировано в `.clinerules`.
* Пользовательский код живёт в блоках `/* add user code begin ... */` и в
  `project/user/**`, чтобы пережить регенерацию WorkBench.

## Файлы

| файл | о чём |
|---|---|
| `PINMAP.md` | карта пинов: Ethernet/RMII, RS-485, ADC/DAC, DI/DO |
| `registers.csv` | карта регистров Modbus (5 столбцов: функция, адрес, переменная в карте, тип, описание): генерируется при сборке, UTF-8 с BOM — открывается в Excel двойным щелчком |
| `plc_structure.png` | устаревший эскиз дерева (путь `project/user/plc/`, `pls_prg`); актуально — раздел «Целевая структура (как в CODESYS)» |
| `BUILD_FLASH.md` | сборка, прошивка, отладка, чтение диагностики EMAC |
| `../BOARD_ETH_NOTES.md` | подробно про Ethernet: причины отказа, настройки `.ATWP`, диагностика |
