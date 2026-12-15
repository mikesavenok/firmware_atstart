# AT32F437ZMT7_WorkBench — заметки по проекту

ПЛК на AT-START-F437 (AT32F437ZMT7 + DM9162, RMII): 3× RS-485 (Modbus RTU), 6× ADC, DAC, 8 DO, 8 DI, Ethernet 100 Мбит + LwIP, FreeRTOS.

**Cline: начинай с раздела «Где остановились».**

## Где остановились (15.12.2026)

Дерево алгоритма — `project/user/plc/` (как Application в CODESYS): `struct.h`,
`retain.h/.c` (`stRetain`, `Retain_LoadDefaults()`), `fb/damper.*`, `fb/fan.*`
(в разработке, в цикл не включён), `library/standard/timer.*` и `trigger.*`,
`library/ocl/math.*` (заготовка), `program/prg_plc.*`, `prg_ventilation.*`,
`prg_modbus.*` (+ `prg_modbus_desc.c`).

Экземпляры программ — глобалы в `main.c` (стиль GVL): `stPrgPlc`,
`stPrgVentilation`, `stPrgModbus`; агрегатора `S_App` нет, инициализация и вызов
напрямую. Цикл `codesys_task` (10 мс): `PrgPlc` → `PrgVentilation` → `PrgModbus`;
к таблице Modbus обращается только `PrgModbus`: `prg_modbus_read_from_table()`
(static) переносит изменённое сетью, `PrgModbus_WriteToTable()` публикует
FC01..FC04 и не затирает команду SCADA, пришедшую во время цикла; `main.c`
вызывает `PrgModbus_WriteToTable(&stPrgModbus)` до старта задач, чтобы таблица
стартовала с заводских уставок. Сборка `build/Debug`: 0 ошибок, 0 предупреждений,
FLASH 102232 B, RAM 124760 B. Структура ПЛК — `PLC.md`.

Следующий этап:
1. `plc/fb/` — остальные ФБ строго по оригиналу CODESYS (DailyTimer, ExhaustUnit,
   Fan, Fan_origin, Heater, Pump, Pump_origin, SafetyManager, Season, StandbyManager,
   SupplyUnit, WeeklyTimer); `fbFan` дописать и включить в `PrgVentilation`.
2. Проводка заслонки: `in_xLsOpen`/`in_xLsClose` из `slot[0]`, `in_xStandbyGeneral`
   из StandbyManager, `in_xPreheat` из Heater, `out_xStart` → DO слота 0.
3. `struct.h`/`retain.c` — остальные `S_Param*` (Fan, Heater, Pid, Pump, Season,
   Standby) и структуры регистров.
4. Сохранение `stRetain` во FLASH (`crc`/`version`, загрузка при старте).
5. Шина модулей расширения: USART2 (`S_ComPort`) в `IoBus_Init`, затем `IoBus_Scan`
   и `IoBus_Poll`; после — ПИ-регулятор, RTU Master.

## Карта Modbus и PRG_ModbusTCP

X-списки в `plc/program/prg_modbus.h`: по списку на сегмент и тип, строка —
`X(тип, имя_тега, переменная_алгоритма, описание)`. Из неё компилятор строит поле
структуры сегмента, обращение в обмене и строку дескриптора (`prg_modbus_desc.c`,
адрес через `offsetof`) — таблица и переменные алгоритма разойтись не могут;
дублей `fcNN_*` нет, пути в списках короткие: `stRetain.*`, `stPrgPlc.*`,
`stPrgVentilation.*`. Новые переменные — только в конец своего сегмента (иначе
сдвигаются адреса SCADA); `;` в описании недопустим (сборка падает в
`gen_registers.cmake`).

`doc/registers.csv` (5 столбцов, UTF-8 с BOM, разделитель «;», открывается в Excel)
генерируется при сборке и **в git не хранится** (`.gitignore`). Обмен с сегментами —
`memcpy` под мьютексом таблицы, размер контролирует `_Static_assert`. Тестовое число
1234 — регистр хранения 511 (`PrgModbus_Init`, `MODBUS_MAP_TEST_VALUE`/`_ADDR`).

