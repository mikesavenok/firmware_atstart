/* add user code begin Header */
/**
  **************************************************************************
  * @file     wk_emac.c
  * @brief    work bench config program
  **************************************************************************
  * Copyright (c) 2025, Artery Technology, All rights reserved.
  *
  * The software Board Support Package (BSP) that is made available to
  * download from Artery official website is the copyrighted work of Artery.
  * Artery authorizes customers to use, copy, and distribute the BSP
  * software and its related documentation for the purpose of design and
  * development in conjunction with Artery microcontrollers. Use of the
  * software is governed by this copyright notice and the following disclaimer.
  *
  * THIS SOFTWARE IS PROVIDED ON "AS IS" BASIS WITHOUT WARRANTIES,
  * GUARANTEES OR REPRESENTATIONS OF ANY KIND. ARTERY EXPRESSLY DISCLAIMS,
  * TO THE FULLEST EXTENT PERMITTED BY LAW, ALL EXPRESS, IMPLIED OR
  * STATUTORY OR OTHER WARRANTIES, GUARANTEES OR REPRESENTATIONS,
  * INCLUDING BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY,
  * FITNESS FOR A PARTICULAR PURPOSE, OR NON-INFRINGEMENT.
  *
  **************************************************************************
  */
/* add user code end Header */

/* Includes ------------------------------------------------------------------*/
#include "wk_emac.h"

/* add user code begin 0 */
#include "wk_system.h"

/* dm9162 glue on the at-start-f437 board (schematic sheet "ethernet"):
     pa8   -> clkout1 25 mhz -> phy xi        (phy has no crystal of its own)
     pa1   <- ref_clk 50 mhz  <- phy          (phy multiplies 25 mhz by 2)
     pg11  -> tx_en,  pg13 -> txd0,  pg14 -> txd1
     pd8   <- crs_dv, pd9  <- rxd0,  pd10 <- rxd1
     pc1   -> mdc,    pa2 <-> mdio
     pe15  -> phy reset# (active low)
     pg15  -> phy power down (low = normal operation)
   without the reset release / power down deassertion and without the 25 mhz
   clock the phy never answers on mdio and the rj45 leds stay dark. */

#define WK_PHY_ID1_REG             (0x02)   /*!< phy identifier 1 register */
#define WK_PHY_ID2_REG             (0x03)   /*!< phy identifier 2 register */

#define WK_EMAC_PHY_RESET_PORT     GPIOE
#define WK_EMAC_PHY_RESET_PIN      GPIO_PINS_15
#define WK_EMAC_PHY_PWDN_PORT      GPIOG
#define WK_EMAC_PHY_PWDN_PIN       GPIO_PINS_15

/* the mdio address of the phy is not a variable any more: workbench generates
   "#define PHY_ADDRESS (3)" in wk_emac.h (schematic: dm9162 address = 0x03), so
   a regenerated project keeps working without touching the generated header.
   the mdio scan below only records which addresses answered (diagnostics). */

/* diagnostics snapshot, readable from a debugger / openocd:
     status  : -1 = not started, -4 = emac dma software reset timeout (no
               50 mhz ref_clk), -2 = phy init entered but not finished,
               1 = phy init ok, 0 = wk_emac_init() completed
     phy_mask: bit n set -> a phy answered on mdio address n
     phy_addr/id1/id2, bcr/bmsr/csr: register snapshot of the found phy */
volatile int32_t  wk_emac_diag_status   = -1;
volatile uint32_t wk_emac_diag_phy_mask = 0;
volatile uint8_t  wk_emac_diag_phy_addr = 0xFF;
volatile uint16_t wk_emac_diag_phy_id1  = 0;
volatile uint16_t wk_emac_diag_phy_id2  = 0;
volatile uint16_t wk_emac_diag_bcr      = 0;
volatile uint16_t wk_emac_diag_bmsr     = 0;
volatile uint16_t wk_emac_diag_csr      = 0;
/* 1 = pll is fed by hext (crystal, what the phy needs), 0 = pll is fed by
   hick (internal rc, the dm9162 cannot lock on it), 0xff = not checked yet */
