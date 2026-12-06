/*
 * The CCP's connection and DAQ services: CCP_Svc_Conn_Security (the
 * command's operation, or with 0 the one its byte 2's flags ask for: 4
 * START_STOP 0CH, 2 0AH, 1 0BH, 8 0DH, the last of them winning; by
 * ccp_security_state: 0 takes only CONNECT 1AH (the objects armed,
 * state 20H); 20H the services (1BH DISCONNECT, back to 0; GET_SEED,
 * UNLOCK, the calibration page; 0BH, 0AH; 0CH to 30H; 0DH clears flag 8);
 * 30H DAQ running (1BH; 19H MOVE rebuilds the objects; the calibration
 * page; 0DH back to 20H; 0CH clears flag 4); anything else counted in
 * ccp_security_err_cnt; then, for a flagged command, can_sched_flags1
 * bit 12 ORed with can_sched_flags0's and that from can_sched_flags2's),
 * CCP_Lookup_DaqObject_Idx (the highest bit of the word at R12: its index
 * from the top, 0 for none, the bit cleared through the mask table at
 * 6358H, page 28H), CCP_Daq_SetPtr_0x0b, CCP_Daq_Prepare_0x0a and
 * CCP_Daq_StartStop_0x0c (their programming requests at 0E156H and
 * responses at 0E164H; the command's flags cleared once done).
 *
 * The flags shared with the CAN interrupt are changed with it masked
 * (XP1IC.6), as in the assembly. All far; callers read the DAQ services'
 * RL4 (0) and the index; CCP_Svc_Prog_DAQ (comm_ccp.c) reads
 * CCP_Svc_Conn_Security's, which the assembly returned from RL6: the
 * handler's result where it set RL6, else the caller's R6 (a
 * `c166_regparam`). Replaces comm_ccp_2.a66.
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"

unsigned char CCP_Svc_Conn_Security(unsigned char *cmd, unsigned r6 __attribute__((c166_regparam("R6"))))
    __asm__("CCP_SVC_CONN_SECURITY");
unsigned char CCP_Lookup_DaqObject_Idx(unsigned *w) __asm__("CCP_LOOKUP_DAQOBJECT_IDX");
unsigned char CCP_Daq_SetPtr_0x0b(unsigned char *cmd) __asm__("CCP_DAQ_SETPTR_0X0B");
unsigned char CCP_Daq_Prepare_0x0a(unsigned char *cmd) __asm__("CCP_DAQ_PREPARE_0X0A");
unsigned char CCP_Daq_StartStop_0x0c(unsigned char *cmd) __asm__("CCP_DAQ_STARTSTOP_0X0C");

void CAN_wipe_recurring_msg_obj_from_buffer_(unsigned char *rec) __asm__("CAN_WIPE_RECURRING_MSG_OBJ_FROM_BUFFER_");
void CCP_Connect_ArmCanObjects(void) __asm__("CCP_CONNECT_ARMCANOBJECTS");
void CCP_Rebuild_CanDaqObjects(void) __asm__("CCP_REBUILD_CANDAQOBJECTS");
unsigned char CCP_GetSeed_0x12(unsigned char *cmd) __asm__("CCP_GETSEED_0X12");
unsigned char CCP_Unlock_0x13(unsigned char *cmd) __asm__("CCP_UNLOCK_0X13");
unsigned char CCP_GetCalPageStatus_0x1c(unsigned char *cmd) __asm__("CCP_GETCALPAGESTATUS_0X1C");
void CCP_Resp_Dispatch(unsigned char *m) __asm__("CCP_RESP_DISPATCH");
unsigned char CCP_Svc_Prog_DAQ(unsigned char *m) __asm__("CCP_SVC_PROG_DAQ");
void Move_xFF_items__from_PTR_R12_to_PTR_R13(unsigned char *dst, const volatile unsigned char *src, unsigned n)
    __asm__("MOVE_XFF_ITEMS__FROM_PTR_R12_TO_PTR_R13");

#define U8 ZS_U8
#define U16 ZS_U16
#define TST(w, n) (((w) & (1U << (n))) != 0)
#define MASK() _putbit(0, XP1IC, 6)
#define UNMASK() _putbit(1, XP1IC, 6)
#define DAQ_PTR ((unsigned *)0xE18AU)
#define BITS ((const unsigned *)0x6358U)                    /* 0A2358H, page 28H (DPP1) */
#define PROG ((unsigned char *)ccp_e156__addr)
#define RESP ((unsigned char *)ccp_e164__addr)

unsigned char CCP_Lookup_DaqObject_Idx(unsigned *w)
{
    unsigned x = *w;
    unsigned char i = x != 0 ? (unsigned char)__builtin_clz(x) : 0;

    MASK();
    *w &= BITS[i];
    UNMASK();
    return i;
}

