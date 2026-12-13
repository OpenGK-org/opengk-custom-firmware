/*
 * The CAN2 stack's network management and application events (the layers
 * above the interaction layer, comm_can2_il.c), and the byte copy.
 *
 * Mem_Copy: n bytes from the second pointer to the first (the assembly's
 * name, Move_xFF_items__from_PTR_R12_to_PTR_R13, had the direction the
 * wrong way round); Mem_Copy_2 is a second copy of it that nothing calls.
 *
 * Can2_NM_Init: the three state machines stopped, engine flags 10-12
 * cleared, the bus-off timer and the error counters 0, the transmit
 * records freed. Can2_NM_Request: 0 start (2CH, App_Main's), 1 stop (2DH).
 * Can2_NM_Event (can2_nm_state):
 *   0 stopped: 2CH starts the interaction layer and the driver (status
 *     1DH), turns the messages on (6FH), sets the nodes unknown, clears
 *     their counters (0C50BH-0C50FH) and flags 13 and 14, and goes to 10H
 *     (flag 10).
 *   10H starting: 16H 50H, the bus's first frame, to 20H (flag 13; after a
 *     bus-off Can2_NM_BusOff_End); 16H 3 bus-off (Can2_NM_BusOff, to 30H);
 *     2DH stop (Can2_NM_Stop, to 0).
 *   20H up: the same 16H 3 and 2DH.
 *   30H bus-off: 16H 0, the bus back: messages on, to 20H or (never up
 *     yet) 10H; 2DH stops and counts the bus-off.
 * Its node events, 2AH (node +2's state +3: 64H/65H, or for the node at
 * 0A2432H 67H/66H, the latter after 0A2431H in a row) and 2FH 8CH, come
 * from nothing in this build: Can2_Status_Dispatch only sends 16H.
 * Can2_BusOff_Timer_Task (a scheduler task): while flag 12, the bus-off
 * timer runs down, then status 1FH re-initialises the driver's objects.
 *
 * Can2_Set_Comm_Mode tells both followers of the messages' mode (22H with
 * 6FH on, 6EH off, 70H bus-off): Can2_App_Event (can2_app_state 0 off,
 * 20H on, 30H bus-off; on sets flag 11, which lets CCP_DAQ_BuildDTO send,
 * and clears 15; back on from bus-off frees the transmit records) and
 * Can2_Mode_Check, which only follows (23H, 2BH, 2FH taken) and counts
 * what doesn't fit. Can2_App_Event also takes the messages'
 * notifications (14H received, 15H sent: a far call through the message
 * table's +4, 0A23CCH + 12 k) and 30H 96H, the CCP's response to send
 * (Can2_CCP_Send_CRM_Task): CCP_Send_CRM, then the interaction layer's
 * request at can2_il_req. Every layer counts what it can't take in its
 * can2_*_err_cnt.
 *
 * The 26 bytes after Can2_App_Event (0A6498H: a countdown of
 * can2_nm_c507 that sends 2FH 8CH) have no label and nothing reaches them;
 * they are left out. All far. Callers read nothing afterwards beyond
 * R6-R9 (tools/callers.py). Replaces comm_ccp_3.a66, which named it the
 * CCP's command side.
 */
#include "tables.h"
#include <c166.h>
#include "zone_syms.h"
#include "asw/comm/comm.h"
#include "bits.h"

void Mem_Copy_2(unsigned char *dst, const unsigned char *src, unsigned n)
    __asm__("MEM_COPY_2");
void Can2_NM_Request(unsigned which) __asm__("CAN2_NM_REQUEST");
void Can2_BusOff_Timer_Task(void) __asm__("CAN2_BUSOFF_TIMER_TASK");

#define U8(n) ZS_U8(n)
#define U16(n) ZS_U16(n)
#define AT(n) ((unsigned char *)n##__addr)
#define FLAGS flags_fd60
#define STATE U16(can2_nm_state)
#define ERR U8(can2_nm_err_cnt)
#define NODE(i) (((unsigned char *)can2_nm_node_0___addr)[i])
#define C2430(i) (*(const unsigned char *)(can2_nm_cfg__near + (i)))       /* page 28H, DPP1 */

typedef void (*cb_fn)(void);
#define DAQ_CB(k) ((cb_fn)((unsigned long)*(const unsigned *)((can2_msg_tab__near + 0x6U) + 12U * (k)) << 16 | \
                           *(const unsigned *)((can2_msg_tab__near + 0x4U) + 12U * (k))))

