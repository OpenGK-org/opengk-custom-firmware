/*
 * The CCP's command side: the byte copy (Move_xFF_items...: n bytes from
 * R13 to R12), the state reset, the command entry (connect 2CH,
 * disconnect 2DH), the command state machine (ccp_session_state 0, 10H
 * connected, 20H unlocked, 30H the session's end: the slave's responses
 * 16H/2AH/2DH/2FH, the seed/key bytes at 0C508H + n and their
 * thresholds through Check_Threshold_a6580, the code flash's constants
 * at 0A2430H-0A2432H through DPP1), the response parser (ccp_d750) and
 * the engine flags' state machine (ccp_d752: 14H/15H call the DAQ list's
 * callback from the code flash's table at 63CCH + 12 k, a far pointer, as
 * Push_To_System_Stack did with R5:R4), the session's timeout (L_A64C6,
 * an entry of the CAN layer's callback table) and the command's
 * submission to both.
 *
 * The 26 bytes after CCP_Set_EngineFlags (0A6498H: a countdown of
 * ccp_c507 that sends 2FH 8CH) have no label and nothing reaches them;
 * they are left out. All far. Callers read nothing afterwards beyond
 * R6-R9 (tools/callers.py). Replaces comm_ccp_3.a66.
 */
#include <c166.h>
#include "zone_syms.h"

void Move_xFF_items__from_PTR_R12_to_PTR_R13(unsigned char *dst, const unsigned char *src, unsigned n)
    __asm__("MOVE_XFF_ITEMS__FROM_PTR_R12_TO_PTR_R13");
void Move_xFF_items__from_PTR_R12_to_PTR_R13_5F1C(unsigned char *dst, const unsigned char *src, unsigned n)
    __asm__("MOVE_XFF_ITEMS__FROM_PTR_R12_TO_PTR_R13_5F1C");
void CCP_Reset_State(void) __asm__("CCP_RESET_STATE");
void CCP_Cmd_Entry(unsigned which) __asm__("CCP_CMD_ENTRY");
void CCP_Cmd_StateMachine(unsigned char *m) __asm__("CCP_CMD_STATEMACHINE");
void CCP_Parse_Cmd(unsigned char *m) __asm__("CCP_PARSE_CMD");
void CCP_Set_EngineFlags(unsigned char *m) __asm__("CCP_SET_ENGINEFLAGS");
void L_A64C6(void) __asm__("L_A64C6");
void CCP_Submit_Cmd(unsigned char cmd) __asm__("CCP_SUBMIT_CMD");

void CCP_Resp_Dispatch(unsigned char *m) __asm__("CCP_RESP_DISPATCH");
void CCP_Session_Ctl(void) __asm__("CCP_SESSION_CTL");
void CCP_Session_Ctl_2(void) __asm__("CCP_SESSION_CTL_2");
void CCP_Set_Flags_2(void) __asm__("CCP_SET_FLAGS_2");
unsigned char CCP_Svc_Prog_DAQ(unsigned char *m) __asm__("CCP_SVC_PROG_DAQ");
void Check_Threshold_a6580(unsigned char *p) __asm__("CHECK_THRESHOLD_A6580");
void Init_CommObj_States(void) __asm__("INIT_COMMOBJ_STATES");
void Init_KeyBuf_c508(void) __asm__("INIT_KEYBUF_C508");
void KWP_Build_NegResponse(void) __asm__("KWP_BUILD_NEGRESPONSE");
void Tail_f0a6818_5b8(void) __asm__("TAIL_F0A6818_5B8");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define U8(n) ZS_U8(n)
#define U16(n) ZS_U16(n)
#define AT(n) ((unsigned char *)n##__addr)
#define FLAGS ccp_engine_flags
#define STATE U16(ccp_session_state)
#define ERR U8(ccp_cmd_err_cnt)
#define KEY(i) (((unsigned char *)0xC508U)[i])
#define C2430(i) (*(const unsigned char *)(0x6430U + (i)))       /* page 28H, DPP1 */

typedef void (*cb_fn)(void);
#define DAQ_CB(k) ((cb_fn)((unsigned long)*(const unsigned *)(0x63CEU + 12U * (k)) << 16 | \
                           *(const unsigned *)(0x63CCU + 12U * (k))))

