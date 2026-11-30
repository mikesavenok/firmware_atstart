# Сборка, прошивка, отладка

## Сборка

CMake + Ninja + `arm-none-eabi-gcc` (должен быть в `PATH`), пресеты в
`CMakePresets.json`, результат — `build/Debug/AT32F437ZMT7_WorkBench.elf`.

```powershell
cmake --preset Debug          # конфигурация (один раз)
cmake --build build/Debug     # сборка
```

Размеры (этап «Modbus TCP: до трёх одновременных клиентов»): FLASH 91704 B,
RAM 120440 B (+492 B FLASH / +6392 B RAM к предыдущему этапу — пул задач-слотов
`modbus_tcp0..2` вместо одной задачи, rx/tx буферы на слот, `MEM_SIZE` 8192 →
12288 и пулы LwIP в `lwipopts.h`; крупные изменения были раньше: +12 КБ FLASH —
код LwIP netconn/TCP).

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
смотреть `stModbusTable1`, `stApp.modbus`, `stComPort1`, `stModbusRtuSlave1`, `stModbusTcpSlave1`,
`stAnalogControl`, `stDiscreteControl`, `wk_emac_diag_*`. Счётчики Modbus:
`stComPort1.rx_dropped`, `stComPort1.rx_errors`, `stModbusRtuSlave1.total_requests` /
`broadcast_requests` /
`crc_errors`, `stModbusTcpSlave1.is_started` / `accept_count` /
`client_close_count` / `clients[n].total_requests` / `clients[n].last_recv_err` /
`clients[n].last_write_err`, `stModbusTable1.exception_count`. Если сработала защита стека, МК стоит в
`vApplicationStackOverflowHook()`, виновная задача — в `xStackOverflowTask`.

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
| `wk_eth_link_up_count` | сколько раз `ethernetif_update_config()` поднимал линк (старт + каждый возврат кабеля) |
| `wk_eth_link_down_count` | сколько раз фиксировался обрыв линка (на старте обычно 1 — PHY ещё не поднялся) |
| `wk_eth_emac_restarts` | сколько раз выполнялся `wk_eth_emac_restart()`; должен совпадать с `link_up_count` |
| `wk_eth_restart_last_err` | 0 = последний перезапуск без ошибок (зарезервировано под код ошибки) |

## Типовые проблемы

| симптом | причина / что смотреть |
|---|---|
| `wk_emac_diag_status = -4` | нет 50 МГц REF_CLK: PA8 CLKOUT1 25 МГц, PE15 RESET#, PG15 power-down |
| `phy_mask = 0` | PHY в сбросе/пониженном питании, неверные MDIO/MDC или RMII-пины (см. `../BOARD_ETH_NOTES.md`) |
| пинг не идёт, линк есть | Wi-Fi ПК в 192.168.30.0/24 → `ping -S 192.168.30.244 ...` |
| связи нет после возврата кабеля | смотреть `wk_eth_link_down_count` / `wk_eth_emac_restarts`: `down` растёт, а `restarts` нет — не сработал `ethernetif_update_config()`; растут оба, а ping молчит — проверить `emac_start()`/дескрипторы (`DMA_BMR` нельзя терять, поэтому `emac_dma_software_reset_set()` не используется) |
| Modbus RTU молчит | COM-порт AT-Link занят, скорость 115200 8N1, slave id 1 |