## Состояние

| Что | Коротко |
|---|---|
| Железо | ADC1 6 каналов, DI PE7..PE14 (pull-down), DO PD12 + PG2..PG8, LED PD13..PD15, USART3 PB10/PB11/PB14, FreeRTOS heap 64 КБ; пины — `PINMAP.md` |
| Ethernet | EMAC + LwIP + DM9162, 192.168.30.239/24, DHCP выкл, MAC 00:00:44:45:56:01; после обрыва линка `eth_link_thread` (500 мс) → `wk_eth_emac_restart()` (`ethernetif.c`) поднимает EMAC без перезагрузки; `emac_dma_software_reset_set()` не использовать (обнуляет `DMA_BMR`); диагностика: `wk_emac_diag_status` (0/1 норма, −4 нет 50 МГц REF_CLK), `wk_emac_diag_pll_hext` (1), `wk_emac_diag_phy_mask` (0x08) |
| Modbus TCP | Порт 502, пул из 3 задач-слотов (`MODBUS_TCP_MAX_CLIENTS`) на одном listen-сокете, backlog = число слотов; ответ только `netconn_write_partly()`; idle-таймаут 10 с, при потере линка сокет освобождается сразу; проверено 60/60 на трёх клиентах |
| Modbus RTU | USART1 slave 1 (115200 8N1); слои `com_port` → `modbus_rtu_slave` → `modbus_table`; таблица общая для RTU и TCP: coils 0..1967, discrete 0..1999, input 0..511, holding 0..511, мьютекс внутри; USART2/3 настроены, на железе не проверялись |
| Шина iobus | `S_IoBus` = `slots[0..15]`: `slot[0]` — бортовые каналы (`io_board.h/.c`), `slot[1..15]` — модули RS-485 (номер слота = адрес); `in_di/in_ai` — прочитано с железа, `out_do/out_ao` — выдано; `IoBus_UpdateInputs` → `IoBus_WriteOutputs` в `iobus_task` (5 мс); `IoBus_Scan`/`IoBus_Poll` — заготовка |
| Задачи | `codesys_task` 10 мс, приоритет 3 (`PrgPlc` → `PrgVentilation` → `PrgModbus`); `modbus_task`/`modbus_tcp0..2` — приоритет 2; `iobus_task` 5 мс — приоритет 1; мьютексы не вложены (`IoBus_Lock`, `ModbusTable_Lock`); защита стека: `configCHECK_FOR_STACK_OVERFLOW = 2`, виновная задача — `xStackOverflowTask` |
| Уставки | `stRetain` (`retain.h/.c`) — единственный источник уставок для карты и ФБ; заводские значения — `stRetainDefaults` (FLASH), `Retain_LoadDefaults()` в `main.c` до `PrgPlc_Init`; сохранение во FLASH — следующий этап |
| LwIP | `TCPIP_THREAD_PRIO` 4 (выше прикладных задач, ниже приёма Ethernet 5); user-блок 1 `lwipopts.h`: `MEM_SIZE` 12288, `MEMP_NUM_TCP_PCB` 16, `MEMP_NUM_NETCONN` 10, `MEMP_NUM_NETBUF` 12, `TCPIP_MBOX_SIZE` 16, `DEFAULT_ACCEPTMBOX_SIZE` 8, `DEFAULT_TCP_RECVMBOX_SIZE` 8, `MEMP_NUM_TCPIP_MSG_INPKT` 16, `LWIP_SO_RCVTIMEO`/`LWIP_SO_SNDTIMEO` = 1, `TCPIP_THREAD_STACKSIZE` 1024 (слова); после регенерации WorkBench выставить те же значения в GUI |

## Правила

