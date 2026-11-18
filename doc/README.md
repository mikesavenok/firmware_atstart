# AT32F437ZMT7_WorkBench — заметки по проекту

ПЛК на AT-START-F437 (AT32F437ZMT7 + DM9162, RMII): 3× RS-485 (Modbus RTU),
6× ADC, DAC, 8 DO, 8 DI, Ethernet 100 Мбит + LwIP, FreeRTOS.

**Cline: начинай с раздела «Где остановились».**

## Где остановились (18.11.2026, после перегенерации WorkBench)

| Что | Состояние |
|---|---|
| Сборка | OK, `build/Debug`, 0 ошибок (прошивка — см. `BUILD_FLASH.md`) |
| Перегенерация WorkBench | Выполнена: ADC1 = 6 каналов, DI = PE7..PE14 (pull-down), DO = PD12 + PG2..PG8, LED = PD13..PD15, USART3 = PB10/PB11/PB14, FreeRTOS heap 64 КБ, `wk_clkout1_init()` |
| Ethernet (EMAC + LwIP + DM9162) | Код восстановлен после регенерации (лог прошлых прогонов: Up/100 Mbps, `ping 192.168.30.239` 4/4) — проверить на железе после прошивки |
| Modbus RTU (USART1, slave 1) | Работает: `01 03 00 00 00 01 84 0A` → `01 03 02 04 D2 3A D9` |
| USART2 / USART3 (RS-485) | Настроены, на железе не проверялись |
| Карта регистров Modbus | 10 регистров: DI=0, ADC0..5=1..6, DO=7, DAC=8 (регистр 9 — резерв) |
| User-код GPIO | `gpio_control.c`: DI → `di_state`, `GPIO_Control_ApplyOutputs()` → DO1..DO8 |

Следующий этап (согласован): **Modbus TCP Server на порту 502 поверх LwIP**,
общая карта регистров с RTU под мьютексом.

## План этапа Modbus TCP

1. Отдельная задача `modbus_tcp_task`, порт 502. В `lwipopts.h` стоит `LWIP_RAW 0`,
   поэтому raw API недоступен — использовать `netconn` (или `socket`).
2. Разбор MBAP-заголовка (7 байт) + PDU; коды функций 0x03 / 0x06 те же, что уже
   реализованы в `project/user/modbus/modbus_slave.c` — вынести обработку PDU в
   общую функцию, чтобы RTU и TCP делили один код.
3. Карта регистров `stModbusSlave1.registers[]` — общая для RTU и TCP; доступ из
   `modbus_task` и `modbus_tcp_task` защитить `SemaphoreHandle_t` (mutex,
   создаётся до `vTaskStartScheduler()`).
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
