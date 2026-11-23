# AT32F437ZMT7_WorkBench — заметки по проекту

ПЛК на AT-START-F437 (AT32F437ZMT7 + DM9162, RMII): 3× RS-485 (Modbus RTU),
6× ADC, DAC, 8 DO, 8 DI, Ethernet 100 Мбит + LwIP, FreeRTOS.

**Cline: начинай с раздела «Где остановились».**

## Где остановились (23.11.2026: карта регистров для SCADA — 4 буфера по модели `fbModbusTCPSlave`, каждый с адреса 0; регистровые сегменты расширены до 512; iobus в Modbus не отдаётся; ранее: Modbus TCP на 502 — до трёх одновременных клиентов, RTU + защита приёмника USART1, каркасы KBus/RTU Master, регенерация WorkBench от 18.11)

| Что | Состояние |
|---|---|
| Сборка | OK, `build/Debug`, 0 ошибок, FLASH 92820 B, RAM 122088 B (прошивка — см. `BUILD_FLASH.md`); `-Wunused-parameter` в сгенерированных `wk_emac.c`/`wk_lwip.c`/`ethernetif.c` были и раньше |
| Перегенерация WorkBench | Выполнена: ADC1 = 6 каналов, DI = PE7..PE14 (pull-down), DO = PD12 + PG2..PG8, LED = PD13..PD15, USART3 = PB10/PB11/PB14, FreeRTOS heap 64 КБ, `wk_clkout1_init()` |
| Ethernet (EMAC + LwIP + DM9162) | Проверено на железе: Up/100 Mbps, `ping 192.168.30.239` 4/4, порт 502 отвечает. Автовосстановление после обрыва кабеля: `eth_link_thread` (`wk_lwip.c`, 500 мс) → `ethernetif_update_config()` → `wk_eth_emac_restart()` (`ethernetif.c`, user-блок): `emac_stop()`, снятие `RBU/TBU/RPS/TPS/NIS/AIS`, переустановка адресов дескрипторов TX/RX, перевзвод RX-прерываний, `emac_start()`. `emac_dma_software_reset_set()` не использовать — он обнуляет `DMA_BMR` из `wk_emac_init()`. Счётчики: `wk_eth_link_up_count`, `wk_eth_link_down_count`, `wk_eth_emac_restarts`. Проверено с Modbus Poll (19.11.2026): после обрыва кабеля и после пропадания/возврата питания платы TCP-опрос возобновляется без перезагрузки и без ручного переподключения клиента |
| Modbus RTU (USART1, slave 1) | Слои переписаны (`port/com_port` → `modbus/modbus_rtu_slave` → `modbus/modbus_table`); раньше работало: `01 03 00 00 00 01 84 0A` → `01 03 02 04 D2 3A D9`. Приёмник USART1 защищён от залипания по флагам ошибок UART (см. «Что важно помнить»): Reset платы в середине посылки больше не убивает приём до следующей перезагрузки. Проверено на железе (19.11.2026, прошивка + чтение регистров через OpenOCD): `USART1_CTRL3 = 0x40C1` (`errien`/`dmaren`/`dmaten`/`rs485en` = 1), `USART1_CTRL1 = 0x201C` (`uen`/`ren`/`ten`/`idleien` = 1), `USART1_STS = 0x00C0` (только `tdc`/`tdbe`, флагов ошибок нет), `stComPort1.rx_errors = 0`, `rx_dropped = 0`; Modbus TCP регресс 60/60. Осталось проверить на стенде Reset платы во время опроса в Modbus Poll (115200 8N1, slave 1) — приём должен восстановиться сам, `rx_errors` растёт |
| USART2 / USART3 (RS-485) | Настроены, на железе не проверялись |
| Таблица Modbus | 4 сегмента: `coils` 0..1967, `discrete_inputs` 0..1999, `input_registers` 0..511, `holding_registers` 0..511; общая для RTU и TCP, мьютекс внутри. Регистровые сегменты больше одного пакета — SCADA читает блоками по 125 с адреса 0 |
| Карта регистров | `project/user/modbus/modbus_map.h/.c`: union-поля поверх сегментов (аналог `ADR` + `SIZEOF` в `fbModbusTCPSlave`), `ModbusMap_Apply()` — уставки SCADA → `in_*`, `ModbusMap_Publish()` — `out_*` → регистры; обе под мьютексом. Полная карта адресов — `doc/REGISTERS.md` |
| Шина iobus и Modbus | Намеренно разделены: у iobus своя адресация (слот + тип канала + номер), в Modbus попадают только переменные алгоритма, поэтому замена/добавление модуля не сдвигает адреса для SCADA |
| Тест-значение | `stModbusMap` → `u16_test_value`, регистр хранения 8 = 1234 (Modbus Poll: 03, адрес 0, quantity 10) |
| Привязка DI/ADC/DO к таблице | Пока нет: `stDiscreteControl`/`stAnalogControl` в таблицу не пишут — это следующий шаг (место в `my_task01_func` между `ModbusMap_Apply` и `ModbusMap_Publish` занято вызовом алгоритма) |
| User-код дискретных каналов | `discrete_control.c`: DI → `di_state`, `Discrete_Control_ApplyOutputs()` → DO1..DO8 |
| Modbus TCP Server (порт 502) | `project/user/modbus/modbus_tcp_slave.c`, пул из трёх задач `modbus_tcp0..2` (512 слов, приоритет 3, константа `MODBUS_TCP_MAX_CLIENTS`): один listen-сокет, каждая задача спит в `netconn_accept()` и обслуживает своего клиента; разбор потока MBAP и ответ на той же `stModbusTable1`; проверено на железе (`00 01 00 00 00 06 01 03 00 00 00 0A` → 20 байт данных). Idle-таймаут клиента 10 с (`MODBUS_TCP_IDLE_TIMEOUT_MS`), при `ERR_TIMEOUT` и упавшем линке сокет освобождается сразу, чтобы SCADA переподключилась после возврата кабеля без ожидания таймаута. Проверено с Modbus Poll: при обрыве кабеля цикл опроса продолжается после восстановления линка, при пропадании питания платы клиент переподключается сам (TCP-сессия рвётся, `netconn_accept` принимает новую). Многоклиентность проверена на железе (PowerShell-тест, три `TcpClient`): 60 из 60 запросов FC03 при трёх одновременных подключениях, 4-й клиент ждёт в accept-очереди (backlog = `MODBUS_TCP_MAX_CLIENTS`) и получает ответ, как только освобождается слот. Диагностика в Live Watch: `accept_count` (растёт — accept работает), `accepted_errors` + `last_accept_err` (ERR_MEM = кончились пулы), `clients[n].total_requests` (растёт — кадры разбираются в слоте n), `client_close_count` + `clients[n].last_recv_err`/`last_write_err` (почему закрыт клиент) |
| Каркасы Modbus RTU Master, KBus | Заготовки без экземпляров (код вырезается `--gc-sections`): `modbus_rtu_master`, `iobus/io_modules` (16 модулей, каналы `uint8`) |
| Защита стека задач | `configCHECK_FOR_STACK_OVERFLOW = 2` + `vApplicationStackOverflowHook()`; виновная задача — в `xStackOverflowTask` |

