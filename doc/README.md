# AT32F437ZMT7_WorkBench — заметки по проекту

ПЛК на AT-START-F437 (AT32F437ZMT7 + DM9162, RMII): 3× RS-485 (Modbus RTU),
6× ADC, DAC, 8 DO, 8 DI, Ethernet 100 Мбит + LwIP, FreeRTOS.

**Cline: начинай с раздела «Где остановились».**

## Где остановились (19.11.2026: каркасы KBus/Modbus + защита стека; регенерация WorkBench от 18.11)

| Что | Состояние |
|---|---|
| Сборка | OK, `build/Debug`, 0 ошибок, FLASH 78252 B, RAM 105712 B (прошивка — см. `BUILD_FLASH.md`); 14 `-Wunused-parameter` в сгенерированных `wk_emac.c`/`wk_lwip.c`/`ethernetif.c` были и раньше |
| Перегенерация WorkBench | Выполнена: ADC1 = 6 каналов, DI = PE7..PE14 (pull-down), DO = PD12 + PG2..PG8, LED = PD13..PD15, USART3 = PB10/PB11/PB14, FreeRTOS heap 64 КБ, `wk_clkout1_init()` |
| Ethernet (EMAC + LwIP + DM9162) | Код восстановлен после регенерации (лог прошлых прогонов: Up/100 Mbps, `ping 192.168.30.239` 4/4) — проверить на железе после прошивки |
| Modbus RTU (USART1, slave 1) | Слои переписаны (`port/com_port` → `modbus/modbus_rtu_slave` → `modbus/modbus_table`); раньше работало: `01 03 00 00 00 01 84 0A` → `01 03 02 04 D2 3A D9`, после рефакторинга — проверить на железе |
| USART2 / USART3 (RS-485) | Настроены, на железе не проверялись |
| Таблица Modbus | 4 сегмента: `coils` 0..1967, `discrete_inputs` 0..1999, `input_registers` 0..124, `holding_registers` 0..122; общая для RTU и TCP, мьютекс внутри |
| Тест-значение | `stModbusTable1.holding_registers[0] = 1234` в `main.c` (Modbus Poll: 03, адрес 0) |
| Привязка DI/ADC/DO к таблице | Пока нет: `gpio_control.c` в таблицу не пишет (следующий шаг после проверки RTU) |
| User-код GPIO | `gpio_control.c`: DI → `di_state`, `GPIO_Control_ApplyOutputs()` → DO1..DO8 |
| Каркасы Modbus TCP / RTU Master, KBus | Заготовки без экземпляров (код вырезается `--gc-sections`): `modbus_tcp_slave`, `modbus_rtu_master`, `kbus/io_modules` (16 модулей, каналы `uint8`) |
| Защита стека задач | `configCHECK_FOR_STACK_OVERFLOW = 2` + `vApplicationStackOverflowHook()`; виновная задача — в `xStackOverflowTask` |

Следующий этап (согласован): проверить на железе RTU после рефакторинга, затем
**Modbus TCP Server на порту 502 поверх LwIP** на той же таблице. Стек TCP-задачи —
512 слов (2 КБ), а не 256: LwIP/netconn глубоко вложены.

## План этапа Modbus TCP

1. Отдельная задача `modbus_tcp_task`, порт 502. В `lwipopts.h` стоит `LWIP_RAW 0`,
   поэтому raw API недоступен — использовать `netconn` (или `socket`).
2. Разбор MBAP-заголовка (7 байт) + PDU. Обработка PDU уже вынесена в
   `project/user/modbus/modbus_table.c` (`ModbusTable_ProcessPdu`, функции
   0x01/02/03/04/05/06/0F/10) — TCP-слой вызывает её так же, как RTU.
3. Таблица `stModbusTable1` уже общая для RTU и TCP и защищена мьютексом
   (`ModbusTable_Lock/Unlock`), мьютекс создаётся до `vTaskStartScheduler()`.
4. Проверка: `Test-NetConnection 192.168.30.239 -Port 502` или Modbus Poll (TCP);
   RTU при этом должен продолжать отвечать.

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
