/*
 * The CCP and KWP message building: the DAQ DTOs (CCP_DAQ_BuildDTO: the
 * list k's CAN objects, 12 bytes each from the code flash's table at
 * 6436H + 6 k (+0 the first, +2 their count, +3 the service's parameter,
 * +4 the overrun flag), each free one (+0BH state 3) filled from the next
 * ODT (its number and the bytes at its seven addresses), linked to the
 * previous (+0) and marked to send (5); the list terminated, flagged +2
 * bit 7 when ODTs remain, and passed to the CCP service, or the DAQ
 * overrun error frame when no object is free; the ODTs left in RL4); the
 * CAN message objects' states reset; the negative response; the
 * checksum when the session asks for it; and the CAN layer's callbacks
 * (L_A65BE ... L_A664A, entries of the tables at 0A22B0H-0A2408H): the
 * CRO copied from the received message at 0D740H for CCP_Dispatch, the scheduler
 * flags, the transport layer's receive and send, the CCP connect.
 *
 * All far. Callers read nothing afterwards beyond R6-R9 and RL4
 * (tools/callers.py; "R7 on entry" of CCP_DAQ_BuildDTO is its push).
 * Replaces comm_build.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "boot_syms.h"
#include "asw/comm/comm.h"

void L_A65BE(void) __asm__("L_A65BE");
void L_A6626(void) __asm__("L_A6626");
void L_A6632(void) __asm__("L_A6632");
void L_A663A(void) __asm__("L_A663A");
void L_A6642(void) __asm__("L_A6642");
void L_A664A(void) __asm__("L_A664A");
void CCP_Init_Working_Page(void) __asm__("CCP_INIT_WORKING_PAGE");

/* the bootloader's transport layer (bootloader.a66 or its C, addresses from its link) */
typedef void (*tp_fn)(unsigned char obj);
#define CommObj_Tp_TxStateMachine ((tp_fn)(unsigned long)COMMOBJ_TP_TXSTATEMACHINE__addr)   /* C since 2026-12-09 */
#define CommObj_Tp_OnRxFrame ((tp_fn)(unsigned long)COMMOBJ_TP_ONRXFRAME__addr)   /* C since 2026-12-09 */

#define U8(n) ZS_U8(n)
#define U16(n) ZS_U16(n)
#define B(a) (*(unsigned char *)(a))
#define MSG ((unsigned char *)ccp_svc_cmd__addr)            /* 0D740H */
#define DAQ(k, i) (*(const unsigned char *)(0x6436U + 6U * (k) + (i)))  /* page 28H, DPP1 */
#define DAQ_OBJ(k) (*(const unsigned *)(0x6436U + 6U * (k)))
#define OBJ_LINK(o) (*(unsigned *)(o))
#define OBJ_STATE(o) B((o) + 0x0B)

/* sched_flags2 bit n, and the CAN scheduler's bit 13 moved on */
static inline __attribute__((always_inline)) void sched(unsigned n)
{
    sched_flags2 |= 1U << n;
    if (can_sched_flags0 & 0x2000)                  /* BOR */
        can_sched_flags1 |= 0x2000;
    _putbit((can_sched_flags2 & 0x2000) != 0, can_sched_flags0, 13);
}

void Call_Init_CommObj_States(void)
{
    Init_CommObj_States();
}