static void copy(unsigned char *dst, const unsigned char *src, unsigned n)
{
    while (n-- != 0)
        *dst++ = *src++;
}

void Mem_Copy(unsigned char *dst, const unsigned char *src, unsigned n)
{
    copy(dst, src, n);
}

void Mem_Copy_2(unsigned char *dst, const unsigned char *src, unsigned n)
{
    copy(dst, src, n);
}

void Can2_NM_Init(void)
{
    U16(can2_mode_check_state) = 0;
    U16(can2_app_state) = 0;
    STATE = 0;
    FLAGS &= ~((1U << 10) | (1U << 11) | (1U << 12));
    U16(can2_busoff_timer) = 0;
    U8(can2_app_err_cnt) = 0;
    U8(can2_mode_err_cnt) = 0;
    ERR = 0;
    Call_Can2_Init_Tx_Records();
}

void Can2_NM_Request(unsigned which)
{
    if (which > 1)
        return;
    U8(can2_nm_req) = which == 0 ? 0x2C : 0x2D;
    Can2_NM_Event(AT(can2_nm_req));
}

/* the bus up */
static void bus_up(_Bool flags2)
{
    PUTFLAG(1, can2_bus_up);
    PUTFLAG(0, can2_nm_start);
    if (flags2 && FLAG(can2_busoff))
        Can2_NM_BusOff_End();
    STATE = 0x20;
}

void Can2_NM_Event(unsigned char *m)
{
    unsigned char k = m[2];

    switch (STATE) {
    case 0:
        if (m[0] != 0x2C) {
            ERR++;
            break;
        }
        U8(can2_status_req) = 0x1D;
        Can2_Status_Dispatch(AT(can2_status_req));
        Can2_Set_Comm_Mode(0x6F);
        U8(can2_busoff_cnt) = 0;
        U8(can2_nm_own_cnt) = 0;
        PUTFLAG(0, can2_bus_up);
        ((unsigned char *)can2_nm_node_cnt_0___addr)[0] = 0;
        ((unsigned char *)can2_nm_node_cnt_0___addr)[1] = 0;
        Can2_NM_Reset_Nodes();
        PUTFLAG(0, can2_busoff);
        U8(can2_nm_own_miss) = 0;
        U8(can2_nm_c507) = C2430(0);
        PUTFLAG(1, can2_nm_start);
        STATE = 0x10;
        break;
    case 0x10:
        switch (m[0]) {
        case 0x2A:
            if (k == C2430(2)) {
                if (m[3] == 0x67) {
                    U8(can2_nm_own_state) = 0x67;
                    bus_up(1);
                }
            } else if (m[3] == 0x64) {
                NODE(k) = 0x64;
                bus_up(1);
            } else if (m[3] == 0x65) {
                if (NODE(k) == 0xFF) {
                    NODE(k) = 0x65;
                    Can2_NM_Count((unsigned char *)can2_nm_node_cnt_0___addr + k);
                }
            } else {
                ERR++;
            }
            break;
        case 0x16:
            if (k == 0x50)
                bus_up(1);
            else if (k == 3)
                Can2_NM_BusOff();
            else
                ERR++;
            break;
        case 0x2D:
            Can2_NM_Stop();
            break;
        case 0x2F:
            if (k == 0x8C)
                bus_up(0);
            else
                ERR++;
            break;
        default:
            ERR++;
            break;
        }
        break;
    case 0x20:
        switch (m[0]) {
        case 0x16:
            if (k == 3) {
                U8(can2_nm_own_miss) = 0;
                Can2_NM_BusOff();
            } else if (k != 0x50) {
                ERR++;
            }
            break;
        case 0x2D:
            Can2_NM_Stop();
            break;
        case 0x2A:
            if (k == C2430(2)) {
                if (m[3] == 0x67) {
                    if (FLAG(can2_busoff))
                        Can2_NM_BusOff_End();
                    U8(can2_nm_own_miss) = 0;
                    if (U8(can2_nm_own_state) != 0x67)
                        U8(can2_nm_own_state) = 0x67;
                } else if (m[3] == 0x66) {
                    if (U8(can2_nm_own_state) != 0x66 && ++U8(can2_nm_own_miss) >= C2430(1)) {
                        U8(can2_nm_own_state) = 0x66;
                        Can2_NM_Count((unsigned char *)can2_nm_own_cnt__addr);
                    }
                } else {
                    ERR++;
                }
            } else if (m[3] == 0x64) {
                NODE(k) = 0x64;
                if (FLAG(can2_busoff))
                    Can2_NM_BusOff_End();
            } else if (m[3] == 0x65) {
                if (NODE(k) != 0x65) {
                    NODE(k) = 0x65;
                    Can2_NM_Count((unsigned char *)can2_nm_node_cnt_0___addr + k);
                }
            } else {
                ERR++;
            }
            break;
        default:
            ERR++;
            break;
        }
        break;
    case 0x30:
        switch (m[0]) {
        case 0x16:
            if (k != 0) {
                ERR++;
                break;
            }
            Can2_Set_Comm_Mode(0x6F);
            STATE = FLAG(can2_bus_up) ? 0x20 : 0x10;
            break;
        case 0x2D:
            PUTFLAG(0, can2_busoff);
            Can2_NM_Count((unsigned char *)can2_busoff_cnt__addr);
            Can2_NM_Stop();
            break;
        case 0x2F:
            if (k == 0x8C) {
                PUTFLAG(1, can2_bus_up);
                PUTFLAG(0, can2_nm_start);
            } else {
                ERR++;
            }
            break;
        default:
            ERR++;
            break;
        }
        break;
    default:
        ERR++;
        break;
    }
}

