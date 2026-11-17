# AT-START-F437 (AT32F437ZMT7 + DM9162, RMII) — ручные правки поверх AT32 WorkBench

Файл нужен, чтобы помнить, какие строки в сгенерированных файлах были изменены руками
и что нужно повторить, если проект будет перегенерирован в WorkBench.

> Общий статус проекта и следующий этап — в `doc/README.md`, карта пинов — `doc/PINMAP.md`.

## 1. Почему Ethernet не работал

Симптомы: RJ45-светодиоды не горят, сетевой адаптер ПК показывает «Disconnected»,
`wk_emac_init()` падал на сбросе EMAC DMA (бит SWR не сбрасывался).

Причины (все три подтверждены схемой платы `5_Ethernet.schdoc` и официальным
примером `at_start_f437/examples/emac/tcp_server`):

1. **Неверные пины RMII.** WorkBench сгенерировал PB11/PB12/PB13 + PA7/PC4/PC5,
   а на плате AT-START-F437 Ethernet разведён на PG11/PG13/PG14 + PD8/PD9/PD10.
2. **Не управлялись PE15 (PHY RESET#) и PG15 (PHY power-down).** PHY оставался
   в сбросе/пониженном питании, поэтому не отдавал 50 МГц REF_CLK на PA1 и не
   отвечал по MDIO.
3. **25 МГц для PHY.** На плате нет кварца у DM9162 (`CRYSTAL_ON_PHY = 0`), такт
   даёт МК: PA8 = CLKOUT1 (PLL 250 МГц / 5 / 2 = 25 МГц).

## 2. Актуальная карта пинов Ethernet

| сигнал EMAC | пин MCU | альт. функция |
|---|---|---|
| REF_CLK (50 МГц вход) | PA1 | MUX 11 |
| MDIO | PA2 | MUX 11 |
| MDC | PC1 | MUX 11 |
| CRS_DV | PD8 | MUX 11 |
| RXD0 | PD9 | MUX 11 |
| RXD1 | PD10 | MUX 11 |
| TX_EN | PG11 | MUX 11 |
| TXD0 | PG13 | MUX 11 |
| TXD1 | PG14 | MUX 11 |
| PHY RESET# (active low) | PE15 | GPIO output |
| PHY power-down (0 = работа) | PG15 | GPIO output |
| 25 МГц на XI PHY | PA8 | CLKOUT1, MUX 0 |

Modbus RTU работает на **USART1** (PA9/PA10 + DE PA12), его правки не касаются.
**USART3 перенесён с PD8/PD9 на PB10 (TX) / PB11 (RX)**, DE остался на PB14 —
прежние пины USART3 конфликтовали с CRS_DV/RXD0.

## 3. Изменённые файлы

### `project/src/wk_emac.c`
* блок `/* add user code begin 0 */` (безопасно при регенерации):
  * глобал `wk_emac_phy_address` (по умолчанию 0x03) — адрес PHY больше не константа;
  * `wk_emac_phy_clock_config()` — PA8 = CLKOUT1 25 МГц;
  * `wk_emac_phy_hardware_reset()` — тактирует GPIOG, настраивает PE15/PG15 как
    выходы, снимает power-down (PG15 = 0) и выдаёт импульс RESET# (PE15 = 0 → 1);
  * `wk_emac_phy_scan()` — перебор MDIO 0..31, первый ответивший PHY становится
    адресом `PHY_ADDRESS` (страховка от другого strapping);
  * диагностические переменные `wk_emac_diag_*`.
* `/* add user code begin emac_init 1 */` — вызовы clock + hardware reset
  **до** сброса EMAC DMA (иначе SWR не сбрасывается).
* `/* add user code begin emac_phy_init 0 */` — `wk_emac_phy_scan()` перед
  программным сбросом PHY.
* `/* add user code begin emac_phy_init 2 */` — снимок BCR/BMSR/спец. CSR.
* таймаут SWR — статус `-4`; `/* add user code begin emac_init 3 */` — статус `0`.
* ⚠ **сгенерированные строки**: пины RMII заменены на PD8/PD9/PD10, PG11/PG13/PG14.

### `project/inc/wk_emac.h`
* ⚠ `#define PHY_ADDRESS (0x03)` заменён на `extern uint8_t wk_emac_phy_address;`
  `#define PHY_ADDRESS (wk_emac_phy_address)`.
* блок `/* add user code begin exported functions */` — extern-объявления
  `wk_emac_diag_*`.

### `project/src/wk_usart.c`
* ⚠ в `wk_usart3_init()` TX/RX переведены с PD8/PD9 на PB10/PB11 (AF7).
  DE остался PB14.

### `project/src/wk_lwip.c`
* `/* add user code begin link_update 1 */` — живой снимок BMSR в
  `wk_emac_diag_bmsr`.

### `project/src/at32f435_437_wk_config.c`
* ранее (предыдущая сессия): PLL 250 МГц от HEXT, `wk_emac_phy_clock_config()`
  вынесена в user code.

## 4. Диагностика через AT-Link / OpenOCD

Переменные в RAM (адреса зависят от линковки, смотреть `arm-none-eabi-nm`):

| переменная | смысл |
|---|---|
| `wk_emac_diag_status` | -1 старт, -4 таймаут SWR (нет REF_CLK), -2 PHY init не завершён, 1 PHY init ok, 0 `wk_emac_init()` завершён |
| `wk_emac_diag_phy_mask` | бит n = на MDIO адресе n ответил PHY |
| `wk_emac_diag_phy_addr` | найденный адрес PHY |
| `wk_emac_diag_phy_id1/id2` | регистры 0x02/0x03 (DM9162: 0x0181B8A0) |
| `wk_emac_diag_bcr/bmsr/csr` | регистры 0x00 / 0x01 / 0x11 (BMSR бит 2 = link up) |

Пример (PowerShell):

```powershell
$o='C:\AT32IDE\OpenOCD\bin\openocd.exe'; $s='C:\AT32IDE\OpenOCD\share\openocd\scripts'
& $o -s $s -f interface/atlink.cfg -f target/at32f437xM.cfg `
   -c "program {build/Debug/AT32F437ZMT7_WorkBench.elf} verify reset exit"
& $o -s $s -f interface/atlink.cfg -f target/at32f437xM.cfg `
   -c "init" -c "halt" -c "mdw 0x20000088 4" -c "mdw 0x2000bfa8 6" -c "resume" -c "shutdown"
```

Ожидаемо: `status = 0`, `phy_mask = 0x00000008`, `phy_addr = 3`,
`id1/id2 = 0x0181/0xB8A0`, `bmsr` с установленным битом 2 (link up).

## 5. Проверка работоспособности

```powershell
Get-NetAdapter -Name 'Ethernet 2' | Select Status,LinkSpeed   # Up, 100 Mbps
ping -S 192.168.30.244 192.168.30.239                          # 4/4, TTL=255
# Modbus RTU через VCP AT-Link (COM3), slave 1, регистр 0 = 1234
#   01 03 00 00 00 01 84 0A  ->  01 03 02 04 D2 3A D9
```

## 6. Ограничения

* При перегенерации проекта в WorkBench нужно повторить строки, помеченные ⚠.
* MAC форсирован 100 Мбит/полный дуплекс (`auto_nego = OFF`), PHY при этом
  автосогласуется; линк с ПК поднимается на 100FD. Если понадобится
  автосогласование на стороне MAC — включить `EMAC_AUTO_NEGOTIATION_ON`.
* Wi-Fi адаптер ПК находится в той же подсети 192.168.30.0/24, поэтому при
  проверке нужно привязывать источник (`ping -S 192.168.30.244`) или отключать Wi-Fi.
