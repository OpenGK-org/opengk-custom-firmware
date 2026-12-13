/*
 * The CAN2 network management's steps (comm_can2_nm.c): Can2_NM_Reset_Nodes
 * (the three node bytes at 0C508H unknown, 0FFH), Can2_NM_BusOff (the
 * bus-off timer started, flag 12; the messages' mode bus-off, 70H; the
 * nodes reset; flag 14, a bus-off to recover from; to 30H), Can2_NM_Stop
 * (status 1EH stops the interaction layer and the driver; flag 10
 * cleared; messages off, 6EH; a bus-off not recovered counted; to 0),
 * Can2_NM_Count (the counter at R12 raised by the step at 0A2433H while
 * it stays within the limit at 0A2434H, a signed compare as the
 * assembly's) and Can2_NM_BusOff_End (the bus-off counted in
 * can2_busoff_cnt, flag 14 cleared, 23H to Can2_Mode_Check). Nothing in
 * this build reads the counters.
 *
 * All far. Callers read nothing afterwards beyond R6-R9 (tools/callers.py).
 * Replaces comm_ccp_4.a66.
 */
#include "tables.h"
#include <c166.h>
#include "zone_syms.h"
#include "asw/comm/comm.h"

/* the code flash's constants at 0A2433H/0A2434H, through DPP1 (page 28H) */
#define STEP  (*(const unsigned char *)(can2_nm_cfg__near + 0x3U))
#define LIMIT (*(const unsigned char *)(can2_nm_cfg__near + 0x4U))
#define NODES ((unsigned char *)can2_nm_node_0___addr)
#define CTR ((unsigned char *)can2_busoff_cnt__addr)

void Can2_NM_Reset_Nodes(void)
{
    unsigned char i;

    for (i = 0; i < 3; i++)
        NODES[i] = 0xFF;
}

void Can2_NM_BusOff(void)
{
    _putbit(1, ccp_engine_flags, 12);
    ZS_U16(can2_busoff_timer) = 1;
    Can2_Set_Comm_Mode(0x70);
    Can2_NM_Reset_Nodes();
    _putbit(1, ccp_engine_flags, 14);
    ZS_U16(can2_nm_state) = 0x30;
}

void Can2_NM_Stop(void)
{
    ZS_U8(can2_status_req) = 0x1E;
    Can2_Status_Dispatch((unsigned char *)can2_status_req__addr);
    _putbit(0, ccp_engine_flags, 10);
    Can2_Set_Comm_Mode(0x6E);
    if (ccp_engine_flags & (1U << 14)) {
        Can2_NM_Count(CTR);
        _putbit(0, ccp_engine_flags, 14);
    }
    ZS_U16(can2_nm_state) = 0;
}

void Can2_NM_Count(unsigned char *p)
{
    if ((int)*p <= (int)((unsigned)LIMIT - STEP))
        *p += STEP;
}

void Can2_NM_BusOff_End(void)
{
    Can2_NM_Count(CTR);
    _putbit(0, ccp_engine_flags, 14);
    ZS_U8(can2_mode_check_req) = 0x23;
    Can2_Mode_Check((unsigned char *)can2_mode_check_req__addr);
}
