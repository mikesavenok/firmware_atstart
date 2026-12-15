# Карта пинов (AT-START-F437)

## Ethernet: EMAC + DM9162, RMII

| сигнал | пин MCU | режим |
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
| PHY RESET# (активный 0) | PE15 | GPIO out (`wk_emac.c`) |
| PHY power-down (0 = работа) | PG15 | GPIO out (`wk_emac.c`) |
| 25 МГц на XI PHY (кварца на плате нет) | PA8 | CLKOUT1, MUX 0 |

PHY: DM9162, MDIO-адрес 0x03 (ID 0x0181B8A0). Адрес — константа `PHY_ADDRESS`
в `wk_emac.h`, генерируется из `.ATWP` («PHY address = 3»).
`wk_emac_phy_scan()` перебирает MDIO 0..31 только для диагностики
(`wk_emac_diag_phy_mask`, `wk_emac_diag_phy_addr`).

CLKOUT1 настраивает сгенерированная `wk_clkout1_init()` (PLL/5/2 = 25 МГц,
вызывается из `main.c`); `wk_emac_phy_clock_config()` дублирует её и добавляет
паузу 50 мс, нужную PHY после подачи такта.

## RS-485 / Modbus RTU (115200, 8N1, DE аппаратный)

| порт | TX | RX | DE | DMA RX/TX | проверен |
|---|---|---|---|---|---|
| USART1 | PA9 | PA10 | PA12 | DMA1_CH2 / CH3 (FDT3) | да, slave 1 |
| USART2 | PD5 | PD6 | PD4 | DMA1_CH4 / CH5 | нет |
| USART3 | PB10 | PB11 | PB14 | DMA1_CH6 / CH7 | нет |

Пины заданы в `.ATWP` — ручных правок в `wk_gpio.c` / `wk_usart.c` нет.

## Аналоговые и дискретные

| назначение | пины | примечание |
|---|---|---|
| ADC1 (6 каналов, DMA1_CH1 circular) | PA3 (IN3), PA6 (IN6), PB0 (IN8), PB1 (IN9), PC0 (IN10), PC2 (IN12) | 12 бит, 0..4095, порядок = `ADC_CHANNELS_COUNT` (6) |
| DAC ch1 | PA4 | используется (`analog_control`) |
| DAC ch2 | PA5 | сконфигурирован, не используется |
| DI (8 входов, **pull-down**) | PE7..PE14 | DI1..DI8 = PE7..PE14 → биты 0..7 регистра 0; прямая логика: 0 в покое, 1 при срабатывании |
| DO (8 выходов) | PD12 (DO1), PG2..PG8 (DO2..DO8) | биты 0..7 регистра 7; **PG15 не трогать** (PHY power down) |
| Светодиоды | PD13 (LED1), PD14 (LED2), PD15 (LED3) | на плате AT-START-F437 это LED2/LED3/LED4 |
| Кнопка | PA0 | 1 = нажата, включает LED1 (PD13) |
| I2C1 | PB6 (SCL), PB7 (SDA) | 100 кГц |

Тактирование: HEXT 8 МГц → PLL 250 МГц; источник PLL задаётся в GUI WorkBench
(`.ATWP`, `pllrcs`: 0 = HEXT), после генерации проверять `CRM_PLL_SOURCE_HEXT`
в `wk_system_clock_config()`; CLKOUT1 = PLL/5/2 = 25 МГц для PHY.