unsigned char CCP_Daq_SetPtr_0x0b(unsigned char *cmd)
{
    unsigned char i;

    U8(ccp_e156) = 0x10;
    i = CCP_Lookup_DaqObject_Idx((unsigned *)(cmd + 4));
    U16(ccp_e158) = DAQ_PTR[i];
    U8(ccp_e15a) = 3;
    CCP_Svc_Prog_DAQ(PROG);
    MASK();
    if (*(unsigned *)(cmd + 4) == 0)
        cmd[2] &= 0xFE;
    UNMASK();
    return 0;
}

unsigned char CCP_Daq_Prepare_0x0a(unsigned char *cmd)
{
    unsigned char i;
    unsigned d;
    volatile unsigned char *obj;                            /* a CAN message object */

    if (!TST(sched_flags2, 2)) {
        _putbit(1, sched_flags2, 2);
        U8(ccp_e164) = 0x0E;
        CCP_Resp_Dispatch(RESP);
    }
    i = CCP_Lookup_DaqObject_Idx((unsigned *)(cmd + 6));
    U8(ccp_e156) = 0x0F;
    d = DAQ_PTR[i];
    obj = (volatile unsigned char *)*(unsigned *)(d + 4);
    U16(ccp_e158) = d;
    U8(ccp_e15a) = obj[6] >> 4;
    Move_xFF_items__from_PTR_R12_to_PTR_R13((unsigned char *)ccp_e156__addr + 5, obj + 7, 8);
    if (i == 0x0E) {
        U16(ccp_fafc) = ((volatile unsigned *)obj)[1];
        CCP_Svc_Prog_DAQ(PROG);
        ((volatile unsigned *)obj)[0] = 0x55DF;
        ((volatile unsigned *)obj)[0] = 0xFFFD;
    } else {
        CCP_Svc_Prog_DAQ(PROG);
    }
    MASK();
    if (*(unsigned *)(cmd + 6) == 0)
        cmd[2] &= 0xFD;
    UNMASK();
    return 0;
}

unsigned char CCP_Daq_StartStop_0x0c(unsigned char *cmd)
{
    U8(ccp_e164) = 0x11;
    MASK();
    if (cmd[2] & 4) {
        U8(ccp_daq_enable_flag) = 3;
        cmd[2] &= 0xFB;
    } else if (cmd[2] & 8) {
        U8(ccp_daq_enable_flag) = 0;
        cmd[2] &= 0xF7;
    } else {
        U8(ccp_security_err_cnt)++;
    }
    UNMASK();
    CCP_Resp_Dispatch(RESP);
    return 0;
}

unsigned char CCP_Svc_Conn_Security(unsigned char *cmd, unsigned r6 __attribute__((c166_regparam("R6"))))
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
    switch (U16(ccp_security_state)) {
    case 0:
        if (r == 0x1A) {
            U16(ccp_security_state) = 0x20;
            CCP_Connect_ArmCanObjects();
        } else {
            U8(ccp_security_err_cnt)++;
        }
        break;
    case 0x20:
        switch (r) {
        case 0x1B:
            U16(ccp_security_state) = 0;
            CAN_wipe_recurring_msg_obj_from_buffer_(cmd);
            break;
        case 0x12: res = CCP_GetSeed_0x12(cmd); break;
        case 0x13: res = CCP_Unlock_0x13(cmd); break;
        case 0x1C: res = CCP_GetCalPageStatus_0x1c(cmd); break;
        case 0x0B: res = CCP_Daq_SetPtr_0x0b(cmd); break;
        case 0x0A: res = CCP_Daq_Prepare_0x0a(cmd); break;
        case 0x0C:
            U16(ccp_security_state) = 0x30;
            res = CCP_Daq_StartStop_0x0c(cmd);
            break;
        case 0x0D:
            MASK();
            cmd[2] &= 0xF7;
            UNMASK();
            break;
        default:
            U8(ccp_security_err_cnt)++;
            break;
        }
        break;
    case 0x30:
        switch (r) {
        case 0x1B:
            U16(ccp_security_state) = 0;
            CAN_wipe_recurring_msg_obj_from_buffer_(cmd);
            break;
        case 0x19: CCP_Rebuild_CanDaqObjects(); break;
        case 0x1C: res = CCP_GetCalPageStatus_0x1c(cmd); break;
        case 0x0D:
            U16(ccp_security_state) = 0x20;
            res = CCP_Daq_StartStop_0x0c(cmd);
            break;
        case 0x0C:
            MASK();
            cmd[2] &= 0xFB;
            UNMASK();
            break;
        default:
            U8(ccp_security_err_cnt)++;
            break;
        }
        break;
    default:
        U8(ccp_security_err_cnt)++;
        break;
    }
    if (op == 0 && cmd[2] != 0) {
        if (TST(can_sched_flags0, 12))
            _putbit(1, can_sched_flags1, 12);
        _putbit(TST(can_sched_flags2, 12), can_sched_flags0, 12);
    }
    return res;
}