volatile uint8_t  wk_emac_diag_pll_hext = 0xFF;

/* the dm9162 phy of the at-start-f437 board is used without its own crystal
   (CRYSTAL_ON_PHY = 0), so the 25 mhz reference clock has to be delivered by
   the mcu:
     pll (250 mhz) -> clkout1 div1 (5) -> div2 (2) = 25 mhz on pa8,
     the phy multiplies it to the 50 mhz rmii ref_clk returned on pa1.
   when this clock is missing the emac dma software reset (swr bit) never
   clears itself and the emac init hangs forever. */
static void wk_emac_phy_clock_config(void)
{
  gpio_init_type gpio_init_struct;

  /* clkout1 is multiplexed on pa8, be sure the gpioa clock is on */
  crm_periph_clock_enable(CRM_GPIOA_PERIPH_CLOCK, TRUE);

  /* configure pa8 as clkout1 (alternate function 0), push-pull output */
  gpio_default_para_init(&gpio_init_struct);
  gpio_init_struct.gpio_pins = GPIO_PINS_8;
  gpio_init_struct.gpio_mode = GPIO_MODE_MUX;
  gpio_init_struct.gpio_out_type = GPIO_OUTPUT_PUSH_PULL;
  gpio_init_struct.gpio_pull = GPIO_PULL_NONE;
  gpio_init_struct.gpio_drive_strength = GPIO_DRIVE_STRENGTH_STRONGER;
  gpio_init(GPIOA, &gpio_init_struct);
  gpio_pin_mux_config(GPIOA, GPIO_PINS_SOURCE8, GPIO_MUX_0);

  /* clkout1 = pll / div1 / div2 = 250 mhz / 5 / 2 = 25 mhz */
  crm_clock_out1_set(CRM_CLKOUT1_PLL);
  crm_clkout_div_set(CRM_CLKOUT_INDEX_1, CRM_CLKOUT_DIV1_5, CRM_CLKOUT_DIV2_2);

  /* the dm9162 multiplies the 25 mhz reference clock up for its own pll: an rc
     based pll (hick) is off by about 1% and the phy will not lock on it, so
     remember for the debugger which source feeds the pll */
  wk_emac_diag_pll_hext = (CRM->pllcfg_bit.pllrcs == CRM_PLL_SOURCE_HEXT) ? 1 : 0;

  /* give the phy internal pll time to lock on the new reference clock */
  wk_delay_ms(50);
}

/* release the phy from power down and issue a hardware reset pulse */
static void wk_emac_phy_hardware_reset(void)
{
  gpio_init_type gpio_init_struct;

  /* gpioe is enabled by wk_periph_clock_config(), gpiog is not -> enable it */
  crm_periph_clock_enable(CRM_GPIOE_PERIPH_CLOCK, TRUE);
  crm_periph_clock_enable(CRM_GPIOG_PERIPH_CLOCK, TRUE);

  gpio_default_para_init(&gpio_init_struct);
  gpio_init_struct.gpio_drive_strength = GPIO_DRIVE_STRENGTH_STRONGER;
  gpio_init_struct.gpio_out_type = GPIO_OUTPUT_PUSH_PULL;
  gpio_init_struct.gpio_mode = GPIO_MODE_OUTPUT;
  gpio_init_struct.gpio_pins = WK_EMAC_PHY_RESET_PIN;
  gpio_init_struct.gpio_pull = GPIO_PULL_NONE;
  gpio_init(WK_EMAC_PHY_RESET_PORT, &gpio_init_struct);

  gpio_init_struct.gpio_pins = WK_EMAC_PHY_PWDN_PIN;
  gpio_init(WK_EMAC_PHY_PWDN_PORT, &gpio_init_struct);

  /* pg15 low = power down deasserted (normal operation) */
  gpio_bits_reset(WK_EMAC_PHY_PWDN_PORT, WK_EMAC_PHY_PWDN_PIN);

  /* pe15 = phy reset#, active low: pulse it and let the phy boot */
  gpio_bits_reset(WK_EMAC_PHY_RESET_PORT, WK_EMAC_PHY_RESET_PIN);
  wk_delay_ms(2);
  gpio_bits_set(WK_EMAC_PHY_RESET_PORT, WK_EMAC_PHY_RESET_PIN);
  wk_delay_ms(10);
}

