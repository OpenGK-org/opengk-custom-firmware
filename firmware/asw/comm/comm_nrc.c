/*
 * KWP: the negative response code 11h, the request-handled flag, and
 * service 14h (clear diagnostic information): the group 0FF00H or 0000H
 * resets the adaptive values (NRC 0 on success, 22h when the reset
 * refused), another group 31h, a wrong length 79h.
 *
 * The service functions are reached through the KWP tables (far
 * pointers); Compare_r9_to_0xff00_return_rl6_xFE_xFD_or_xFF's one caller
 * is here and reads its result in RL4 (tools/callers.py). Replaces
 * comm_nrc.a66.
 */
#include <c166.h>
#include "zone_syms.h"

void Set_kwp_nrc_052(void) __asm__("SET_KWP_NRC_052");
void SetBits_kwp_comms_flags_05c(void) __asm__("SETBITS_KWP_COMMS_FLAGS_05C");
void KWP_SID14_ClearDiagnosticInformation(void) __asm__("KWP_SID14_CLEARDIAGNOSTICINFORMATION");
unsigned char Compare_r9_to_0xff00_return_rl6_xFE_xFD_or_xFF(unsigned group)
    __asm__("COMPARE_R9_TO_0XFF00_RETURN_RL6_XFE_XFD_OR_XFF");
unsigned char Reset_Adaptive_LearnedValues(void) __asm__("RESET_ADAPTIVE_LEARNEDVALUES");

void Set_kwp_nrc_052(void)
{
    ZS_U8(kwp_nrc) = 0x11;
}

void SetBits_kwp_comms_flags_05c(void)
{
    _putbit(1, kwp_comms_flags, 10);
}

/* 0FEh the adaptive values reset, 0FDh refused, 0FFh another group */
unsigned char Compare_r9_to_0xff00_return_rl6_xFE_xFD_or_xFF(unsigned group)
{
    if (group != 0xFF00 && group != 0)
        return 0xFF;
    return Reset_Adaptive_LearnedValues() == 0 ? 0xFE : 0xFD;
}

void KWP_SID14_ClearDiagnosticInformation(void)
{
    const unsigned char *req;
    unsigned char r;

    if (ZS_U16(kwp_msg_len) != 3) {
        ZS_U8(kwp_nrc) = 0x79;
        return;
    }
    req = (const unsigned char *)ZS_U16(kwp_req_ptr);
    r = Compare_r9_to_0xff00_return_rl6_xFE_xFD_or_xFF((unsigned)req[0] << 8 | req[1]);
    if (r == 0xFE)
        ZS_U8(kwp_nrc) = 0;
    else if (r == 0xFF)
        ZS_U8(kwp_nrc) = 0x31;
    else
        ZS_U8(kwp_nrc) = 0x22;
}
