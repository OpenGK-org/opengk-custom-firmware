/*
 * The CAN2 stack's application side (comm_can2_il.c has the layers).
 *
 * CCP_DAQ_BuildDTO: DAQ list k's transmit records (12 bytes each, the
 * table at 0A2436H + 6 k: +0 the first, +2 their count, +3 the message,
 * 4-6 for 6A2H-6A4H, +4 the overrun flag), each free one (+0BH state 3)
 * filled from the next ODT (its number and the bytes at its seven
 * addresses), linked to the previous (+0) and marked queued (5); the
 * list ended, +2 bit 7 (report when sent) when ODTs remain, and sent
 * (the interaction layer's 26H); with no record free, the DAQ overrun
 * event (PID FEH, the ODT, "DEAD"; its record at 0E01AH) on 6A1H. The
 * ODTs left in RL4. Messages go out only while the network management
 * has them on (engine flag 11).
 *
 * Can2_Init_Tx_Records: the record pools at 0E02AH (16), 0E0EAH (8) and
 * 0E14AH (1) free. CCP_Send_CRM: the CCP's response (ccp_dto_pid ..
 * ccp_dto_7) into its record at 0E00AH and the interaction layer's
 * request to send it on 6A1H (message 3) in can2_il_req, which
 * Can2_App_Event then makes. CCP_Init_Working_Page: the reference page
 * copied to the working page unless bl_selftest bit 14 says not.
 *
 * The messages' notifications (the table at 0A23C8H) and a task:
 * Can2_CCP_CRO_Received (message 0, 6A0H: read into can2_il_req, copied
 * to the CRO, ccp_cro_cmd .., and scheduler event 0, CCP_Dispatch),
 * Can2_CCP_DAQ_Sent (messages 4-6: event 1, the DAQ goes on), the
 * diagnostics' (messages 1, 2 and 7, 7E0H/7DFH/7E8H) for the bootloader's
 * transport layer (ISO 15765: CommObj_Tp_OnRxFrame, CommObj_Tp_TxStateMachine)
 * and Can2_CCP_Send_CRM_Task (task 26H at 0A22B0H, which CCP_Dispatch's
 * end queues: 30H 96H to Can2_App_Event).
 *
 * All far. Callers read nothing afterwards beyond R6-R9 and RL4
 * (tools/callers.py; "R7 on entry" of CCP_DAQ_BuildDTO is its push).
 * Replaces comm_build.a66, which named CCP_Send_CRM KWP_Build_NegResponse.
 */
#include "tables.h"
#include <c166.h>
#include "zone_syms.h"
#include "ccp_ids.h"
#include "boot_syms.h"
#include "asw/comm/comm.h"

void Can2_CCP_CRO_Received(void) __asm__("CAN2_CCP_CRO_RECEIVED");
void Can2_CCP_DAQ_Sent(void) __asm__("CAN2_CCP_DAQ_SENT");
void Can2_Diag_Tx_Confirm(void) __asm__("CAN2_DIAG_TX_CONFIRM");
void Can2_Diag_Rx_Phys(void) __asm__("CAN2_DIAG_RX_PHYS");
void Can2_Diag_Rx_Func(void) __asm__("CAN2_DIAG_RX_FUNC");
void Can2_CCP_Send_CRM_Task(void) __asm__("CAN2_CCP_SEND_CRM_TASK");
void CCP_Init_Working_Page(void) __asm__("CCP_INIT_WORKING_PAGE");

/* the bootloader's transport layer (bootloader.a66 or its C, addresses from its link) */
typedef void (*tp_fn)(unsigned char obj);
#define CommObj_Tp_TxStateMachine ((tp_fn)(unsigned long)COMMOBJ_TP_TXSTATEMACHINE__addr)   /* C since 2026-12-09 */
#define CommObj_Tp_OnRxFrame ((tp_fn)(unsigned long)COMMOBJ_TP_ONRXFRAME__addr)   /* C since 2026-12-09 */

#define U8(n) ZS_U8(n)
#define U16(n) ZS_U16(n)
#define B(a) (*(unsigned char *)(a))
#define MSG ((unsigned char *)can2_il_req__addr)            /* 0D740H */
#define DAQ(k, i) (*(const unsigned char *)(ccp_daq_rec_tab__near + 6U * (k) + (i)))  /* page 28H, DPP1 */
#define DAQ_REC(k) (*(const unsigned *)(ccp_daq_rec_tab__near + 6U * (k)))
#define REC_LINK(o) (*(unsigned *)(o))
#define REC_STATE(o) B((o) + 0x0B)

/* sched_flags2 bit n, and the interrupt-deferred event 13 (irq_evt_*) moved on */
static inline __attribute__((always_inline)) void sched(unsigned n)
{
    sched_flags2 |= 1U << n;
    if (irq_evt_pending & 0x2000)                  /* BOR */
        irq_evt_overrun |= 0x2000;
    _putbit((irq_evt_enable & 0x2000) != 0, irq_evt_pending, 13);
}

void Call_Can2_Init_Tx_Records(void)
{
    Can2_Init_Tx_Records();
}

