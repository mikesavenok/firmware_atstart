# AT32F437ZMT7_WorkBench — заметки по проекту

ПЛК на AT-START-F437 (AT32F437ZMT7 + DM9162, RMII): 3× RS-485 (Modbus RTU),
6× ADC, DAC, 8 DO, 8 DI, Ethernet 100 Мбит + LwIP, FreeRTOS.

**Cline: начинай с раздела «Где остановились».**

## Где остановились (28.11.2026: алгоритм сведён к библиотечным таймерам — `S_PlsPrg` вызывает `fbTon`/`fbTof`/`fbTp`, входы и уставки берёт из карты, выходы и `ET` пишет обратно; всё, что не относится к TON/TOF/TP и заслонке (пуск/стоп, аварии, ПИ-уставки, `actual`), из карты и программы удалено; временная задача `codesys_task` убрана — тест таймеров идёт в штатном цикле 10 мс. Ранее в этот день: проект разложен под CODESYS — `project/user/plc/` с `algorithm/` (GVL, структуры, программы) и `library/standard/` (библиотека МЭК), добавлены `gvl_retain` (заводские уставки в `const`) и `S_ParamDamper`; `doc/registers.csv` печатается без столбца «Переменная в программе» (5 столбцов). До этого (24.11.2026): карта регистров на X-списках — `X(тип, имя, описание)`, из неё компилятор строит поля сегмента, `fcNN_*`, копирование в `Apply`/`Publish` и дескрипторы, тест-значение в регистре 511; образ процесса iobus `slot[0..15]`; карта для SCADA — 4 буфера по модели `fbModbusTCPSlave`, каждый с адреса 0; регистровые сегменты до 512; iobus в Modbus не отдаётся; Modbus TCP на 502 — до трёх клиентов, RTU + защита приёмника USART1, каркасы KBus/RTU Master, регенерация WorkBench от 18.11)