static void copy(unsigned char *dst, const unsigned char *src, unsigned n)
{
    while (n-- != 0)
        *dst++ = *src++;
}

void Move_xFF_items__from_PTR_R12_to_PTR_R13(unsigned char *dst, const unsigned char *src, unsigned n)
{
    copy(dst, src, n);
}

void Move_xFF_items__from_PTR_R12_to_PTR_R13_5F1C(unsigned char *dst, const unsigned char *src, unsigned n)
{
    copy(dst, src, n);
}

void CCP_Reset_State(void)
{
    U16(ccp_d750) = 0;
    U16(ccp_d752) = 0;
    STATE = 0;
    FLAGS &= ~((1U << 10) | (1U << 11) | (1U << 12));
    U16(ccp_d756) = 0;
    U8(ccp_c506) = 0;
    U8(ccp_c505) = 0;
    ERR = 0;
    Tail_f0a6818_5b8();
}

void CCP_Cmd_Entry(unsigned which)
{
    if (which > 1)
        return;
    U8(ccp_d770) = which == 0 ? 0x2C : 0x2D;
    CCP_Cmd_StateMachine(AT(ccp_d770));
}

/* unlocked: the key accepted */
static void unlocked(_Bool flags2)
{
    _putbit(1, FLAGS, 13);
    _putbit(0, FLAGS, 10);
    if (flags2 && TST(FLAGS, 14))
        CCP_Set_Flags_2();
    STATE = 0x20;
}

