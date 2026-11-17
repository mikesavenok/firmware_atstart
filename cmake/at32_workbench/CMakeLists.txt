cmake_minimum_required(VERSION 3.22)
# Enable CMake support for ASM and C languages
enable_language(C ASM)
# AT32 WorkBench generated symbols (macros)
set(WK_Defines_Syms
    USE_STDPERIPH_DRIVER
    AT32F437ZMT7
    $<$<CONFIG:Debug>:DEBUG>
)

# AT32 WorkBench generated include paths
set(WK_Include_Dirs
    ${CMAKE_SOURCE_DIR}/project/inc
    ${CMAKE_SOURCE_DIR}/libraries/drivers/inc
    ${CMAKE_SOURCE_DIR}/libraries/cmsis/cm4/core_support
    ${CMAKE_SOURCE_DIR}/libraries/cmsis/cm4/device_support
    ${CMAKE_SOURCE_DIR}/middlewares/freertos/source/include
    ${CMAKE_SOURCE_DIR}/middlewares/freertos/source/portable/memmang
    ${CMAKE_SOURCE_DIR}/middlewares/freertos/source/portable/GCC/ARM_CM4F
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/port
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/apps/ping
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/port/arch
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/include
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/include/lwip
)

# AT32 WorkBench generated application sources
set(WK_Application_Src
    ${CMAKE_SOURCE_DIR}/project/src/main.c
    ${CMAKE_SOURCE_DIR}/project/src/syscalls.c
    ${CMAKE_SOURCE_DIR}/project/src/sysmem.c
    ${CMAKE_SOURCE_DIR}/project/src/at32f435_437_wk_config.c
    ${CMAKE_SOURCE_DIR}/project/src/at32f435_437_int.c
    ${CMAKE_SOURCE_DIR}/project/src/wk_system.c
    ${CMAKE_SOURCE_DIR}/project/src/wk_adc.c
    ${CMAKE_SOURCE_DIR}/project/src/wk_dac.c
    ${CMAKE_SOURCE_DIR}/project/src/wk_gpio.c
    ${CMAKE_SOURCE_DIR}/project/src/wk_i2c.c
    ${CMAKE_SOURCE_DIR}/project/src/wk_usart.c
    ${CMAKE_SOURCE_DIR}/project/src/wk_dma.c
    ${CMAKE_SOURCE_DIR}/project/src/wk_lwip.c
    ${CMAKE_SOURCE_DIR}/project/src/wk_emac.c
    ${CMAKE_SOURCE_DIR}/startup_at32f435_437.s
    ${CMAKE_SOURCE_DIR}/project/src/freertos_app.c
    ${CMAKE_SOURCE_DIR}/project/src/ethernetif.c
    ${CMAKE_SOURCE_DIR}/project/src/sys_arch.c
)

# AT32 Drivers
set(AT32_Drivers_Src
    ${CMAKE_SOURCE_DIR}/libraries/cmsis/cm4/device_support/system_at32f435_437.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_crm.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_tmr.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_ertc.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_gpio.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_i2c.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_usart.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_pwc.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_adc.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_spi.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_dma.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_edma.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_debug.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_flash.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_crc.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_wwdt.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_wdt.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_exint.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_misc.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_scfg.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_usb.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_acc.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_can.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_dac.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_xmc.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_qspi.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_sdio.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_dvp.c
    ${CMAKE_SOURCE_DIR}/libraries/drivers/src/at32f435_437_emac.c
)