| Что | Состояние |
|---|---|
| Сборка | OK, `build/Debug`, 0 ошибок, 0 предупреждений, FLASH 94804 B, RAM 124336 B (прошивка — см. `BUILD_FLASH.md`); `-Wunused-parameter` в сгенерированных `wk_emac.c`/`wk_lwip.c`/`ethernetif.c` были и раньше |
| Перегенерация WorkBench | Выполнена: ADC1 = 6 каналов, DI = PE7..PE14 (pull-down), DO = PD12 + PG2..PG8, LED = PD13..PD15, USART3 = PB10/PB11/PB14, FreeRTOS heap 64 КБ, `wk_clkout1_init()` |
| Ethernet (EMAC + LwIP + DM9162) | Проверено на железе: Up/100 Mbps, `ping 192.168.30.239` 4/4, порт 502 отвечает. Автовосстановление после обрыва кабеля: `eth_link_thread` (`wk_lwip.c`, 500 мс) → `ethernetif_update_config()` → `wk_eth_emac_restart()` (`ethernetif.c`, user-блок): `emac_stop()`, снятие `RBU/TBU/RPS/TPS/NIS/AIS`, переустановка адресов дескрипторов TX/RX, перевзвод RX-прерываний, `emac_start()`. `emac_dma_software_reset_set()` не использовать — он обнуляет `DMA_BMR` из `wk_emac_init()`. Счётчики: `wk_eth_link_up_count`, `wk_eth_link_down_count`, `wk_eth_emac_restarts`. Проверено с Modbus Poll (19.11.2026): после обрыва кабеля и после пропадания/возврата питания платы TCP-опрос возобновляется без перезагрузки и без ручного переподключения клиента |
| Modbus RTU (USART1, slave 1) | Слои переписаны (`port/com_port` → `modbus/modbus_rtu_slave` → `modbus/modbus_table`); раньше работало: `01 03 00 00 00 01 84 0A` → `01 03 02 04 D2 3A D9`. Приёмник USART1 защищён от залипания по флагам ошибок UART (см. «Что важно помнить»): Reset платы в середине посылки больше не убивает приём до следующей перезагрузки. Проверено на железе (19.11.2026, прошивка + чтение регистров через OpenOCD): `USART1_CTRL3 = 0x40C1` (`errien`/`dmaren`/`dmaten`/`rs485en` = 1), `USART1_CTRL1 = 0x201C` (`uen`/`ren`/`ten`/`idleien` = 1), `USART1_STS = 0x00C0` (только `tdc`/`tdbe`, флагов ошибок нет), `stComPort1.rx_errors = 0`, `rx_dropped = 0`; Modbus TCP регресс 60/60. Осталось проверить на стенде Reset платы во время опроса в Modbus Poll (115200 8N1, slave 1) — приём должен восстановиться сам, `rx_errors` растёт |
| USART2 / USART3 (RS-485) | Настроены, на железе не проверялись |
| Таблица Modbus | 4 сегмента: `coils` 0..1967, `discrete_inputs` 0..1999, `input_registers` 0..511, `holding_registers` 0..511; общая для RTU и TCP, мьютекс внутри. Регистровые сегменты больше одного пакета — SCADA читает блоками по 125 с адреса 0 |
| Карта регистров | `project/user/modbus/modbus_map.h/.c`: все переменные объявлены X-списками (`X(тип, имя, описание)`, по списку на сегмент и тип) — из одной строки компилятор строит поле структуры сегмента, копирование в `Apply`/`Publish` и строку таблицы дескрипторов (`ModbusMap_GetFields`, адрес через `offsetof`). Обмен с сегментами — `memcpy` под мьютексом (union'ов и `reserve[]` нет, за размером следит `_Static_assert`). Поля называются `fc<NN>_<имя>`: FC01 — coils, FC02 — discrete inputs, FC03 — holding, FC04 — input. `ModbusMap_Apply()` — регистры SCADA → поля карты, `ModbusMap_Publish()` — поля карты → регистры. Состав — только тест таймеров (`ton`/`tof`/`tp`: вход, уставка, выход, `ET`) и аналоговые вход/выход платы (`ai_pa3`, `ao_pa4`), `output`/`cycle_count` — заделы под алгоритм. Полная карта адресов — `doc/registers.csv` (UTF-8 с BOM, разделитель «;», открывается в Excel; 5 столбцов: функция, адрес, переменная в карте, тип, описание) — генерируется при сборке (`cmake/gen_registers.cmake`, чистый CMake, без Python) |
| Шина iobus и Modbus | Намеренно разделены: у iobus своя адресация (слот + тип канала + номер), в Modbus попадают только переменные алгоритма, поэтому замена/добавление модуля не сдвигает адреса для SCADA |
| Тест-значение | регистр хранения 511 = 1234, пишет `ModbusMap_Init()` (`MODBUS_MAP_TEST_ADDR` = последний регистр сегмента; Modbus Poll: 03, адрес 511, quantity 1) |
| Образ процесса iobus | `project/user/iobus/io_modules.h/.c`: `S_IoBus` = `slots[0..15]` (`KIOS_SLOTS_MAX` 16). `slot[0]` — бортовые каналы платы (`IoBus_ConfigureBase`; исполнение платы без бортовых IO — четыре нуля, код тот же), `slot[1..15]` — модули RS-485 (номер слота = адрес на шине, адрес 0 на линии не используется). Направления названы глазами программы: `in_di/in_ai` — прочитано с железа, `out_do/out_ao` — выдано в железо. Цикл: `IoBus_UpdateInputs` → `IoBus_WriteOutputs` (обмен слотами 1..15 — заготовка `IoBus_Poll`, `stIoBus.port == NULL`) |
| Бортовые каналы = `slot[0]` | `project/user/iobus/io_board.h/.c`: пины платы ↔ каналы слота. DI1..DI8 (PE7..PE14) → `in_di[0..7]`, ADC1 (6 каналов) → `in_ai[0..5]` (код 0..4095), `out_do[0..7]` → DO1..DO8 (PD12, PG2..PG8), `out_ao[0]` → ЦАП PA4. Драйверы ножек прежние: `Discrete_Control_Process()`/`Analog_Control_Process()` вызываются отсюда, а не из задачи напрямую |
| Modbus TCP Server (порт 502) | `project/user/modbus/modbus_tcp_slave.c`, пул из трёх задач `modbus_tcp0..2` (512 слов, приоритет 3, константа `MODBUS_TCP_MAX_CLIENTS`): один listen-сокет, каждая задача спит в `netconn_accept()` и обслуживает своего клиента; разбор потока MBAP и ответ на той же `stModbusTable1`; проверено на железе (`00 01 00 00 00 06 01 03 00 00 00 0A` → 20 байт данных). Idle-таймаут клиента 10 с (`MODBUS_TCP_IDLE_TIMEOUT_MS`), при `ERR_TIMEOUT` и упавшем линке сокет освобождается сразу, чтобы SCADA переподключилась после возврата кабеля без ожидания таймаута. Проверено с Modbus Poll: при обрыве кабеля цикл опроса продолжается после восстановления линка, при пропадании питания платы клиент переподключается сам (TCP-сессия рвётся, `netconn_accept` принимает новую). Многоклиентность проверена на железе (PowerShell-тест, три `TcpClient`): 60 из 60 запросов FC03 при трёх одновременных подключениях, 4-й клиент ждёт в accept-очереди (backlog = `MODBUS_TCP_MAX_CLIENTS`) и получает ответ, как только освобождается слот. Диагностика в Live Watch: `accept_count` (растёт — accept работает), `accepted_errors` + `last_accept_err` (ERR_MEM = кончились пулы), `clients[n].total_requests` (растёт — кадры разбираются в слоте n), `client_close_count` + `clients[n].last_recv_err`/`last_write_err` (почему закрыт клиент) |
| Программа PLS_PRG1 | `project/user/plc/algorithm/pls_prg.h/.c`: `S_PlsPrg` — VAR (экземпляры `S_Ton`/`S_Tof`/`S_Tp`, `step_count`) + два VAR_IN_OUT (`S_IoBus *io` — понадобится заслонке, `S_ModbusMap *map`). `PlsPrg_Step`: `pls_prg_read_inputs` (`fc01_*_in`, `fc03_*_pt`) → `fbTon`/`fbTof`/`fbTp` → `pls_prg_write_outputs` (`fc02_*_q`, `fc04_*_et`). Технологической логики, кроме таймеров, нет: заслонка (`S_ParamDamper` из `gvl_retain`) — следующий этап |
| Структура PLC (стиль CODESYS) | `project/user/plc/`: `algorithm/` — GVL и программы (`gvl_retain`, `gvl_constant.h`, `struct.h`, `pls_prg`), `library/standard/` — библиотека МЭК. Целевое дерево и соответствие проекту CODESYS — раздел «Целевая структура (как в CODESYS)». Include — от `project/user`: `#include "plc/algorithm/pls_prg.h"` |
| Библиотека таймеров | `plc/library/standard/timer.h/.c`: `S_Ton`/`S_Tof`/`S_Tp` + `fbTon`/`fbTof`/`fbTp`, вызов раз в цикл задачи; время — `xTaskGetTickCount()` × `portTICK_PERIOD_MS`, точность равна периоду вызывающей задачи, поэтому у TON/TOF/TP (и у всех ФБ) должен быть один и тот же цикл |
| GVL retain | `plc/algorithm/gvl_retain.h/.c`: `S_GvlRetain` (version, crc, `S_ParamDamper` приточной и вытяжной заслонки: концевики, время хода, задержка пуска). Заводские значения — `static const s_defaults` (FLASH, ОЗУ не занимает), `GvlRetain_LoadDefaults()` копирует их в рабочую `gvl_retain`. Сохранение в FLASH — следующий этап |
| Цикл ПЛК (10 мс) | `my_task01_func`: `IoBus_UpdateInputs` → `ModbusMap_Apply` → `PlsPrg_Step` → `IoBus_WriteOutputs` → `ModbusMap_Publish` → `vTaskDelay(10)`. Порядок как в задаче МЭК: входы читаются до программы, выходы выдаются после |
| Каркасы Modbus RTU Master, шина расширения | Заготовки без экземпляров (код вырезается `--gc-sections`): `modbus_rtu_master`, `IoBus_Scan`/`IoBus_Poll`. Выходы модулей расширения уходят в шину кадром «выходы + входы» в начале следующего цикла (RS-485 полудуплексная): задержка один цикл |
| Защита стека задач | `configCHECK_FOR_STACK_OVERFLOW = 2` + `vApplicationStackOverflowHook()`; виновная задача — в `xStackOverflowTask` |

Следующий этап: развернуть дерево CODESYS (FunctionalBlocks → `algorithm/fb/`,
Programs → три `prg_*`, Struct → `struct.h`, GVL → `gvl*`).
1. `struct.h` — все `S_Param*` проекта (`S_ParamDamper`, `S_ParamFan`, `S_ParamHeater`,
   `S_ParamPid`, `S_ParamPump`, `S_ParamSeason`, `S_ParamStandby`) и структуры
   регистров `S_HoldingReg`, `S_HoldingRegisters`, `S_InputRegisters` (обёртки над
   X-списками карты).
2. `gvl.h/.c` — экземпляры ФБ (`fdDamper`, `fdFan`, …) и рабочие переменные;
   `gvl_constant.h` — константы проекта; `gvl_retain` — уставки (заводские `const`
   во FLASH, рабочая копия в ОЗУ).
3. `algorithm/fb/` — `damper.h/.c` на `TP` + `S_ParamDamper` + DI/DO слота 0, затем
   каркасы остальных: DailyTimer, ExhaustUnit, Fan, Fan_origin, Heater, Pump,
   Pump_origin, SafetyManager, Season, StandbyManager, SupplyUnit, WeeklyTimer
   (`S_<Имя>` + `<Имя>_Init`/`<Имя>_Process`).
4. `prg_ventilation` (таймеры и заслонки; ныне `pls_prg`), `prg_modbus_tcp` (карта;
   ныне `modbus/modbus_map`), `prg_main` (вызов программ) и `task_10ms` (вызов
   программ из `my_task01_func`). Адреса карты при переносе сдвинутся —
   `doc/registers.csv` перегенерировать, SCADA-проект поправить.
5. `gvl_retain` во FLASH: запись по явной команде SCADA с `crc`/`version`, загрузка
   при старте, `GvlRetain_LoadDefaults()` — только для пустой/битой области.
6. Проверка таймеров на железе (Modbus Poll, TCP 192.168.30.239:502 или RTU
   115200 8N1 slave 1): `FC05` адрес 0 (`ton_in`) при `FC03` адрес 4 (`ton_pt`) = 2000 →
   `FC02` адрес 0 = 1, `FC04` адрес 3 растёт до 2000; снять бит — оба в 0. TOF:
   `FC03` адрес 5 = 3000, `FC05` адрес 1 → `FC02` адрес 1 держится 3 с после снятия
   входа. TP: `FC03` адрес 6 = 1000, фронт `FC05` адрес 2 → `FC02` адрес 2 = 1 ровно
   1 с. `FC04` адрес 2 (`cycle_count`) считает циклы 10 мс.
7. Шина модулей расширения: порт USART2 (`S_ComPort`) в `IoBus_Init`, затем
   `IoBus_Scan` (паспорта модулей → `slot[1..15]`) и `IoBus_Poll` (кадр «выходы +
   входы»). После — ПИ-регулятор в `prg_ventilation`, RTU Master, KBus.

Modbus TCP с тремя одновременными клиентами готов и проверен (19.11.2026): при
регенерации `lwipopts.h` заново выставить `MEM_SIZE` 12288 и пулы
`MEMP_NUM_TCP_PCB` 16 / `MEMP_NUM_NETCONN` 10 / `MEMP_NUM_NETBUF` 12.

## Целевая структура (как в CODESYS)

Дерево Application реального проекта повторяем один к одному: FunctionalBlocks →
`algorithm/fb/`, Programs → три `prg_*`, Struct → `algorithm/struct.h`, GVL →
`gvl.h/.c` + `gvl_constant.h` + `gvl_retain.h/.c`, задача → `task_10ms`.

| CODESYS | У нас |
|---|---|
| FunctionalBlocks: DailyTimer, Damper, ExhaustUnit, Fan, Fan_origin, Heater, Pump, Pump_origin, SafetyManager, Season, StandbyManager, SupplyUnit, WeeklyTimer | `plc/algorithm/fb/<имя>.h/.c` — `S_<Имя>` + `<Имя>_Init`/`<Имя>_Process` (пока нет) |
| Programs: PRG_Main, PRG_ModbusTCP, PRG_Ventilation | `prg_main.*` (пока нет); `modbus/modbus_map.*` → `prg_modbus_tcp.*`; `plc/algorithm/pls_prg.*` → `prg_ventilation.*` |
| Struct: S_HoldingReg, S_HoldingRegisters, S_InputRegisters, S_ParamDamper, S_ParamFan, S_ParamHeater, S_ParamPid, S_ParamPump, S_ParamSeason, S_ParamStandby | `plc/algorithm/struct.h` (сейчас только `S_ParamDamper`) |
| GVL, GVL_Constant, GVL_Retain | `gvl.h/.c` (пока нет), `plc/algorithm/gvl_constant.h`, `gvl_retain.h/.c` |
| Task configuration | `task_10ms.h/.c` (пока нет): программы вызывает `my_task01_func` каждые 10 мс |

Текущий срез (28.11.2026): `algorithm/` = `struct.h`, `gvl_constant.h`, `gvl_retain`,
`pls_prg` (только таймеры TON/TOF/TP), `library/standard/timer.*`; карта обмена —
`modbus/modbus_map.*`. Отдельной задачи под алгоритм нет (`codesys_task` удалена):
программы вызываются задачей 10 мс, как PRG в Task configuration CODESYS.

Правила, чтобы новый код не пришлось переделывать:
* FB/PRG = `S_<Имя>` с VAR + `<Имя>_Init`/`<Имя>_Process`, первый аргумент — указатель
  на свою структуру (VAR_IN_OUT), внутренние функции — `static` в `snake_case`;
* поля структур: `in_*` — VAR_INPUT, `out_*` — VAR_OUTPUT; переменные карты —
  `fc<NN>_<имя>` и объявляются только в X-списках `modbus_map.h`;
* программы к полям карты напрямую не обращаются: чтение/запись — через
  `ModbusMap_Apply` / `ModbusMap_Publish` под мьютексом (роль `PRG_ModbusTCP`);
* include — от `project/user`: `#include "plc/algorithm/fb/damper.h"`;
* новый `.c` — в `CMakeLists.txt` (`target_sources`).

`doc/plc_structure.png` — первый эскиз дерева (путь `project/user/algorithm/` устарел);
актуальна таблица выше.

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
| `plc_structure.png` | план дерева `project/user/plc/` в стиле CODESYS (GVL, `fb/`, программы, конфигурация задач); путь на картинке — ещё `project/user/algorithm/` |
| `BUILD_FLASH.md` | сборка, прошивка, отладка, чтение диагностики EMAC |
| `../BOARD_ETH_NOTES.md` | подробно про Ethernet: причины отказа, настройки `.ATWP`, диагностика |