void Can2_Mode_Check(unsigned char *m)
{
    if (U16(can2_mode_check_state) == 0) {
        if (m[0] == 0x22 && m[2] == 0x6F)
            U16(can2_mode_check_state) = 0x20;
        else
            U8(can2_mode_err_cnt)++;
        return;
    }
    if (U16(can2_mode_check_state) != 0x20) {
        U8(can2_mode_err_cnt)++;
        return;
    }
    switch (m[0]) {
    case 0x22:
        if (m[2] == 0x6E)
            U16(can2_mode_check_state) = 0;
        else if (m[2] != 0x70 && m[2] != 0x6F)
            U8(can2_mode_err_cnt)++;
        break;
    case 0x2F:
    case 0x2B:
    case 0x23:
        break;
    default:
        U8(can2_mode_err_cnt)++;
        break;
    }
}

/* the messages on (6FH) */
static void flags_on(void)
{
    _putbit(0, FLAGS, 15);
    PUTFLAG(1, can2_msg_ena);
}

void Can2_App_Event(unsigned char *m)
{
    switch (U16(can2_app_state)) {
    case 0:
        if (m[0] == 0x22 && m[2] == 0x6F) {
            flags_on();
            U16(can2_app_state) = 0x20;
        } else {
            U8(can2_app_err_cnt)++;
        }
        break;
    case 0x20:
        switch (m[0]) {
        case 0x22:
            if (m[2] == 0x6E) {
                PUTFLAG(0, can2_msg_ena);
                U16(can2_app_state) = 0;
            } else if (m[2] == 0x70) {
                PUTFLAG(0, can2_msg_ena);
                U16(can2_app_state) = 0x30;
            } else {
                U8(can2_app_err_cnt)++;
            }
            break;
        case 0x15:
        case 0x14:
            DAQ_CB(m[2])();
            break;
        case 0x30:
            if (m[2] == 0x96) {
                CCP_Send_CRM();
                Can2_IL_Service((unsigned char *)can2_il_req__addr);
            } else {
                U8(can2_app_err_cnt)++;
            }
            break;
        default:                                    /* 2FH too */
            U8(can2_app_err_cnt)++;
            break;
        }
        break;
    case 0x30:
        if (m[0] == 0x22 && m[2] == 0x6E) {
            U16(can2_app_state) = 0;
        } else if (m[0] == 0x22 && m[2] == 0x6F) {
            flags_on();
            Can2_Init_Tx_Records();
            U16(can2_app_state) = 0x20;
        } else {
            U8(can2_app_err_cnt)++;
        }
        break;
    default:
        U8(can2_app_err_cnt)++;
        break;
    }
}

void Can2_BusOff_Timer_Task(void)
{
    if (!FLAG(can2_busoff_tmr))
        return;
    if (U16(can2_busoff_timer) != 0) {
        U16(can2_busoff_timer)--;
        return;
    }
    PUTFLAG(0, can2_busoff_tmr);
    U8(can2_status_req) = 0x1F;
    Can2_Status_Dispatch(AT(can2_status_req));
}

void Can2_Set_Comm_Mode(unsigned char cmd)
{
    U8(can2_app_req) = 0x22;
    U8(can2_app_req_2) = cmd;
    Can2_App_Event(AT(can2_app_req));
    U8(can2_mode_check_req) = 0x22;
    U8(can2_mode_check_req_2) = cmd;
    Can2_Mode_Check(AT(can2_mode_check_req));
}