/* probe mdio addresses 0..31 and keep the first one that returns a plausible
   phy identifier; the result replaces the default PHY_ADDRESS (0x03) */
static void wk_emac_phy_scan(void)
{
  uint8_t addr;
  uint16_t id1, id2;

  wk_emac_diag_phy_mask = 0;

  for(addr = 0; addr < 32; addr++)
  {
    id1 = 0;
    id2 = 0;

    if(emac_phy_register_read(addr, WK_PHY_ID1_REG, &id1) != SUCCESS)
    {
      continue;
    }
    if(emac_phy_register_read(addr, WK_PHY_ID2_REG, &id2) != SUCCESS)
    {
      continue;
    }
    /* an empty mdio bus reads back all ones, a shorted one all zeros */
    if((id1 == 0x0000) || (id1 == 0xFFFF))
    {
      continue;
    }

    wk_emac_diag_phy_mask |= (uint32_t)1 << addr;

    /* keep the first responder, remember its id for the report; the address is
       informational only, the driver keeps using the generated PHY_ADDRESS */
    if(wk_emac_diag_phy_addr == 0xFF)
    {
      wk_emac_diag_phy_addr = addr;
      wk_emac_diag_phy_id1 = id1;
      wk_emac_diag_phy_id2 = id2;
    }
  }
}
/* mux the rmii reference clock input (pa1) and select rmii mode. the generated
   init repeats this a few lines later, but the emac dma software reset needs the
   50 mhz ref_clk already running, so the pin has to be ready before it. */
static void wk_emac_rmii_ref_clk_config(void)
{
  gpio_init_type gpio_init_struct;

  crm_periph_clock_enable(CRM_GPIOA_PERIPH_CLOCK, TRUE);

  /* rmii has to be selected before the mac samples the ref_clk pin */
  scfg_emac_interface_set(SCFG_EMAC_SELECT_RMII);

  gpio_default_para_init(&gpio_init_struct);
  gpio_init_struct.gpio_pins = GPIO_PINS_1;
  gpio_init_struct.gpio_mode = GPIO_MODE_MUX;
  gpio_init_struct.gpio_out_type = GPIO_OUTPUT_PUSH_PULL;
  gpio_init_struct.gpio_pull = GPIO_PULL_NONE;
  gpio_init_struct.gpio_drive_strength = GPIO_DRIVE_STRENGTH_MODERATE;
  gpio_init(GPIOA, &gpio_init_struct);
  gpio_pin_mux_config(GPIOA, GPIO_PINS_SOURCE1, GPIO_MUX_11);
}

/* bounded copy of the generated pair
     emac_dma_software_reset_set();
     while(emac_dma_software_reset_get() == SET);
   the swr bit is cleared by the emac only when the rmii ref_clk runs, so a
   timeout here means: no 25 mhz clkout1 on pa8, phy held in reset/power down or
   phy not soldered. report it instead of hanging the startup, and run it before
   the generated wait so that the generated line is always entered with a
   cleared swr bit (that keeps the generated file free of manual patches). */
static error_status wk_emac_dma_reset_guarded(void)
{
  uint32_t dma_reset_timeout = PHY_TIMEOUT;

  emac_dma_software_reset_set();

  while((emac_dma_software_reset_get() == SET) && (dma_reset_timeout > 0))
  {
    dma_reset_timeout--;
  }

  if(dma_reset_timeout == 0)
  {
    return ERROR;
  }

  return SUCCESS;
}

/* add user code end 0 */

uint8_t macaddr[6];
emac_control_config_type mac_control_para;

