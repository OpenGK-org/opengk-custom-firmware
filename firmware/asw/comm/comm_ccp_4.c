/*
 * The CCP session's start and end: the key buffer at 0C508H (three bytes
 * 0FFH), the session's flags (ccp_engine_flags bits 10, 12, 14), its
 * state word, the commands it submits (70H, 6EH) and the responses it
 * parses; and a counter's step: the byte at R12 advanced by the code
 * flash's step at 0A2433H while it stays within the limit at 0A2434H
 * (a signed word compare, as the assembly).
 *
 * All far. Callers read nothing afterwards beyond R6-R9 (tools/callers.py).
 * Replaces comm_ccp_4.a66.
 */
#include <c166.h>
#include "zone_syms.h"

void Init_KeyBuf_c508(void) __asm__("INIT_KEYBUF_C508");
void CCP_Session_Ctl(void) __asm__("CCP_SESSION_CTL");
void CCP_Session_Ctl_2(void) __asm__("CCP_SESSION_CTL_2");
void Check_Threshold_a6580(unsigned char *p) __asm__("CHECK_THRESHOLD_A6580");
void CCP_Set_Flags_2(void) __asm__("CCP_SET_FLAGS_2");
void CCP_Submit_Cmd(unsigned char cmd) __asm__("CCP_SUBMIT_CMD");
void CCP_Resp_Dispatch(unsigned char *msg) __asm__("CCP_RESP_DISPATCH");
void CCP_Parse_Cmd(unsigned char *msg) __asm__("CCP_PARSE_CMD");

/* the code flash's constants at 0A2433H/0A2434H, through DPP1 (page 28H) */
#define STEP  (*(const unsigned char *)0x6433U)
#define LIMIT (*(const unsigned char *)0x6434U)
#define KEYBUF ((unsigned char *)0xC508U)
#define CTR ((unsigned char *)0xC50FU)

void Init_KeyBuf_c508(void)
{
    unsigned char i;

    for (i = 0; i < 3; i++)
        KEYBUF[i] = 0xFF;
}

void CCP_Session_Ctl(void)
{
    _putbit(1, ccp_engine_flags, 12);
    ZS_U16(ccp_d756) = 1;
    CCP_Submit_Cmd(0x70);
    Init_KeyBuf_c508();
    _putbit(1, ccp_engine_flags, 14);
    ZS_U16(ccp_session_state) = 0x30;
}

void CCP_Session_Ctl_2(void)
{
    ZS_U8(ccp_d74c) = 0x1E;
    CCP_Resp_Dispatch((unsigned char *)ccp_d74c__addr);
    _putbit(0, ccp_engine_flags, 10);
    CCP_Submit_Cmd(0x6E);
    if (ccp_engine_flags & (1U << 14)) {
        Check_Threshold_a6580(CTR);
        _putbit(0, ccp_engine_flags, 14);
    }
    ZS_U16(ccp_session_state) = 0;
}

void Check_Threshold_a6580(unsigned char *p)
{
    if ((int)*p <= (int)((unsigned)LIMIT - STEP))
        *p += STEP;
}

void CCP_Set_Flags_2(void)
{
    Check_Threshold_a6580(CTR);
    _putbit(0, ccp_engine_flags, 14);
    ZS_U8(ccp_d760) = 0x23;
    CCP_Parse_Cmd((unsigned char *)ccp_d760__addr);
}
