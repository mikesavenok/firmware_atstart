# AT32F437ZMT7_WorkBench — заметки по проекту

ПЛК на AT-START-F437 (AT32F437ZMT7 + DM9162, RMII): 3× RS-485 (Modbus RTU),
6× ADC, DAC, 8 DO, 8 DI, Ethernet 100 Мбит + LwIP, FreeRTOS.

**Cline: начинай с раздела «Где остановились».**

## Где остановились (19.11.2026: Modbus TCP на 502 проверен на железе с Modbus Poll — опрос сам восстанавливается после обрыва кабеля и после пропадания питания платы; RTU + каркасы KBus/RTU Master; регенерация WorkBench от 18.11)

| Что | Состояние |
|---|---|
| Сборка | OK, `build/Debug`, 0 ошибок, FLASH 91212 B, RAM 114048 B (прошивка — см. `BUILD_FLASH.md`); `-Wunused-parameter` в сгенерированных `wk_emac.c`/`wk_lwip.c`/`ethernetif.c` были и раньше |
| Перегенерация WorkBench | Выполнена: ADC1 = 6 каналов, DI = PE7..PE14 (pull-down), DO = PD12 + PG2..PG8, LED = PD13..PD15, USART3 = PB10/PB11/PB14, FreeRTOS heap 64 КБ, `wk_clkout1_init()` |
| Ethernet (EMAC + LwIP + DM9162) | Проверено на железе: Up/100 Mbps, `ping 192.168.30.239` 4/4, порт 502 отвечает. Автовосстановление после обрыва кабеля: `eth_link_thread` (`wk_lwip.c`, 500 мс) → `ethernetif_update_config()` → `wk_eth_emac_restart()` (`ethernetif.c`, user-блок): `emac_stop()`, снятие `RBU/TBU/RPS/TPS/NIS/AIS`, переустановка адресов дескрипторов TX/RX, перевзвод RX-прерываний, `emac_start()`. `emac_dma_software_reset_set()` не использовать — он обнуляет `DMA_BMR` из `wk_emac_init()`. Счётчики: `wk_eth_link_up_count`, `wk_eth_link_down_count`, `wk_eth_emac_restarts`. Проверено с Modbus Poll (19.11.2026): после обрыва кабеля и после пропадания/возврата питания платы TCP-опрос возобновляется без перезагрузки и без ручного переподключения клиента |
| Modbus RTU (USART1, slave 1) | Слои переписаны (`port/com_port` → `modbus/modbus_rtu_slave` → `modbus/modbus_table`); раньше работало: `01 03 00 00 00 01 84 0A` → `01 03 02 04 D2 3A D9`, после рефакторинга — проверить на железе |
| USART2 / USART3 (RS-485) | Настроены, на железе не проверялись |
| Таблица Modbus | 4 сегмента: `coils` 0..1967, `discrete_inputs` 0..1999, `input_registers` 0..124, `holding_registers` 0..122; общая для RTU и TCP, мьютекс внутри |
| Тест-значение | `stModbusTable1.holding_registers[0] = 1234` в `main.c` (Modbus Poll: 03, адрес 0) |
| Привязка DI/ADC/DO к таблице | Пока нет: `gpio_control.c` в таблицу не пишет (следующий шаг после проверки RTU) |
| User-код GPIO | `gpio_control.c`: DI → `di_state`, `GPIO_Control_ApplyOutputs()` → DO1..DO8 |
| Modbus TCP Server (порт 502) | `project/user/modbus/modbus_tcp_slave.c`, задача `modbus_tcp` (512 слов, приоритет 3): netconn listen → accept → разбор потока MBAP и ответ на той же `stModbusTable1`; проверено на железе (`00 01 00 00 00 06 01 03 00 00 00 0A` → 20 байт данных). Idle-таймаут клиента 10 с (`MODBUS_TCP_IDLE_TIMEOUT_MS`), при `ERR_TIMEOUT` и упавшем линке сокет освобождается сразу, чтобы SCADA переподключилась после возврата кабеля без ожидания таймаута. Проверено с Modbus Poll: при обрыве кабеля цикл опроса продолжается после восстановления линка, при пропадании питания платы клиент переподключается сам (TCP-сессия рвётся, `netconn_accept` принимает новую). Диагностика в Live Watch: `accept_count` (растёт — accept работает), `accepted_errors` + `last_accept_err` (ERR_MEM = кончились пулы), `total_requests` (растёт — кадры разбираются), `client_close_count` + `last_recv_err` (почему закрыт клиент) |
| Каркасы Modbus RTU Master, KBus | Заготовки без экземпляров (код вырезается `--gc-sections`): `modbus_rtu_master`, `kbus/io_modules` (16 модулей, каналы `uint8`) |
| Защита стека задач | `configCHECK_FOR_STACK_OVERFLOW = 2` + `vApplicationStackOverflowHook()`; виновная задача — в `xStackOverflowTask` |

Следующий этап: привязать DI/ADC/DO к таблице под `ModbusTable_Lock`
(`gpio_control.c` пока в таблицу не пишет), затем проверить на железе RTU после
рефакторинга (USART1 115200 8N1, slave 1) и RS-485 на USART2/USART3, после —
RTU Master и KBus.

## Modbus TCP — кратко

`modbus_tcp_slave.c`: `netconn` listen на 502 (один клиент за раз), склейка потока
в `rx_buf` по `length` из MBAP (фрагментация + pipelining), unit id свой/`0x00`/`0xFF`,
ответ одним `netconn_write`. Таймауты recv/send 5 с, закрытие после 60 с тишины —
полуоткрытый сокет (кабель выдернули, FIN/RST нет) не вешает задачу. В `lwipopts.h`
(user-блок 1): `LWIP_SO_RCVTIMEO`/`LWIP_SO_SNDTIMEO` = 1, `MEM_SIZE` 8192, пулы
`MEMP_NUM_TCP_PCB` 10 / `MEMP_NUM_NETCONN` 6 (TIME_WAIT тоже ест `tcp_pcb`).

Почтовые ящики и пулы LwIP (user-блок 1, дублируются через `#undef` — WorkBench
генерирует свои значения выше): `TCPIP_MBOX_SIZE` 16, `DEFAULT_ACCEPTMBOX_SIZE` 8,
`DEFAULT_TCP_RECVMBOX_SIZE` 8, `MEMP_NUM_NETBUF` 8 (по умолчанию 2!),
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
* Пользовательский код живёт в блоках `/* add user code begin ... */` и в
  `project/user/**`, чтобы пережить регенерацию WorkBench.

## Файлы

| файл | о чём |
|---|---|
| `PINMAP.md` | карта пинов: Ethernet/RMII, RS-485, ADC/DAC, DI/DO |
| `BUILD_FLASH.md` | сборка, прошивка, отладка, чтение диагностики EMAC |
| `../BOARD_ETH_NOTES.md` | подробно про Ethernet: причины отказа, настройки `.ATWP`, диагностика |