void CCP_Cmd_StateMachine(unsigned char *m)
{
    unsigned char k = m[2];

    switch (STATE) {
    case 0:
        if (m[0] != 0x2C) {
            ERR++;
            break;
        }
        U8(ccp_d74c) = 0x1D;
        CCP_Resp_Dispatch(AT(ccp_d74c));
        CCP_Submit_Cmd(0x6F);
        U8(ccp_c50f) = 0;
        U8(ccp_c50b) = 0;
        _putbit(0, FLAGS, 13);
        ((unsigned char *)0xC50CU)[0] = 0;
        ((unsigned char *)0xC50CU)[1] = 0;
        Init_KeyBuf_c508();
        _putbit(0, FLAGS, 14);
        U8(ccp_c50e) = 0;
        U8(ccp_c507) = C2430(0);
        _putbit(1, FLAGS, 10);
        STATE = 0x10;
        break;
    case 0x10:
        switch (m[0]) {
        case 0x2A:
            if (k == C2430(2)) {
                if (m[3] == 0x67) {
                    U8(ccp_c50a) = 0x67;
                    unlocked(1);
                }
            } else if (m[3] == 0x64) {
                KEY(k) = 0x64;
                unlocked(1);
            } else if (m[3] == 0x65) {
                if (KEY(k) == 0xFF) {
                    KEY(k) = 0x65;
                    Check_Threshold_a6580((unsigned char *)0xC50CU + k);
                }
            } else {
                ERR++;
            }
            break;
        case 0x16:
            if (k == 0x50)
                unlocked(1);
            else if (k == 3)
                CCP_Session_Ctl();
            else
                ERR++;
            break;
        case 0x2D:
            CCP_Session_Ctl_2();
            break;
        case 0x2F:
            if (k == 0x8C)
                unlocked(0);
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
                U8(ccp_c50e) = 0;
                CCP_Session_Ctl();
            } else if (k != 0x50) {
                ERR++;
            }
            break;
        case 0x2D:
            CCP_Session_Ctl_2();
            break;
        case 0x2A:
            if (k == C2430(2)) {
                if (m[3] == 0x67) {
                    if (TST(FLAGS, 14))
                        CCP_Set_Flags_2();
                    U8(ccp_c50e) = 0;
                    if (U8(ccp_c50a) != 0x67)
                        U8(ccp_c50a) = 0x67;
                } else if (m[3] == 0x66) {
                    if (U8(ccp_c50a) != 0x66 && ++U8(ccp_c50e) >= C2430(1)) {
                        U8(ccp_c50a) = 0x66;
                        Check_Threshold_a6580((unsigned char *)0xC50BU);
                    }
                } else {
                    ERR++;
                }
            } else if (m[3] == 0x64) {
                KEY(k) = 0x64;
                if (TST(FLAGS, 14))
                    CCP_Set_Flags_2();
            } else if (m[3] == 0x65) {
                if (KEY(k) != 0x65) {
                    KEY(k) = 0x65;
                    Check_Threshold_a6580((unsigned char *)0xC50CU + k);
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
            CCP_Submit_Cmd(0x6F);
            STATE = TST(FLAGS, 13) ? 0x20 : 0x10;
            break;
        case 0x2D:
            _putbit(0, FLAGS, 14);
            Check_Threshold_a6580((unsigned char *)0xC50FU);
            CCP_Session_Ctl_2();
            break;
        case 0x2F:
            if (k == 0x8C) {
                _putbit(1, FLAGS, 13);
                _putbit(0, FLAGS, 10);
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

void CCP_Parse_Cmd(unsigned char *m)
{
    if (U16(ccp_d750) == 0) {
        if (m[0] == 0x22 && m[2] == 0x6F)
            U16(ccp_d750) = 0x20;
        else
            U8(ccp_c505)++;
        return;
    }
    if (U16(ccp_d750) != 0x20) {
        U8(ccp_c505)++;
        return;
    }
    switch (m[0]) {
    case 0x22:
        if (m[2] == 0x6E)
            U16(ccp_d750) = 0;
        else if (m[2] != 0x70 && m[2] != 0x6F)
            U8(ccp_c505)++;
        break;
    case 0x2F:
    case 0x2B:
    case 0x23:
        break;
    default:
        U8(ccp_c505)++;
        break;
    }
}

/* the engine flags' session on: 6FH acknowledged */
static void flags_on(void)
{
    _putbit(0, FLAGS, 15);
    _putbit(1, FLAGS, 11);
}

void CCP_Set_EngineFlags(unsigned char *m)
{
    switch (U16(ccp_d752)) {
    case 0:
        if (m[0] == 0x22 && m[2] == 0x6F) {
            flags_on();
            U16(ccp_d752) = 0x20;
        } else {
            U8(ccp_c506)++;
        }
        break;
    case 0x20:
        switch (m[0]) {
        case 0x22:
            if (m[2] == 0x6E) {
                _putbit(0, FLAGS, 11);
                U16(ccp_d752) = 0;
            } else if (m[2] == 0x70) {
                _putbit(0, FLAGS, 11);
                U16(ccp_d752) = 0x30;
            } else {
                U8(ccp_c506)++;
            }
            break;
        case 0x15:
        case 0x14:
            DAQ_CB(m[2])();
            break;
        case 0x30:
            if (m[2] == 0x96) {
                KWP_Build_NegResponse();
                CCP_Svc_Prog_DAQ((unsigned char *)ccp_svc_cmd__addr);
            } else {
                U8(ccp_c506)++;
            }
            break;
        default:                                    /* 2FH too */
            U8(ccp_c506)++;
            break;
        }
        break;
    case 0x30:
        if (m[0] == 0x22 && m[2] == 0x6E) {
            U16(ccp_d752) = 0;
        } else if (m[0] == 0x22 && m[2] == 0x6F) {
            flags_on();
            Init_CommObj_States();
            U16(ccp_d752) = 0x20;
        } else {
            U8(ccp_c506)++;
        }
        break;
    default:
        U8(ccp_c506)++;
        break;
    }
}

void L_A64C6(void)
{
    if (!TST(FLAGS, 12))
        return;
    if (U16(ccp_d756) != 0) {
        U16(ccp_d756)--;
        return;
    }
    _putbit(0, FLAGS, 12);
    U8(ccp_d74c) = 0x1F;
    CCP_Resp_Dispatch(AT(ccp_d74c));
}

void CCP_Submit_Cmd(unsigned char cmd)
{
    U8(ccp_d76c) = 0x22;
    U8(ccp_d76e) = cmd;
    CCP_Set_EngineFlags(AT(ccp_d76c));
    U8(ccp_d760) = 0x22;
    U8(ccp_d762) = cmd;
    CCP_Parse_Cmd(AT(ccp_d760));
}
