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
| PHY RESET# (активный 0) | PE15 | GPIO out |
| PHY power-down (0 = работа) | PG15 | GPIO out |
| 25 МГц на XI PHY (кварца на плате нет) | PA8 | CLKOUT1, MUX 0 |

PHY: DM9162, MDIO-адрес 0x03 (ID 0x0181B8A0), определяется сканом 0..31 в
`wk_emac_phy_scan()`.

## RS-485 / Modbus RTU (115200, 8N1, DE аппаратный)

| порт | TX | RX | DE | DMA RX/TX | проверен |
|---|---|---|---|---|---|
| USART1 | PA9 | PA10 | PA12 | DMA1_CH2 / CH3 (FDT3) | да, slave 1 |
| USART2 | PD5 | PD6 | PD4 | DMA1_CH4 / CH5 | нет |
| USART3 | PB10 | PB11 | PB14 | DMA1_CH6 / CH7 | нет |

USART3 раньше был на PD8/PD9 — эти пины отданы EMAC (CRS_DV/RXD0).

## Аналоговые и дискретные

| назначение | пины | примечание |
|---|---|---|
| ADC1 (4 канала, DMA1_CH1 circular) | PA3 (IN3), PA6 (IN6), PB0 (IN8), PB1 (IN9) | 12 бит, 0..4095 |
| DAC ch1 | PA4 | используется (`analog_control`) |
| DAC ch2 | PA5 | сконфигурирован, не используется |
| DI (8 входов, pull-up) | PE8..PE15 | биты 0..7 регистра 0 (пока не связаны) |
| DO (4 выхода) | PD12..PD15 | PD13 = LED2 на плате |
| Кнопка | PA0 | 1 = нажата, дублируется на PD13 |
| I2C1 | PB6 (SCL), PB7 (SDA) | 100 кГц |

Тактирование: HEXT 8 МГц → PLL 250 МГц; CLKOUT1 = PLL/5/2 = 25 МГц для PHY.