# Drivers Middlewares
set(FreeRTOS_Src
    ${CMAKE_SOURCE_DIR}/middlewares/freertos/source/croutine.c
    ${CMAKE_SOURCE_DIR}/middlewares/freertos/source/event_groups.c
    ${CMAKE_SOURCE_DIR}/middlewares/freertos/source/list.c
    ${CMAKE_SOURCE_DIR}/middlewares/freertos/source/queue.c
    ${CMAKE_SOURCE_DIR}/middlewares/freertos/source/tasks.c
    ${CMAKE_SOURCE_DIR}/middlewares/freertos/source/timers.c
    ${CMAKE_SOURCE_DIR}/middlewares/freertos/source/portable/GCC/ARM_CM4F/port.c
    ${CMAKE_SOURCE_DIR}/middlewares/freertos/source/portable/memmang/heap_4.c
    ${CMAKE_SOURCE_DIR}/middlewares/freertos/source/stream_buffer.c
)
set(LWIP_Src
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/auth.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/ccp.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/chap_ms.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/chap-md5.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/chap-new.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/demand.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/eap.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/ecp.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/eui64.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/fsm.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/ipcp.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/ipv6cp.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/lcp.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/magic.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/mppe.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/multilink.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/ppp.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/pppapi.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/pppcrypt.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/pppoe.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/pppol2tp.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/pppos.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/upap.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/utils.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ppp/vj.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/bridgeif.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/bridgeif_fdb.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/ethernet.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/lowpan6.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/lowpan6_ble.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/lowpan6_common.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/slipif.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/netif/zepif.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/api/api_lib.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/api/api_msg.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/api/err.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/api/if_api.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/api/netbuf.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/api/netdb.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/api/netifapi.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/api/sockets.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/api/tcpip.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/altcp.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/altcp_alloc.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/altcp_tcp.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/def.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/dns.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/inet_chksum.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/init.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/ip.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/mem.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/memp.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/netif.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/pbuf.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/raw.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/stats.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/sys.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/tcp.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/tcp_in.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/tcp_out.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/timeouts.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/udp.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/ipv4/autoip.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/ipv4/dhcp.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/ipv4/etharp.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/ipv4/icmp.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/ipv4/igmp.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/ipv4/ip4.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/ipv4/ip4_addr.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/ipv4/ip4_frag.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/ipv6/dhcp6.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/ipv6/ethip6.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/ipv6/icmp6.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/ipv6/inet6.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/ipv6/ip6.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/ipv6/ip6_addr.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/ipv6/ip6_frag.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/ipv6/mld6.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/core/ipv6/nd6.c
    ${CMAKE_SOURCE_DIR}/middlewares/3rd_party/lwip/src/apps/mqtt/mqtt.c
)

# Link directories setup
set(WK_LINK_DIRS

)

# Project static libraries
set(WK_LINK_LIBS
    AT32_Drivers
    FreeRTOS
    LWIP
)

# Interface library for includes and symbols
add_library(at32_workbench INTERFACE)
target_include_directories(at32_workbench INTERFACE ${WK_Include_Dirs})
target_compile_definitions(at32_workbench INTERFACE ${WK_Defines_Syms})

# Create AT32_Drivers static library
add_library(AT32_Drivers OBJECT)
target_sources(AT32_Drivers PRIVATE ${AT32_Drivers_Src})
target_link_libraries(AT32_Drivers PUBLIC at32_workbench)

# Create FreeRTOS static library
add_library(FreeRTOS OBJECT)
target_sources(FreeRTOS PRIVATE ${FreeRTOS_Src})
target_link_libraries(FreeRTOS PUBLIC at32_workbench)

# Create LWIP static library
add_library(LWIP OBJECT)
target_sources(LWIP PRIVATE ${LWIP_Src})
target_link_libraries(LWIP PUBLIC at32_workbench)

# Add AT32 WorkBench generated application sources to the project
target_sources(${CMAKE_PROJECT_NAME} PRIVATE ${WK_Application_Src})

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE ${WK_LINK_DIRS})

# Add libraries to the project
target_link_libraries(${CMAKE_PROJECT_NAME} ${WK_LINK_LIBS})

# Add the map file to the list of files to be removed with 'clean' target
set_target_properties(${CMAKE_PROJECT_NAME} PROPERTIES ADDITIONAL_CLEAN_FILES ${CMAKE_PROJECT_NAME}.map)

# Validate that AT32 WorkBench code is compatible with C standard
if((CMAKE_C_STANDARD EQUAL 90) OR (CMAKE_C_STANDARD EQUAL 99))
    message(ERROR "Generated code requires C11 or higher")
endif()
