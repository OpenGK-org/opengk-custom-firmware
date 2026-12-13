/*
 * The CAN2 driver (the stack's lowest layer, comm_can2_il.c). Can2_Drv_Init:
 * the object-to-descriptor map at 0E18AH from the descriptors of 10
 * bytes at can2_drv_desc (an object's index from its address, +4), the objects
 * in use in can2_obj_mask, the transmit queues' heads at 0E16CH cleared,
 * the driver stopped. Can2_IL_Init (the interaction layer's, here as in
 * the assembly): the messages' states at 0C512H cleared, the layer
 * stopped.
 *
 * Can2_Drv_Service takes the request's service, or with 0 (from
 * Can2_Isr_Task, the interrupt's record at 0FAF4H) the one its +2 events
 * ask for: 1 a frame sent 0BH, 2 one received 0AH, 4 bus-off 0CH, 8 the
 * bus-off's end 0DH, the last of them winning. By can2_drv_state: 0
 * stopped takes only 1AH start (Can2_Drv_Start; to 20H); 20H online:
 * 1BH stop (Can2_Drv_Stop, to 0), 12H transmit and 13H queued transmit
 * (comm_can2_tx.c), 1CH the bus-off status (Can2_Drv_Get_BusOff), 0BH and
 * 0AH, 0CH bus-off (to 30H), 0DH only clears its event; 30H bus-off: 1BH,
 * 19H the objects set up again, 1CH, 0DH the bus back (to 20H), 0CH only
 * clears its event; anything else counted in can2_drv_err_cnt. Then, for
 * the interrupt's events, irq_evt_overrun bit 12 ORed with
 * irq_evt_pending's and that from irq_evt_enable's.
 *
 * Can2_Drv_Take_Pending: the highest bit of an object mask, its object's
 * index from the top (0 for none), the bit cleared through the mask table
 * at 0A2358H. Can2_Drv_Tx_Confirm (an object done sending, the interrupt's
 * mask at +4) tells the interaction layer 10H with the state 3, sent.
 * Can2_Drv_Rx_Indication (a received object, the mask at +6): the first
 * after the start tells the network management that the bus is up
 * (sched_flags2 bit 2, status 0EH); the frame's length and 8 bytes go to
 * the interaction layer as 0FH; the last object (15, the one with its own
 * mask) has its identifier kept in can2_last_obj_id and is acknowledged.
 * Can2_Drv_Bus_State: bus-off (3) or not (0) in can2_drv_bus_state, told
 * as status 11H. Each clears its event once its mask is empty.
 *
 * The events shared with the CAN interrupt are changed with it masked
 * (XP1IC.6), as in the assembly. All far; callers read the services'
 * RL4 (0) and the index; Can2_IL_Service (comm_can2_il.c) reads
 * Can2_Drv_Service's, which the assembly returned from RL6: the
 * handler's result where it set RL6, else the caller's R6 (a
 * `c166_regparam`). Replaces comm_ccp_2.a66, which named these the CCP's
 * connect, security and DAQ services.
 */
#include "tables.h"
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"
#include "asw/asw.h"
#include "asw/comm/comm.h"
#include "bits.h"

unsigned char Can2_Drv_Take_Pending(unsigned *w) __asm__("CAN2_DRV_TAKE_PENDING");
unsigned char Can2_Drv_Tx_Confirm(unsigned char *cmd) __asm__("CAN2_DRV_TX_CONFIRM");
unsigned char Can2_Drv_Rx_Indication(unsigned char *cmd) __asm__("CAN2_DRV_RX_INDICATION");
unsigned char Can2_Drv_Bus_State(unsigned char *cmd) __asm__("CAN2_DRV_BUS_STATE");

#define U8 ZS_U8
#define U16 ZS_U16
#define MASK() _putbit(0, XP1IC, 6)
#define UNMASK() _putbit(1, XP1IC, 6)
#define TXQ ((unsigned *)can2_txq_0___addr)                           /* the transmit queues' heads, 15 */
#define OBJ_DESC ((unsigned *)can2_obj_desc_0___addr)                      /* each object's descriptor */
#define DESC can2_drv_desc__near                           /* 0A2378H (DPP1), 10 bytes each */
/* the number of descriptors and messages, from where their tables end (data_0xa0500.a66) */
#define CAN2_N_DESC ((can2_msg_tab__near - can2_drv_desc__near) / 10U)
#define CAN2_N_MSG  ((can2_obj_data__near - can2_msg_tab__near) / 12U)
/* the RAM sized by them: one state byte per message from can2_msg_state_0_
   up to the next variable (8), one object per descriptor (CAN2 has 15). A
   message added in data_0xa0500.a66 without room for its state stops the
   build here: move the states to free RAM first (can-bus.md). */
typedef char can2_states_fit[CAN2_N_MSG <= can2_status_err_cnt__addr - can2_msg_state_0___addr ? 1 : -1];
typedef char can2_objects_fit[CAN2_N_DESC <= 15U ? 1 : -1];
#define BITS ((const unsigned *)can2_bit_clr_tab__near)                    /* 0A2358H, page 28H (DPP1) */
#define IND ((unsigned char *)can2_drv_ind__addr)
#define STATUS ((unsigned char *)can2_drv_status_ind__addr)

void Can2_Drv_Init(void)
{
    unsigned i, d = DESC, mask = 0;

    for (i = 0; i < 0x0F; i++)
        TXQ[i] = 0;
    for (i = 0; i < CAN2_N_DESC; i++) {
        unsigned k = ((*(const unsigned *)(d + 4) - 0xEE10U) & 0xF0) >> 4;

        OBJ_DESC[k] = d;
        d += 10;
        mask |= 1U << k;
    }
    ZS_U16(can2_obj_mask) = mask;
    ZS_U16(can2_drv_state) = 0;
}

