/*
 * The CCP's start (CCP_Init), its response dispatch (the slave's
 * responses 0EH/11H to the command state machine, 1DH-20H to the
 * programming service and the connect/security service, others counted
 * in ccp_c51a), the connect/security service's entry for the message at
 * 0FAF4H (L_A53AE, an entry of the CAN layer's callback table), and the
 * programming/DAQ service: started by 17H, then 18H (restart), 26H/27H
 * (a DTO or a block to send for DAQ list m[2], its descriptor from the
 * code flash's table at 63D2H + 12 k), 28H/29H (a received block and the
 * list's state, 0C512H + k), 10H/0FH (a list's state or block set
 * through the request's descriptor, the engine flags told when it has
 * an address); anything else counted in ccp_c511. Its result (the
 * connect/security service's, else 0) in RL4: that service returns RL6,
 * set on some of its paths only, so it gets the 0 the assembly had in
 * RL6 (a c166_regparam).
 *
 * All far. Callers read nothing afterwards beyond R6-R9
 * (tools/callers.py). Replaces comm_ccp.a66.
 */
#include <c166.h>
#include "zone_syms.h"

void CCP_Init(void) __asm__("CCP_INIT");
void L_A53AE(void) __asm__("L_A53AE");
void CCP_Resp_Dispatch(unsigned char *m) __asm__("CCP_RESP_DISPATCH");
unsigned char CCP_Svc_Prog_DAQ(unsigned char *m) __asm__("CCP_SVC_PROG_DAQ");

void CCP_Prog_State(void) __asm__("CCP_PROG_STATE");
void CCP_DAQ_Security(void) __asm__("CCP_DAQ_SECURITY");
void CCP_Reset_State(void) __asm__("CCP_RESET_STATE");
/* its result is RL6, which it sets on some paths only: the caller's
   otherwise, 0 in CCP_Svc_Prog_DAQ */
unsigned char CCP_Svc_Conn_Security(unsigned char *m, unsigned r6 __attribute__((c166_regparam("R6"))))
    __asm__("CCP_SVC_CONN_SECURITY");
/* the same, where the result isn't used */
void conn_security(unsigned char *m) __asm__("CCP_SVC_CONN_SECURITY");
void CCP_Cmd_StateMachine(unsigned char *m) __asm__("CCP_CMD_STATEMACHINE");
void CCP_Set_EngineFlags(unsigned char *m) __asm__("CCP_SET_ENGINEFLAGS");
void Move_xFF_items__from_PTR_R12_to_PTR_R13(unsigned char *dst, const unsigned char *src, unsigned n)
    __asm__("MOVE_XFF_ITEMS__FROM_PTR_R12_TO_PTR_R13");

#define U8(n) ZS_U8(n)
#define U16(n) ZS_U16(n)
#define W(a) (*(unsigned *)(a))
#define AT(n) ((unsigned char *)n##__addr)
#define DESC(k) (*(const unsigned *)(0x63D2U + 12U * (k)))       /* page 28H, DPP1 */
#define LIST_ST(k) (((unsigned char *)0xC512U)[k])
#define BLK_LEN(k) (((unsigned char *)0xD79AU)[10U * (k)])
#define BLK(k) ((unsigned char *)0xD79BU + 10U * (k))
#define move Move_xFF_items__from_PTR_R12_to_PTR_R13

void CCP_Init(void)
{
    CCP_Prog_State();
    CCP_DAQ_Security();
    CCP_Reset_State();
}

void L_A53AE(void)
{
    conn_security((unsigned char *)0xFAF4U);
}

void CCP_Resp_Dispatch(unsigned char *m)
{
    switch (m[0]) {
    case 0x11:
    case 0x0E:
        U8(ccp_d7be) = 0x16;
        U8(ccp_d7c0) = m[0] == 0x11 ? m[2] : 0x50;
        CCP_Cmd_StateMachine(AT(ccp_d7be));
        break;
    case 0x1D:
    case 0x1E:
        U8(ccp_d7bc) = m[0] == 0x1D ? 0x17 : 0x18;
        CCP_Svc_Prog_DAQ(AT(ccp_d7bc));
        U8(ccp_d7b8) = m[0] == 0x1D ? 0x1A : 0x1B;
        conn_security(AT(ccp_d7b8));
        break;
    case 0x1F:
        U8(ccp_d7b8) = 0x19;
        conn_security(AT(ccp_d7b8));
        break;
    case 0x20:
        U8(ccp_d7b8) = 0x1C;
        conn_security(AT(ccp_d7b8));
        m[2] = U8(ccp_d7ba);
        break;
    default:
        U8(ccp_c51a)++;
        break;
    }
}

/* the request's list descriptor (its +6 through the request's +2), read
   again each time as the assembly does */
#define RDESC(m) ((const unsigned char *)W(W((m) + 2) + 6))

/* a list's state change told to the engine flags, when its descriptor
   has an address */
static void tell(unsigned char *m, unsigned char k, unsigned char what)
{
    const unsigned char *d = RDESC(m);

    if (W(d + 4) == 0 && W(d + 6) == 0)
        return;
    U8(ccp_d794) = what;
    U8(ccp_d796) = k;
    CCP_Set_EngineFlags(AT(ccp_d794));
}

unsigned char CCP_Svc_Prog_DAQ(unsigned char *m)
{
    unsigned char r = 0, k;

    if (U16(ccp_prog_state_D798) == 0) {
        if (m[0] == 0x17)
            U16(ccp_prog_state_D798) = 0x20;
        else
            U8(ccp_c511)++;
        return 0;
    }
    if (U16(ccp_prog_state_D798) != 0x20) {
        U8(ccp_c511)++;
        return 0;
    }
    switch (m[0]) {
    case 0x18:
        CCP_Prog_State();
        break;
    case 0x26: {
        unsigned char *q;

        U8(ccp_e1a8) = 0x13;
        U16(ccp_e1aa) = DESC(m[2]);
        U8(ccp_e1ac) = m[3];
        U16(ccp_e1ae) = W(m + 4);
        q = (unsigned char *)W(m + 4);
        if (q[2] == 1) {
            W(W(m + 4) + 0x0C) = W(U16(ccp_e1aa));
            W(W(m + 4) + 0x0E) = W(U16(ccp_e1aa) + 2);
        }
        r = CCP_Svc_Conn_Security(AT(ccp_e1a8), 0);
        break;
    }
    case 0x27:
        k = m[2];
        LIST_ST(k) = 4;
        U8(ccp_e1a8) = 0x12;
        U16(ccp_e1aa) = DESC(k);
        U8(ccp_e1ac) = m[3];
        move((unsigned char *)0xE1ADU, m + 4, m[3]);
        r = CCP_Svc_Conn_Security(AT(ccp_e1a8), 0);
        break;
    case 0x28:
        k = m[2];
        if (LIST_ST(k) == 0) {
            U8(ccp_c511)++;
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
        U8(ccp_c511)++;
        break;
    }
    return r;
}
