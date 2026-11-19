/* add user code begin Header */
/**
  **************************************************************************
  * @file     lwipopts.h
  * @brief    This file overrides LwIP stack default configuration
  *                      done in opt.h file.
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

/* Define to prevent recursive inclusion --------------------------------------*/
#ifndef __LWIPOPTS__H__
#define __LWIPOPTS__H__

/*-----------------------------------------------------------------------------*/
/* Current version of LwIP supported by Work Bench: 2.1.2 */
/*-----------------------------------------------------------------------------*/

/* add user code begin 0 */

/* add user code end 0 */

#ifdef __cplusplus
 extern "C" {
#endif

/* Parameters (not defined in opt.h) ---------------------*/
/* Parameters set in AT32 Work Bench -*/
/*----- WITH_RTOS enabled (Since FREERTOS is set) -----*/
#define WITH_RTOS                       1
/*----- CHECKSUM_BY_HARDWARE enabled -----*/
#define CHECKSUM_BY_HARDWARE            1

#define LWIP_PROVIDE_ERRNO

#define LWIP_NOASSERT

/*-----------------------------------------------------------------------------*/
/* LwIP Stack Parameters (modified compared to initialization value in opt.h) -*/
/* Parameters set in AT32 Work Bench -*/

/*----- Default value in opt.h for MEM_ALIGNMENT: 1 -----*/
#define MEM_ALIGNMENT                   4
/*----- Default value in opt.h for MEMP_NUM_SYS_TIMEOUT: (LWIP_TCP + IP_REASSEMBLY + LWIP_ARP + (2*LWIP_DHCP) + LWIP_AUTOIP + LWIP_IGMP + LWIP_DNS + PPP_NUM_TIMEOUTS + (LWIP_IPV6 * (1 + LWIP_IPV6_REASS + LWIP_IPV6_MLD))) -----*/
#define MEMP_NUM_SYS_TIMEOUT            5
/*----- Default value for LWIP_SUPPORT_CUSTOM_PBUF: 1 -----*/
#define LWIP_SUPPORT_CUSTOM_PBUF        1
/*----- Default value in opt.h for LWIP_RAW: 1 -----*/
#define LWIP_RAW                        0
/*----- Default value in opt.h for DNS_DOES_NAME_CHECK: 0 -----*/
#define DNS_DOES_NAME_CHECK             1
/*----- Default value in opt.h for LWIP_NETIF_LINK_CALLBACK: 0 -----*/
#define LWIP_NETIF_LINK_CALLBACK        1
/*----- Default value in opt.h for TCPIP_THREAD_STACKSIZE: 0 -----*/
#define TCPIP_THREAD_STACKSIZE          1024
/*----- Default value in opt.h for TCPIP_THREAD_PRIO: 1 -----*/
#define TCPIP_THREAD_PRIO               3
/*----- Default value in opt.h for TCPIP_MBOX_SIZE: 0 -----*/
#define TCPIP_MBOX_SIZE                 6
/*----- Default value in opt.h for SLIPIF_THREAD_STACKSIZE: 0 -----*/
#define SLIPIF_THREAD_STACKSIZE         1024
/*----- Default value in opt.h for SLIPIF_THREAD_PRIO: 1 -----*/
#define SLIPIF_THREAD_PRIO              3
/*----- Default value in opt.h for DEFAULT_THREAD_STACKSIZE: 0 -----*/
#define DEFAULT_THREAD_STACKSIZE        1024
/*----- Default value in opt.h for DEFAULT_THREAD_PRIO: 1 -----*/
#define DEFAULT_THREAD_PRIO             3
/*----- Default value in opt.h for DEFAULT_UDP_RECVMBOX_SIZE: 0 -----*/
#define DEFAULT_UDP_RECVMBOX_SIZE       6
/*----- Default value in opt.h for DEFAULT_TCP_RECVMBOX_SIZE: 0 -----*/
#define DEFAULT_TCP_RECVMBOX_SIZE       6
/*----- Default value in opt.h for DEFAULT_ACCEPTMBOX_SIZE: 0 -----*/
#define DEFAULT_ACCEPTMBOX_SIZE         6
/*----- Default value in opt.h for RECV_BUFSIZE_DEFAULT: INT_MAX -----*/
#define RECV_BUFSIZE_DEFAULT            2000000000
/*----- Default value in ppp_opts.h for VJ_SUPPORT: 1 -----*/
#define VJ_SUPPORT                      0
/*----- Default value in ppp_opts.h for EAP_DEFTIMEOUT: 6 -----*/
#define EAP_DEFTIMEOUT                  0
/*----- Default value in ppp_opts.h for EAP_DEFTRANSMITS: 10 -----*/
#define EAP_DEFTRANSMITS                0
/*----- Default value in ppp_opts.h for PPPOL2TP_DEFMRU: 1450 -----*/
#define PPPOL2TP_DEFMRU                 0
/*----- Default value in snmp_opts.h for LWIP_SNMP: 1 -----*/
#define LWIP_SNMP                       0
/*----- Default value in snmp_opts.h for LWIP_SNMP_CONFIGURE_VERSIONS: 1 -----*/
#define LWIP_SNMP_CONFIGURE_VERSIONS    0
/*----- Default value in opt.h for LWIP_STATS: 1 -----*/
#define LWIP_STATS                      0

/*-----------------------------------------------------------------------------*/

/* add user code begin 1 */
#define LWIP_TIMEVAL_PRIVATE            0
/* TCP-соединению нужна память под буфер отправки: по умолчанию MEM_SIZE = 1600,
   а один только TCP_SND_BUF (2 * TCP_MSS = 1072) съедает почти весь этот пул.
   LWIP_NOASSERT выше отключает проверки, поэтому нехватка проявилась бы молча
   (netconn_listen() вернул бы ERR_MEM и сервер Modbus TCP не поднялся бы).
   12288 — с запасом на три одновременных TCP-клиента (у каждого свой TCP_SND_BUF
   и очередь pbuf); RAM AT32F437 (384 КБ) это позволяет. */
#define MEM_SIZE                        12288
/* Таймауты netconn: без этих опций макросы netconn_set_recvtimeout()/sendtimeout()
   вообще не определены, а полуоткрытый сокет (кабель выдернули — FIN/RST не придёт)
   вешает задачу в netconn_recv() навсегда. */
#define LWIP_SO_RCVTIMEO                1
#define LWIP_SO_SNDTIMEO                1
/* Запас пулов под Modbus TCP с несколькими клиентами (MODBUS_TCP_MAX_CLIENTS = 3):
   netconn'ов нужно 1 (listen) + 3 (клиентских) + запас на переподключения;
   TIME_WAIT держит tcp_pcb из MEMP_TCP_PCB, поэтому 16, а не 3. */
#define MEMP_NUM_TCP_PCB                16
#define MEMP_NUM_NETCONN                10

/*--- Очереди и пулы под netconn-сервер Modbus TCP ---------------------------
   Те же параметры есть в GUI WorkBench (LwIP -> Options); здесь они заданы
   через #undef, потому что WorkBench пишет свои значения выше и возвращает их
   при регенерации, а user-блок 1 сохраняется. Правильные значения стоит
   продублировать в .ATWP, чтобы конфиг не расходился. --------------------- */

/* Очередь tcpip-потока (входящие пакеты + api-сообщения). 6 -> 16: при
   переполнении tcpip_input() возвращает ERR_MEM, ethernetif.c делает
   pbuf_free() и пакет молча теряется (потеря ACK/данных = «зависший» клиент). */
#undef  TCPIP_MBOX_SIZE
#define TCPIP_MBOX_SIZE                 16

/* Очередь accept: SYN-ACK уже ушёл, а если acceptmbox полон, accept_function()
   возвращает ERR_MEM и LwIP абортит новое соединение (клиент видит RST).
   8 — с запасом: 3 слота-задачи плюс подключения, ждущие свободный слот. */
#undef  DEFAULT_ACCEPTMBOX_SIZE
#define DEFAULT_ACCEPTMBOX_SIZE         8

/* Очередь приёма TCP: 6 -> 8. Один элемент = один netbuf с принятым сегментом;
   при pipelining запросов этого мало, а полная очередь = ERR_MEM у recv_tcp. */
#undef  DEFAULT_TCP_RECVMBOX_SIZE
#define DEFAULT_TCP_RECVMBOX_SIZE       8

#undef  DEFAULT_UDP_RECVMBOX_SIZE
#define DEFAULT_UDP_RECVMBOX_SIZE       4

/* LWIP_RAW = 0, значение только для полноты набора. */
#undef  DEFAULT_RAW_RECVMBOX_SIZE
#define DEFAULT_RAW_RECVMBOX_SIZE       4

/* Ключевой параметр: по умолчанию MEMP_NUM_NETBUF = 2! netconn_recv() для TCP
   аллоцирует netbuf на каждый принятый сегмент (api_msg.c, recv_tcp ->
   netbuf_new); при исчерпании пула recv_tcp возвращает ERR_MEM, данные не
   подтверждаются, окно TCP закрывается — клиент ждёт ответа вечно.
   12 = по 3-4 netbuf на каждый из трёх клиентов (pipelining запросов). */
#undef  MEMP_NUM_NETBUF
#define MEMP_NUM_NETBUF                 12

/* Сообщения «приложение -> стек» (по умолчанию 8) и «драйвер -> стек»
   (по умолчанию 8): по 8 хватает, но INPKT поднимаем — это единственный путь
   входящих кадров, потерь быть не должно. */
#undef  MEMP_NUM_TCPIP_MSG_API
#define MEMP_NUM_TCPIP_MSG_API          8
#undef  MEMP_NUM_TCPIP_MSG_INPKT
#define MEMP_NUM_TCPIP_MSG_INPKT        16

/* Ядро LwIP должно быть выше прикладных задач (modbus_tcp/modbus_task = 3),
   иначе при плотном обмене tcpip-поток голодает и пакеты дропаются.
   Приём Ethernet (eth_rxpkt, PHY_PRIO = 5) остаётся выше ядра. */
#undef  TCPIP_THREAD_PRIO
#define TCPIP_THREAD_PRIO               4
/* add user code end 1 */

#ifdef __cplusplus
}
#endif
#endif /*__LWIPOPTS__H__ */