/**
  * @brief  init emac phy function.
  * @param  emac_auto_negotiation_type
  * @param  emac_duplex_type
  * @param  emac_speed_type
  * @retval   error_status
  */
error_status wk_emac_phy_init(emac_auto_negotiation_type nego, emac_duplex_type mode, emac_speed_type speed)
{
  /* add user code begin emac_phy_init 0 */
  /* the mdio pin is already multiplexed here: find the phy before the reset
     below so that a wrong strapping address cannot hide the phy */
  wk_emac_diag_status = -2;
  wk_emac_phy_scan();

  /* add user code end emac_phy_init 0 */
  
  uint32_t delay, timeout;
  uint16_t data = 0;
  
  /* add user code begin emac_phy_init 1 */

  /* add user code end emac_phy_init 1*/
  
  /*PHY Config*/
  if(emac_phy_register_write(PHY_ADDRESS, PHY_CONTROL_REG, PHY_RESET_BIT) == ERROR)  //PHY_ADDRESS, PHY_CONTROL_REG, PHY_RESET_BIT
  {
    return ERROR;
  }
  
  for(delay = 0; delay < 0x000FFFFF; delay++);

  do
  {
    timeout++;
    if(emac_phy_register_read(PHY_ADDRESS, PHY_CONTROL_REG, &data) == ERROR)
    {
      return ERROR;
    }
  } while((data & PHY_RESET_BIT) && (timeout < PHY_TIMEOUT));

  for(delay = 0; delay < 0x00FFFFF; delay++);
  
  if(timeout == PHY_TIMEOUT)
  {
    return ERROR;
  }

  /* add user code begin emac_phy_init 2 */
  {
    uint16_t reg_value = 0;

    /* snapshot of the phy after the soft reset, for the debugger */
    if(emac_phy_register_read(PHY_ADDRESS, PHY_CONTROL_REG, &reg_value) == SUCCESS)
    {
      wk_emac_diag_bcr = reg_value;
    }
    if(emac_phy_register_read(PHY_ADDRESS, PHY_STATUS_REG, &reg_value) == SUCCESS)
    {
      wk_emac_diag_bmsr = reg_value;
    }
    if(emac_phy_register_read(PHY_ADDRESS, PHY_SPECIFIED_CS_REG, &reg_value) == SUCCESS)
    {
      wk_emac_diag_csr = reg_value;
    }
  }

  wk_emac_diag_status = 1;

  /* add user code end emac_phy_init 2 */
  
  return SUCCESS;
}

/**
  * @brief  emac phy speed config.
  * @param  emac_auto_negotiation_type
  * @param  emac_duplex_type
  * @param  emac_speed_type
  * @retval error_status
  */