void Can2_IL_Init(void)
{
    unsigned char i;

    for (i = 0; i < CAN2_N_MSG; i++)                    /* the states, one byte each from 0C512H */
        ((unsigned char *)can2_msg_state_0___addr)[i] = 0;
    ZS_U16(can2_il_state) = 0;
}

unsigned char Can2_Drv_Take_Pending(unsigned *w)
{
    unsigned x = *w;
    unsigned char i = x != 0 ? (unsigned char)__builtin_clz(x) : 0;

    MASK();
    *w &= BITS[i];
    UNMASK();
    return i;
}

unsigned char Can2_Drv_Tx_Confirm(unsigned char *cmd)
{
    unsigned char i;

    U8(can2_drv_ind) = 0x10;
    i = Can2_Drv_Take_Pending((unsigned *)(cmd + 4));
    U16(can2_drv_ind_desc) = OBJ_DESC[i];
    U8(can2_drv_ind_len) = 3;
    Can2_IL_Service(IND);
    MASK();
    if (*(unsigned *)(cmd + 4) == 0)
        cmd[2] &= 0xFE;
    UNMASK();
    return 0;
}

unsigned char Can2_Drv_Rx_Indication(unsigned char *cmd)
{
    unsigned char i;
    unsigned d;
    volatile unsigned char *obj;                            /* a CAN message object */

    if (!TST(sched_flags2, 2)) {
        _putbit(1, sched_flags2, 2);
        U8(can2_drv_status_ind) = 0x0E;
        Can2_Status_Dispatch(STATUS);
    }
    i = Can2_Drv_Take_Pending((unsigned *)(cmd + 6));
    U8(can2_drv_ind) = 0x0F;
    d = OBJ_DESC[i];
    obj = (volatile unsigned char *)*(unsigned *)(d + 4);
    U16(can2_drv_ind_desc) = d;
    U8(can2_drv_ind_len) = obj[6] >> 4;
    Mem_Copy((unsigned char *)can2_drv_ind__addr + 5, (const unsigned char *)obj + 7, 8);
    if (i == 0x0E) {
        U16(can2_last_obj_id) = ((volatile unsigned *)obj)[1];
        Can2_IL_Service(IND);
        ((volatile unsigned *)obj)[0] = 0x55DF;
        ((volatile unsigned *)obj)[0] = 0xFFFD;
    } else {
        Can2_IL_Service(IND);
    }
    MASK();
    if (*(unsigned *)(cmd + 6) == 0)
        cmd[2] &= 0xFD;
    UNMASK();
    return 0;
}

unsigned char Can2_Drv_Bus_State(unsigned char *cmd)
{
    U8(can2_drv_status_ind) = 0x11;
    MASK();
    if (cmd[2] & 4) {
        U8(can2_drv_bus_state) = 3;
        cmd[2] &= 0xFB;
    } else if (cmd[2] & 8) {
        U8(can2_drv_bus_state) = 0;
        cmd[2] &= 0xF7;
    } else {
        U8(can2_drv_err_cnt)++;
    }
    UNMASK();
    Can2_Status_Dispatch(STATUS);
    return 0;
}

unsigned char Can2_Drv_Service(unsigned char *cmd, unsigned r6 __attribute__((c166_regparam("R6"))))
{
    unsigned char op = cmd[0], r = op, res = (unsigned char)r6;

    if (op == 0) {
        if (cmd[2] & 4)
            r = 0x0C;
        if (cmd[2] & 2)
            r = 0x0A;
        if (cmd[2] & 1)
            r = 0x0B;
        if (cmd[2] & 8)
            r = 0x0D;
    }
    switch (U16(can2_drv_state)) {
    case 0:
        if (r == 0x1A) {
            U16(can2_drv_state) = 0x20;
            Can2_Drv_Start();
        } else {
            U8(can2_drv_err_cnt)++;
        }
        break;
    case 0x20:
        switch (r) {
        case 0x1B:
            U16(can2_drv_state) = 0;
            Can2_Drv_Stop(cmd);
            break;
        case 0x12: res = Can2_Drv_Transmit(cmd); break;
        case 0x13: res = Can2_Drv_Transmit_Queued(cmd); break;
        case 0x1C: res = Can2_Drv_Get_BusOff(cmd); break;
        case 0x0B: res = Can2_Drv_Tx_Confirm(cmd); break;
        case 0x0A: res = Can2_Drv_Rx_Indication(cmd); break;
        case 0x0C:
            U16(can2_drv_state) = 0x30;
            res = Can2_Drv_Bus_State(cmd);
            break;
        case 0x0D:
            MASK();
            cmd[2] &= 0xF7;
            UNMASK();
            break;
        default:
            U8(can2_drv_err_cnt)++;
            break;
        }
        break;
    case 0x30:
        switch (r) {
        case 0x1B:
            U16(can2_drv_state) = 0;
            Can2_Drv_Stop(cmd);
            break;
        case 0x19: Can2_Drv_Setup_Objects(); break;
        case 0x1C: res = Can2_Drv_Get_BusOff(cmd); break;
        case 0x0D:
            U16(can2_drv_state) = 0x20;
            res = Can2_Drv_Bus_State(cmd);
            break;
        case 0x0C:
            MASK();
            cmd[2] &= 0xFB;
            UNMASK();
            break;
        default:
            U8(can2_drv_err_cnt)++;
            break;
        }
        break;
    default:
        U8(can2_drv_err_cnt)++;
        break;
    }
    if (op == 0 && cmd[2] != 0) {
        if (TST(irq_evt_pending, 12))
            _putbit(1, irq_evt_overrun, 12);
        _putbit(TST(irq_evt_enable, 12), irq_evt_pending, 12);
    }
    return res;
}
