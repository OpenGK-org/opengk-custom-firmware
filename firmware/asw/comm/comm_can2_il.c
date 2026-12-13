/*
 * The CAN2 stack (the controller at 0EE00H, the one CCP and the CAN
 * diagnostics use) is four layers, bottom up: the driver (comm_can2_drv.c,
 * comm_can2_tx.c, comm_can2_obj.c, Can2_Drv_Get_BusOff in can2.a66; its
 * interrupt XP1INT_handler in comm_pwm3.a66), the interaction layer (here),
 * the network management (comm_can2_nm.c, comm_can2_nm_2.c) and the
 * application's events (Can2_App_Event, comm_can2_nm.c). The layers call
 * each other with a request record: +0 the service, +2 a parameter, +3 on
 * the data. Each layer's state machine counts what it can't take in an
 * error counter (can2_*_err_cnt).
 *
 * Here: Can2_Init (the driver's, the interaction layer's and the network
 * management's start), Can2_Isr_Task (a scheduler task: the interrupt's
 * pending events, the record at 0FAF4H, to the driver), Can2_Status_Dispatch
 * (the lower layers' status: 0EH the bus's first frame and 11H a bus-off
 * change go to the network management as 16H (50H, or the bus state 0/3);
 * 1DH start and 1EH stop to the interaction layer (17H/18H) and the driver
 * (1AH/1BH); 1FH the bus-off's end to the driver's re-initialisation (19H);
 * 20H the bus-off status (1CH), returned in +2) and Can2_IL_Service.
 *
 * The interaction layer's 8 messages are the table at 0A23C8H (12 bytes:
 * +0 the message, +1 0 receive / 3 transmit, +3 the length 8, +4 the
 * notification's far address, +0AH the driver's descriptor at 0A2378H).
 * The descriptors give the identifiers:
 *   0 6A0H receive  CCP's CRO (Can2_CCP_CRO_Received)
 *   1 7E0H receive  diagnostics, physical (Can2_Diag_Rx_Phys)
 *   2 7DFH receive  diagnostics, functional (Can2_Diag_Rx_Func)
 *   3 6A1H transmit CCP's DTO: CRM and events (no notification)
 *   4-6 6A2H-6A4H transmit  CCP's DAQ DTOs (Can2_CCP_DAQ_Sent)
 *   7 7E8H transmit diagnostics' response (Can2_Diag_Tx_Confirm)
 * Can2_IL_Service (can2_il_state 0 stopped, 20H started): 17H start, 18H
 * stop; 26H send the linked list of transmit records at +4 on message +2
 * (the driver's queued transmit, 13H); 27H send the +3 bytes from +4 at
 * once (12H); 28H read a received message (its length into +3, the data
 * from +4; the state 2) and 29H its state (0 none, 1 received, 2 read,
 * 3 sent, 4 sending); the driver's indications 0FH (received: the data
 * kept, the state 1, notification 14H) and 10H (sent: the state from +4,
 * 3, notification 15H), the notification only for a message that has
 * one. The driver's descriptors (10 bytes) hold +0 the arbitration
 * word, +4 the message object (0EE10H + 10H n), +6 the message's entry
 * in the table above and +8 the transmit queue's head (0E16CH + 2 n).
 *
 * All far. Callers read nothing afterwards beyond R6-R9
 * (tools/callers.py). Replaces comm_ccp.a66, which named it the CCP's
 * programming and DAQ service.
 */
#include "tables.h"
#include <c166.h>
#include "zone_syms.h"
#include "asw/comm/comm.h"

void Can2_Init(void) __asm__("CAN2_INIT");
void Can2_Isr_Task(void) __asm__("CAN2_ISR_TASK");

#define U8(n) ZS_U8(n)
#define U16(n) ZS_U16(n)
#define W(a) (*(unsigned *)(a))
#define AT(n) ((unsigned char *)n##__addr)
#define DESC(k) (*(const unsigned *)((can2_msg_tab__near + 0xAU) + 12U * (k)))       /* page 28H, DPP1 */
#define LIST_ST(k) (((unsigned char *)can2_msg_state_0___addr)[k])                /* the message's state */
#define BLK_LEN(k) (((unsigned char *)can2_rx_buf_0___addr)[10U * (k)])         /* its received data */
#define BLK(k) ((unsigned char *)can2_rx_buf_0___addr + 1U + 10U * (k))
#define move Mem_Copy

void Can2_Init(void)
{
    Can2_IL_Init();
    Can2_Drv_Init();
    Can2_NM_Init();
}