void L_A65BE(void)
{
    U8(ccp_svc_cmd) = 0x28;
    U8(ccp_svc_param) = 0;
    CCP_Svc_Prog_DAQ(MSG);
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

void L_A6626(void)
{
    sched(1);
}

void L_A6632(void)
{
    CommObj_Tp_TxStateMachine(0);
}

void L_A663A(void)
{
    CommObj_Tp_OnRxFrame(1);
}

void L_A6642(void)
{
    CommObj_Tp_OnRxFrame(2);
}

void L_A664A(void)
{
    U8(g_d768) = 0x30;
    U8(g_d76a) = 0x96;
    CCP_Set_EngineFlags((unsigned char *)g_d768__addr);
}

unsigned char CCP_DAQ_BuildDTO(const unsigned char *odt, unsigned k, unsigned n)
{
    unsigned obj, o;
    unsigned char cnt;

    if (!(ccp_engine_flags & (1U << 11)))
        return (unsigned char)n;
    obj = DAQ_OBJ(k);
    cnt = DAQ(k, 2);
    while (cnt != 0 && OBJ_STATE(obj) != 3) {
        cnt--;
        obj += 12;
    }
    if (cnt != 0) {
        U8(ccp_svc_cmd) = 0x26;
        U8(ccp_svc_param) = DAQ(k, 3);
        U16(ccp_rx_0) = obj;
        for (o = obj; cnt != 0 && n != 0; o += 12, cnt--) {
            unsigned char *d;
            const unsigned *a;
            unsigned char i;

            if (OBJ_STATE(o) != 3)
                continue;
            B(o + 2) = 0;
            OBJ_STATE(o) = 5;
            d = (unsigned char *)(o + 3);
            *d++ = odt[1];
            a = (const unsigned *)(odt + 2);
            for (i = 0; i < 7; i++)
                *d++ = B(a[i]);
            OBJ_LINK(obj) = o;
            obj = o;
            odt += 16;
            n--;
        }
        OBJ_LINK(obj) = 0;
        cnt = DAQ(k, 4);
        if (n != 0 && cnt != 0)
            B(obj + 2) |= 0x80;
        CCP_Svc_Prog_DAQ(MSG);
    }
    if (n != 0 && cnt == 0) {
        /* the DAQ overrun: the error frame at 0E01AH */
        U16(ccp_dto_err0) = 0;
        U8(ccp_dto_err2) = 1;
        U8(ccp_dto_err3) = 0xFE;
        U8(ccp_dto_err4) = 1;
        U8(ccp_dto_err5) = 0;
        U8(ccp_dto_err6) = odt[1];
        U8(ccp_dto_err7) = 0x44;
        U8(ccp_dto_err8) = 0x45;
        U8(ccp_dto_err9) = 0x41;
        U8(ccp_dto_err10) = 0x44;
        U8(ccp_dto_err11) = 5;
        U8(ccp_svc_cmd) = 0x26;
        U8(ccp_svc_param) = 3;
        U16(ccp_rx_0) = ccp_dto_err0__addr;
        CCP_Svc_Prog_DAQ(MSG);
    }
    return (unsigned char)n;
}

static void states(unsigned a, unsigned char n)
{
    for (; n != 0; n--, a += 12)
        OBJ_STATE(a) = 3;
}

void Init_CommObj_States(void)
{
    states(0xE02A, 0x10);
    states(0xE0EA, 8);
    states(0xE14A, 1);
}

void KWP_Build_NegResponse(void)
{
    U8(ccp_svc_cmd) = 0x26;
    U8(ccp_svc_param) = 3;
    U16(ccp_rx_0) = kwp_nrsp0__addr;
    U16(kwp_nrsp0) = 0;
    U8(kwp_nrsp_len) = 1;
    U8(kwp_nrsp_pad) = U8(ccp_dto_pid);
    U8(kwp_nrsp_nrc) = U8(ccp_dto_err);
    U8(kwp_nrsp_cmd) = U8(ccp_dto_ctr);
    U8(kwp_nrsp_status) = U8(ccp_dto_3);
    U8(kwp_nrsp_addr_lo) = U8(ccp_dto_4);
    U8(kwp_nrsp_addr_hi) = U8(ccp_dto_5);
    U8(kwp_nrsp_cnt_lo) = U8(ccp_dto_6);
    U8(kwp_nrsp_cnt_hi) = U8(ccp_dto_7);
    U8(kwp_nrsp_end) = 5;
}

void CCP_Init_Working_Page(void)
{
    if (!(U16(bl_selftest) & 0x4000))
        CCP_Copy_Ref_Page();
}