Следующий этап: каркас алгоритма PLS_PRG1. Переменные алгоритма уже заведены в
`S_ModbusMap` (`stModbusMap.in_*` / `out_*`), а место вызова — между
`ModbusMap_Apply()` и `ModbusMap_Publish()` в `my_task01_func` (`freertos_app.c`);
сам алгоритм только читает `in_*` и пишет `out_*`, таблицу и мьютекс не трогает.
Сырые DI/ADC/DO в Modbus по-прежнему не отдаём — они живут в iobus, в карту
попадают только переменные алгоритма. Затем проверить на железе RTU после
рефакторинга (USART1 115200 8N1, slave 1) — в том числе Reset платы во время
опроса: приём должен восстановиться сам (растёт `stComPort1.rx_errors`,
`rx_dropped` не копится бесконечно) — и RS-485 на USART2/USART3, после —
RTU Master и KBus. Modbus TCP с тремя одновременными клиентами готов и проверен
(19.11.2026): при регенерации `lwipopts.h` заново выставить `MEM_SIZE` 12288 и
пулы `MEMP_NUM_TCP_PCB` 16 / `MEMP_NUM_NETCONN` 10 / `MEMP_NUM_NETBUF` 12.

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
| `BUILD_FLASH.md` | сборка, прошивка, отладка, чтение диагностики EMAC |
| `../BOARD_ETH_NOTES.md` | подробно про Ethernet: причины отказа, настройки `.ATWP`, диагностика |