void Can2_Isr_Task(void)
{
    Can2_Drv_Service((unsigned char *)can2_isr_op__addr, 0);
}

void Can2_Status_Dispatch(unsigned char *m)
{
    switch (m[0]) {
    case 0x11:
    case 0x0E:
        U8(can2_nm_status_req) = 0x16;
        U8(can2_nm_status_req_2) = m[0] == 0x11 ? m[2] : 0x50;
        Can2_NM_Event(AT(can2_nm_status_req));
        break;
    case 0x1D:
    case 0x1E:
        U8(can2_il_ctl_req) = m[0] == 0x1D ? 0x17 : 0x18;
        Can2_IL_Service(AT(can2_il_ctl_req));
        U8(can2_drv_req) = m[0] == 0x1D ? 0x1A : 0x1B;
        Can2_Drv_Service(AT(can2_drv_req), 0);
        break;
    case 0x1F:
        U8(can2_drv_req) = 0x19;
        Can2_Drv_Service(AT(can2_drv_req), 0);
        break;
    case 0x20:
        U8(can2_drv_req) = 0x1C;
        Can2_Drv_Service(AT(can2_drv_req), 0);
        m[2] = U8(can2_drv_req_2);
        break;
    default:
        U8(can2_status_err_cnt)++;
        break;
    }
}

/* the message's entry (the driver descriptor's +6, the descriptor at the
   request's +2), read again each time as the assembly does */
#define RDESC(m) ((const unsigned char *)W(W((m) + 2) + 6))

/* the message's notification (14H received, 15H sent) to the
   application's events, when its entry has one */
static void tell(unsigned char *m, unsigned char k, unsigned char what)
{
    const unsigned char *d = RDESC(m);

    if (W(d + 4) == 0 && W(d + 6) == 0)
        return;
    U8(can2_app_notify_req) = what;
    U8(can2_app_notify_req_2) = k;
    Can2_App_Event(AT(can2_app_notify_req));
}

unsigned char Can2_IL_Service(unsigned char *m)
{
    unsigned char r = 0, k;

    if (U16(can2_il_state) == 0) {
        if (m[0] == 0x17)
            U16(can2_il_state) = 0x20;
        else
            U8(can2_il_err_cnt)++;
        return 0;
    }
    if (U16(can2_il_state) != 0x20) {
        U8(can2_il_err_cnt)++;
        return 0;
    }
    switch (m[0]) {
    case 0x18:
        Can2_IL_Init();
        break;
    case 0x26: {
        unsigned char *q;

        U8(can2_il_tx_req) = 0x13;
        U16(can2_il_tx_req_desc) = DESC(m[2]);
        U8(can2_il_tx_req_len) = m[3];
        U16(can2_il_tx_req_ptr) = W(m + 4);
        q = (unsigned char *)W(m + 4);
        if (q[2] == 1) {
            W(W(m + 4) + 0x0C) = W(U16(can2_il_tx_req_desc));
            W(W(m + 4) + 0x0E) = W(U16(can2_il_tx_req_desc) + 2);
        }
        r = Can2_Drv_Service(AT(can2_il_tx_req), 0);
        break;
    }
    case 0x27:
        k = m[2];
        LIST_ST(k) = 4;
        U8(can2_il_tx_req) = 0x12;
        U16(can2_il_tx_req_desc) = DESC(k);
        U8(can2_il_tx_req_len) = m[3];
        move((unsigned char *)can2_il_tx_req_data__addr, m + 4, m[3]);
        r = Can2_Drv_Service(AT(can2_il_tx_req), 0);
        break;
    case 0x28:
        k = m[2];
        if (LIST_ST(k) == 0) {
            U8(can2_il_err_cnt)++;
            break;
        }
        LIST_ST(k) = 2;
        m[3] = BLK_LEN(k);
        move(m + 4, BLK(k), BLK_LEN(k));
        break;
    case 0x29:
        m[3] = LIST_ST(m[2]);
        break;
    case 0x10:
        k = RDESC(m)[0];
        LIST_ST(k) = m[4];
        tell(m, k, 0x15);
        break;
    case 0x0F:
        k = RDESC(m)[0];
        BLK_LEN(k) = m[4];
        move(BLK(k), m + 5, BLK_LEN(k));
        LIST_ST(k) = 1;
        tell(m, k, 0x14);
        break;
    default:
        U8(can2_il_err_cnt)++;
        break;
    }
    return r;
}