void Can2_CCP_CRO_Received(void)
{
    U8(can2_il_req) = 0x28;
    U8(can2_il_req_msg) = 0;
    Can2_IL_Service(MSG);
    U8(ccp_cro_dlc) = U8(ccp_rx_dlc);
    U8(ccp_cro_cmd) = U8(ccp_rx_0);
    U8(ccp_cro_ctr) = U8(ccp_rx_1);
    U8(ccp_cro_2) = U8(ccp_rx_2);
    U8(ccp_cro_3) = U8(ccp_rx_3);
    U8(ccp_cro_4) = U8(ccp_rx_4);
    U8(ccp_cro_5) = U8(ccp_rx_5);
    U8(ccp_cro_6) = U8(ccp_rx_6);
    U8(ccp_cro_7) = U8(ccp_rx_7);
    sched(0);
}

void Can2_CCP_DAQ_Sent(void)
{
    sched(1);
}

void Can2_Diag_Tx_Confirm(void)
{
    CommObj_Tp_TxStateMachine(0);
}

void Can2_Diag_Rx_Phys(void)
{
    CommObj_Tp_OnRxFrame(1);
}

void Can2_Diag_Rx_Func(void)
{
    CommObj_Tp_OnRxFrame(2);
}

void Can2_CCP_Send_CRM_Task(void)
{
    U8(can2_app_crm_req) = 0x30;
    U8(can2_app_crm_req_2) = 0x96;
    Can2_App_Event((unsigned char *)can2_app_crm_req__addr);
}

unsigned char CCP_DAQ_BuildDTO(const unsigned char *odt, unsigned k, unsigned n)
{
    unsigned obj, o;
    unsigned char cnt;

    if (!(flags_fd60 & (1U << 11)))
        return (unsigned char)n;
    obj = DAQ_REC(k);
    cnt = DAQ(k, 2);
    while (cnt != 0 && REC_STATE(obj) != 3) {
        cnt--;
        obj += 12;
    }
    if (cnt != 0) {
        U8(can2_il_req) = 0x26;
        U8(can2_il_req_msg) = DAQ(k, 3);
        U16(ccp_rx_0) = obj;
        for (o = obj; cnt != 0 && n != 0; o += 12, cnt--) {
            unsigned char *d;
            const unsigned *a;
            unsigned char i;

            if (REC_STATE(o) != 3)
                continue;
            B(o + 2) = 0;
            REC_STATE(o) = 5;
            d = (unsigned char *)(o + 3);
            *d++ = odt[1];
            a = (const unsigned *)(odt + 2);
            for (i = 0; i < 7; i++)
                *d++ = B(a[i]);
            REC_LINK(obj) = o;
            obj = o;
            odt += 16;
            n--;
        }
        REC_LINK(obj) = 0;
        cnt = DAQ(k, 4);
        if (n != 0 && cnt != 0)
            B(obj + 2) |= 0x80;
        Can2_IL_Service(MSG);
    }
    if (n != 0 && cnt == 0) {
        /* the DAQ overrun: the event frame at 0E01AH */
        U16(ccp_ovf_link) = 0;
        U8(ccp_ovf_flags) = 1;
        U8(ccp_ovf_pid) = CCP_PID_0xFE_EVENT;
        U8(ccp_ovf_err) = 1;
        U8(ccp_ovf_ctr) = 0;
        U8(ccp_ovf_3) = odt[1];
        U8(ccp_ovf_4) = 0x44;
        U8(ccp_ovf_5) = 0x45;
        U8(ccp_ovf_6) = 0x41;
        U8(ccp_ovf_7) = 0x44;
        U8(ccp_ovf_state) = 5;
        U8(can2_il_req) = 0x26;
        U8(can2_il_req_msg) = 3;
        U16(ccp_rx_0) = ccp_ovf_link__addr;
        Can2_IL_Service(MSG);
    }
    return (unsigned char)n;
}

static void states(unsigned a, unsigned char n)
{
    for (; n != 0; n--, a += 12)
        REC_STATE(a) = 3;
}

void Can2_Init_Tx_Records(void)
{
    states(0xE02A, 0x10);
    states(0xE0EA, 8);
    states(0xE14A, 1);
}

void CCP_Send_CRM(void)
{
    U8(can2_il_req) = 0x26;
    U8(can2_il_req_msg) = 3;
    U16(ccp_rx_0) = ccp_crm_link__addr;
    U16(ccp_crm_link) = 0;
    U8(ccp_crm_flags) = 1;
    U8(ccp_crm_pid) = U8(ccp_dto_pid);
    U8(ccp_crm_err) = U8(ccp_dto_err);
    U8(ccp_crm_ctr) = U8(ccp_dto_ctr);
    U8(ccp_crm_3) = U8(ccp_dto_3);
    U8(ccp_crm_4) = U8(ccp_dto_4);
    U8(ccp_crm_5) = U8(ccp_dto_5);
    U8(ccp_crm_6) = U8(ccp_dto_6);
    U8(ccp_crm_7) = U8(ccp_dto_7);
    U8(ccp_crm_state) = 5;
}

void CCP_Init_Working_Page(void)
{
    if (!(U16(bl_selftest) & 0x4000))
        CCP_Copy_Ref_Page();
}
