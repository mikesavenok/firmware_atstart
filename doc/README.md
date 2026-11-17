# AT32F437ZMT7_WorkBench — заметки по проекту

ПЛК на AT-START-F437 (AT32F437ZMT7 + DM9162, RMII): 3× RS-485 (Modbus RTU),
4× ADC, DAC, 4 DO, 8 DI, Ethernet 100 Мбит + LwIP, FreeRTOS.

**Cline: начинай с раздела «Где остановились».**

## Где остановились (17.11.2026, коммит `39088d0`)

| Что | Состояние |
|---|---|
| Сборка / прошивка | OK, `build/Debug`, FLASH 75224 B, RAM 67944 B, прошивка `Verified OK` |
| Ethernet (EMAC + LwIP + DM9162) | Работает: `Ethernet 2` = Up/100 Mbps, `ping 192.168.30.239` = 4/4 TTL=255 |
| Modbus RTU (USART1, slave 1) | Работает: `01 03 00 00 00 01 84 0A` → `01 03 02 04 D2 3A D9` |
| USART2 / USART3 (RS-485) | Настроены, на железе не проверялись |
| Карта регистров Modbus | Заглушка: регистр 0 = 1234, DI/ADC/DO/DAC в регистры не пишутся |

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

* Правки в файлах, сгенерированных WorkBench, помечены ⚠ в `../BOARD_ETH_NOTES.md`
  (RMII-пины, `PHY_ADDRESS`, USART3 → PB10/PB11). После перегенерации проекта в
  WorkBench их нужно повторить — иначе Ethernet снова перестанет работать.
* MAC форсирован 100 Мбит/полный дуплекс (`auto_nego = OFF`), PHY автосогласуется.
* Wi-Fi адаптер ПК находится в 192.168.30.0/24, поэтому `ping` — только с `-S`,
  либо отключить Wi-Fi.
* Пользовательский код живёт в блоках `/* add user code begin ... */` и в
  `project/user/**`, чтобы пережить регенерацию WorkBench.

## Файлы

| файл | о чём |
|---|---|
| `PINMAP.md` | карта пинов: Ethernet/RMII, RS-485, ADC/DAC, DI/DO |
| `BUILD_FLASH.md` | сборка, прошивка, отладка, чтение диагностики EMAC |
| `../BOARD_ETH_NOTES.md` | подробно про Ethernet: причины отказа, правки ⚠ |