error_status wk_emac_speed_config(emac_auto_negotiation_type nego, emac_duplex_type mode, emac_speed_type speed)
{
  /* add user code begin emac_speed_config 0 */

  /* add user code end emac_speed_config 0 */
  
  uint32_t timeout;
  uint16_t data = 0;
  
  /* add user code begin emac_speed_config 1 */

  /* add user code end emac_speed_config 1*/

  if(nego == EMAC_AUTO_NEGOTIATION_ON)
  {
    do
    {
      timeout++;
      if(emac_phy_register_read(PHY_ADDRESS, PHY_STATUS_REG, &data) == ERROR)
      {
        return ERROR;
      }
    } while(!(data & PHY_LINKED_STATUS_BIT) && (timeout < PHY_TIMEOUT));

    if(timeout == PHY_TIMEOUT)
    {
      return ERROR;
    }

    timeout = 0;

    if(emac_phy_register_write(PHY_ADDRESS, PHY_CONTROL_REG, PHY_AUTO_NEGOTIATION_BIT) == ERROR)
    {
      return ERROR;
    }
    
    do
    {
      timeout++;
      if(emac_phy_register_read(PHY_ADDRESS, PHY_STATUS_REG, &data) == ERROR)
      {
        return ERROR;
      }
    } while(!(data & PHY_NEGO_COMPLETE_BIT) && (timeout < PHY_TIMEOUT));

    if(timeout == PHY_TIMEOUT)
    {
      return ERROR;
    }

    if(emac_phy_register_read(PHY_ADDRESS, PHY_SPECIFIED_CS_REG, &data) == ERROR)
    {
      return ERROR;
    }

    if(data & PHY_FULL_DUPLEX_100MBPS_BIT)
    {
      emac_fast_speed_set(EMAC_SPEED_100MBPS);
      emac_duplex_mode_set(EMAC_FULL_DUPLEX);
    }
    else if(data & PHY_HALF_DUPLEX_100MBPS_BIT)
    {
      emac_fast_speed_set(EMAC_SPEED_100MBPS);
      emac_duplex_mode_set(EMAC_HALF_DUPLEX);
    }
    else if(data & PHY_FULL_DUPLEX_10MBPS_BIT)
    {
      emac_fast_speed_set(EMAC_SPEED_10MBPS);
      emac_duplex_mode_set(EMAC_FULL_DUPLEX);
    }
    else if(data & PHY_HALF_DUPLEX_10MBPS_BIT)
    {
      emac_fast_speed_set(EMAC_SPEED_10MBPS);
      emac_duplex_mode_set(EMAC_HALF_DUPLEX);
    }
  }
  else
  {
    if(emac_phy_register_write(PHY_ADDRESS, PHY_CONTROL_REG, (uint16_t)((mode << 8) | (speed << 13))) == ERROR)
    {
      return ERROR;
    }
    if(speed == EMAC_SPEED_100MBPS)
    {
      emac_fast_speed_set(EMAC_SPEED_100MBPS);
    }
    else
    {
      emac_fast_speed_set(EMAC_SPEED_10MBPS);
    }
    if(mode == EMAC_FULL_DUPLEX)
    {
      emac_duplex_mode_set(EMAC_FULL_DUPLEX);
    }
    else
    {
      emac_duplex_mode_set(EMAC_HALF_DUPLEX);
    }
  }
  
  /* add user code begin emac_speed_config 2 */

  /* add user code end emac_speed_config 2 */
  
  return SUCCESS;
}

/**
  * @brief  init emac function.
  * @param  none
  * @retval   error_status
  */