* Модуль = FB: `S_<Module>` в `.h` + `<Module>_Init`/`<Module>_Process` с первым
  аргументом `S_<Module> *` (VAR_IN_OUT); внутренние функции — `static` в `snake_case`;
  поля: `in_*` — VAR_INPUT, `out_*` — VAR_OUTPUT, прочее — VAR.
* PRG = `S_Prg<Имя>` + `Prg<Имя>_Init`/`Prg<Имя>`; экземпляры — глобалы в `main.c`, внешним файлам видны через `extern`.
* **Логика ФБ — точный дубликат проверенного проекта CODESYS**: цепи, таймеры,
  фиксация аварий и уставки не меняются; допустима только механическая замена
  конструкций МЭК на наши `S_*`/`fb*` (в `fbDamper` «не открыта» — `fbRs`, «не закрыта» — только `fbTon`).
* Код линейный: вложенность `if`/`for`/`while`/`do-while` — не более 2 уровней (ранние
  выходы и небольшие `static`-функции); приёмы классические — без рекурсии, `goto`,
  указательной арифметики и макросов-трюков.
* Include — от `project/user` (`#include "plc/fb/damper.h"`); новый `.c` — в `CMakeLists.txt`; к таблице Modbus обращается только `PrgModbus`; `S_IoBus` — только у `PrgPlc`.
* Пользовательский код — в блоках `/* add user code begin/end */` и в `project/user/**`;
  `libraries/**` и `.ATWP` руками не править.
* Исходники: UTF-8 без BOM, CRLF; комментарии в коде и сообщения коммитов — на русском.
* Коммит — только по явной команде: один этап = один коммит с размерами сборки.

## Что важно помнить

* Ошибки приёмника UART (PERR/FERR/NERR) сами не снимаются — в DMA-режиме RTU «умирает»
  до перезагрузки: `com_port_clear_errors()` вызывается в `ComPort_Init()` и в `ComPort_IRQHandler()`
  по каждому IDLE; `USART_ERR_INT` намеренно выключен.
* **ROERR — не ошибка линии**: при «DMA + IDLE» на AT32 он взводится штатно на границе
  кадра; в счётчики `rx_errors` не входит, используется только сторожем `ComPort_ReArm()`.
* Кадр в `com_port` один: задача обязана вызвать `ComPort_ReleaseFrame()`, иначе кадры
  отбрасываются (`rx_dropped`). DE/RE держит железо (RS-485 режим USART).
* `modbus_table`: превышение лимитов протокола (2000 бит / 125 регистров и т. п.) → 0x03
  Illegal Data Value, выход за границу сегмента → 0x02; длина PDU проверяется строго
  (`!= 5` для 0x01..0x06, `!= 6 + byte_count` для 0x0F/0x10).
* После регенерации WorkBench сверить `CRM_PLL_SOURCE_HEXT` в `wk_system_clock_config()`
  и user-блоки; `PHY_ADDRESS` менять только в `.ATWP` (0x03).
* Порт TON/TOF/TP и всех ФБ — один цикл (10 мс); время берётся из `xTaskGetTickCount()`.

## Быстрые команды

```powershell
cmake --preset Debug
cmake --build build/Debug

# прошивка через AT-Link
& C:\AT32IDE\OpenOCD\bin\openocd.exe -s C:\AT32IDE\OpenOCD\share\openocd\scripts `
  -f interface/atlink.cfg -f target/at32f437xM.cfg `
  -c "program {build/Debug/AT32F437ZMT7_WorkBench.elf} verify reset exit"
```

## Файлы

| файл | о чём |
|---|---|
| `PLC.md` | структура прикладной программы ПЛК: экземпляры, инициализация, задачи, роли программ |
| `PINMAP.md` | карта пинов: Ethernet/RMII, RS-485, ADC/DAC, DI/DO |
| `registers.csv` | карта регистров Modbus — генерируется при сборке, в git не хранится |
| `BUILD_FLASH.md` | сборка, прошивка, отладка, чтение диагностики EMAC |
| `../BOARD_ETH_NOTES.md` | подробно про Ethernet: причины отказа, `.ATWP`, диагностика |
