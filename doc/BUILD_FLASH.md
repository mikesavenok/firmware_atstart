# Сборка, прошивка, отладка

## Сборка

CMake + Ninja + `arm-none-eabi-gcc` (должен быть в `PATH`), пресеты в
`CMakePresets.json`, результат — `build/Debug/AT32F437ZMT7_WorkBench.elf`.

```powershell
cmake --preset Debug          # конфигурация (один раз)
cmake --build build/Debug     # сборка
```

Размеры (этап «каркасы KBus/Modbus + защита стека»): FLASH 78252 B, RAM 105712 B.

## Прошивка (AT-Link, OpenOCD из AT32IDE)

```powershell
& C:\AT32IDE\OpenOCD\bin\openocd.exe -s C:\AT32IDE\OpenOCD\share\openocd\scripts `
  -f interface/atlink.cfg -f target/at32f437xM.cfg `
  -c "program {build/Debug/AT32F437ZMT7_WorkBench.elf} verify reset exit"
```

Ожидаемый финал в логе: `** Verified OK **`.

## Отладка в VS Code

`.vscode/launch.json` → конфигурация **Debug AT32F437 (AT-Link)** (cortex-debug +
OpenOCD, Cortex Live Watch 4 Гц, остановка на `main`). Через Live Watch удобно
смотреть `stModbusTable1`, `stComPort1`, `stModbusRtuSlave1`, `stAnalogControl`,
`stGpioData`, `wk_emac_diag_*`. По Modbus в первую очередь интересны счётчики:
`stComPort1.rx_dropped`, `stComPort1.rx_len`,
`stModbusRtuSlave1.total_requests`, `stModbusRtuSlave1.broadcast_requests`,
`stModbusRtuSlave1.crc_errors`, `stModbusTable1.exception_count`. Если сработала
защита стека, МК стоит в `vApplicationStackOverflowHook()`, виновная задача — в
`xStackOverflowTask`.

## Диагностика EMAC без отладчика

Адреса переменных смотреть в `build/Debug/AT32F437ZMT7_WorkBench.map` (или
`arm-none-eabi-nm`), затем:

```powershell
& $o -s $s -f interface/atlink.cfg -f target/at32f437xM.cfg `
  -c "init" -c "halt" -c "mdw <адрес_wk_emac_diag_status> 4" -c "resume" -c "shutdown"
```

| переменная | смысл |
|---|---|
| `wk_emac_diag_status` | -1 старт, -4 таймаут сброса EMAC DMA (нет REF_CLK), -2 PHY init не завершён, 1 PHY ok, 0 `wk_emac_init()` завершён |
| `wk_emac_diag_phy_mask` | бит n = на MDIO-адресе n ответил PHY (норма 0x08) |
| `wk_emac_diag_phy_addr` | первый ответивший адрес (3); только диагностика — драйвер всегда работает через сгенерированный `PHY_ADDRESS` |
| `wk_emac_diag_phy_id1/id2` | ID PHY (0x0181 / 0xB8A0) |
| `wk_emac_diag_bcr/bmsr/csr` | регистры 0x00 / 0x01 / 0x11, BMSR бит 2 = link up |
| `wk_emac_diag_pll_hext` | 1 = PLL от HEXT (норма), 0 = от HICK (RC ±1 %, PHY может не захватить 25 МГц — проверить `pllrcs` в `.ATWP`) |

## Типовые проблемы

| симптом | причина / что смотреть |
|---|---|
| `wk_emac_diag_status = -4` | нет 50 МГц REF_CLK: PA8 CLKOUT1 25 МГц, PE15 RESET#, PG15 power-down |
| `phy_mask = 0` | PHY в сбросе/пониженном питании, неверные MDIO/MDC или RMII-пины (см. `../BOARD_ETH_NOTES.md`) |
| пинг не идёт, линк есть | Wi-Fi ПК в 192.168.30.0/24 → `ping -S 192.168.30.244 ...` |
| Modbus RTU молчит | COM-порт AT-Link занят, скорость 115200 8N1, slave id 1 |