error_status wk_emac_init(void)
{
  /* add user code begin emac_init 0 */

  /* add user code end emac_init 0 */

  gpio_init_type gpio_init_struct;
  emac_dma_config_type dma_control_para;

  /* add user code begin emac_init 1 */
  /* the phy must already be clocked and out of reset before the emac dma
     software reset below, otherwise the swr bit never clears */
  wk_emac_phy_clock_config();
  wk_emac_phy_hardware_reset();

  /* everything of the emac init that could hang is handled here, before the
     generated lines run: mux pa1, run one bounded dma software reset and leave
     with an error if the 50 mhz ref_clk is not alive. on success the swr bit is
     already cleared, so the unconditional generated wait further down returns
     immediately and the generated file needs no manual patch at all. */
  wk_emac_rmii_ref_clk_config();
  if(wk_emac_dma_reset_guarded() != SUCCESS)
  {
    /* dma reset never completed: no 50 mhz ref_clk from the phy (check
       pa8 = 25 mhz clkout1, pe15 reset#, pg15 power down and the phy
       soldering), abort init instead of hanging in the generated loop */
    wk_emac_diag_status = -4;
    return ERROR;
  }

  /* add user code end emac_init 1*/

  /* configure the MDC pin */
  gpio_pin_mux_config(GPIOC, GPIO_PINS_SOURCE1, GPIO_MUX_11);
  gpio_init_struct.gpio_drive_strength = GPIO_DRIVE_STRENGTH_MODERATE;
  gpio_init_struct.gpio_out_type = GPIO_OUTPUT_PUSH_PULL;
  gpio_init_struct.gpio_mode = GPIO_MODE_MUX;
  gpio_init_struct.gpio_pins = GPIO_PINS_1;
  gpio_init_struct.gpio_pull = GPIO_PULL_NONE;
  gpio_init(GPIOC, &gpio_init_struct);

  /* configure the RMII_REF_CLK pin */
  gpio_pin_mux_config(GPIOA, GPIO_PINS_SOURCE1, GPIO_MUX_11);
  gpio_init_struct.gpio_drive_strength = GPIO_DRIVE_STRENGTH_MODERATE;
  gpio_init_struct.gpio_out_type = GPIO_OUTPUT_PUSH_PULL;
  gpio_init_struct.gpio_mode = GPIO_MODE_MUX;
  gpio_init_struct.gpio_pins = GPIO_PINS_1;
  gpio_init_struct.gpio_pull = GPIO_PULL_NONE;
  gpio_init(GPIOA, &gpio_init_struct);

  /* configure the MDIO pin */
  gpio_pin_mux_config(GPIOA, GPIO_PINS_SOURCE2, GPIO_MUX_11);
  gpio_init_struct.gpio_drive_strength = GPIO_DRIVE_STRENGTH_MODERATE;
  gpio_init_struct.gpio_out_type = GPIO_OUTPUT_PUSH_PULL;
  gpio_init_struct.gpio_mode = GPIO_MODE_MUX;
  gpio_init_struct.gpio_pins = GPIO_PINS_2;
  gpio_init_struct.gpio_pull = GPIO_PULL_NONE;
  gpio_init(GPIOA, &gpio_init_struct);

  /* configure the RMII_CRS_DV pin */
  gpio_pin_mux_config(GPIOD, GPIO_PINS_SOURCE8, GPIO_MUX_11);
  gpio_init_struct.gpio_drive_strength = GPIO_DRIVE_STRENGTH_MODERATE;
  gpio_init_struct.gpio_out_type = GPIO_OUTPUT_PUSH_PULL;
  gpio_init_struct.gpio_mode = GPIO_MODE_MUX;
  gpio_init_struct.gpio_pins = GPIO_PINS_8;
  gpio_init_struct.gpio_pull = GPIO_PULL_NONE;
  gpio_init(GPIOD, &gpio_init_struct);

  /* configure the RMII_RXD0 pin */
  gpio_pin_mux_config(GPIOD, GPIO_PINS_SOURCE9, GPIO_MUX_11);
  gpio_init_struct.gpio_drive_strength = GPIO_DRIVE_STRENGTH_MODERATE;
  gpio_init_struct.gpio_out_type = GPIO_OUTPUT_PUSH_PULL;
  gpio_init_struct.gpio_mode = GPIO_MODE_MUX;
  gpio_init_struct.gpio_pins = GPIO_PINS_9;
  gpio_init_struct.gpio_pull = GPIO_PULL_NONE;
  gpio_init(GPIOD, &gpio_init_struct);

  /* configure the RMII_RXD1 pin */
  gpio_pin_mux_config(GPIOD, GPIO_PINS_SOURCE10, GPIO_MUX_11);
  gpio_init_struct.gpio_drive_strength = GPIO_DRIVE_STRENGTH_MODERATE;
  gpio_init_struct.gpio_out_type = GPIO_OUTPUT_PUSH_PULL;
  gpio_init_struct.gpio_mode = GPIO_MODE_MUX;
  gpio_init_struct.gpio_pins = GPIO_PINS_10;
  gpio_init_struct.gpio_pull = GPIO_PULL_NONE;
  gpio_init(GPIOD, &gpio_init_struct);

  /* configure the RMII_TX_EN pin */
  gpio_pin_mux_config(GPIOG, GPIO_PINS_SOURCE11, GPIO_MUX_11);
  gpio_init_struct.gpio_drive_strength = GPIO_DRIVE_STRENGTH_MODERATE;
  gpio_init_struct.gpio_out_type = GPIO_OUTPUT_PUSH_PULL;
  gpio_init_struct.gpio_mode = GPIO_MODE_MUX;
  gpio_init_struct.gpio_pins = GPIO_PINS_11;
  gpio_init_struct.gpio_pull = GPIO_PULL_NONE;
  gpio_init(GPIOG, &gpio_init_struct);

  /* configure the RMII_TXD0 pin */
  gpio_pin_mux_config(GPIOG, GPIO_PINS_SOURCE13, GPIO_MUX_11);
  gpio_init_struct.gpio_drive_strength = GPIO_DRIVE_STRENGTH_MODERATE;
  gpio_init_struct.gpio_out_type = GPIO_OUTPUT_PUSH_PULL;
  gpio_init_struct.gpio_mode = GPIO_MODE_MUX;
  gpio_init_struct.gpio_pins = GPIO_PINS_13;
  gpio_init_struct.gpio_pull = GPIO_PULL_NONE;
  gpio_init(GPIOG, &gpio_init_struct);

  /* configure the RMII_TXD1 pin */
  gpio_pin_mux_config(GPIOG, GPIO_PINS_SOURCE14, GPIO_MUX_11);
  gpio_init_struct.gpio_drive_strength = GPIO_DRIVE_STRENGTH_MODERATE;
  gpio_init_struct.gpio_out_type = GPIO_OUTPUT_PUSH_PULL;
  gpio_init_struct.gpio_mode = GPIO_MODE_MUX;
  gpio_init_struct.gpio_pins = GPIO_PINS_14;
  gpio_init_struct.gpio_pull = GPIO_PULL_NONE;
  gpio_init(GPIOG, &gpio_init_struct);

  /* config RMII */
  scfg_emac_interface_set(SCFG_EMAC_SELECT_RMII);

  /* software reset emac dma */
  emac_dma_software_reset_set();

  while(emac_dma_software_reset_get() == SET);

  emac_clock_range_set();

  emac_control_para_init(&mac_control_para);
  mac_control_para.auto_nego = EMAC_AUTO_NEGOTIATION_ON;
  mac_control_para.duplex_mode = EMAC_FULL_DUPLEX;
  mac_control_para.fast_ethernet_speed = EMAC_SPEED_100MBPS;
  mac_control_para.ipv4_checksum_offload = TRUE;

  emac_control_config(&mac_control_para);

  /*phy init*/
  if(wk_emac_phy_init(mac_control_para.auto_nego, 
                      mac_control_para.duplex_mode, 
                      mac_control_para.fast_ethernet_speed) != SUCCESS)
  {
    return ERROR;
  }

  emac_dma_para_init(&dma_control_para);

  dma_control_para.rsf_enable = TRUE;
  dma_control_para.tsf_enable = TRUE;
  dma_control_para.osf_enable = TRUE;
  dma_control_para.aab_enable = TRUE;
  dma_control_para.usp_enable = TRUE;
  dma_control_para.fb_enable = TRUE;
  dma_control_para.flush_rx_disable = TRUE;
  dma_control_para.rx_dma_pal = EMAC_DMA_PBL_32;
  dma_control_para.tx_dma_pal = EMAC_DMA_PBL_32;
  dma_control_para.priority_ratio = EMAC_DMA_2_RX_1_TX;

  emac_dma_config(&dma_control_para);

  macaddr[0] = 0x00;
  macaddr[1] = 0x00;
  macaddr[2] = 0x44;
  macaddr[3] = 0x45;
  macaddr[4] = 0x56;
  macaddr[5] = 0x01;
  emac_local_address_set(macaddr);
  
  /* add user code begin emac_init 2 */

  /* add user code end emac_init 2 */

  /* enable the emac receive interrupt interrupt */
  emac_dma_interrupt_enable(EMAC_DMA_INTERRUPT_RX, TRUE);

  /* enable the emac normal interrupt summary interrupt */
  emac_dma_interrupt_enable(EMAC_DMA_INTERRUPT_NORMAL_SUMMARY, TRUE);

  /* add user code begin emac_init 3 */
  /* everything up to here succeeded */
  wk_emac_diag_status = 0;

  /* add user code end emac_init 3 */

  return SUCCESS;
}

/* add user code begin 1 */

/* add user code end 1 */
