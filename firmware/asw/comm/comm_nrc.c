/*
 * KWP: the negative response code 11h, the request-handled flag, and
 * service 14h (clear diagnostic information): the group 0FF00H or 0000H
 * clears the fault memory, DTC_Clear_FaultMemory (NRC 0 on success, 22h when the clear
 * refused), another group 31h, a wrong length 79h.
 *
 * The service functions are reached through the KWP tables (far
 * pointers); KWP_SID14_ClearGroup's one caller
 * is here and reads its result in RL4 (tools/callers.py). Replaces
 * comm_nrc.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "kwp_ids.h"
#include "asw/dtc/dtc.h"

void Set_kwp_nrc(void) __asm__("SET_KWP_NRC");
void SetBits_kwp_comms_flags(void) __asm__("SETBITS_KWP_COMMS_FLAGS");
void KWP_SID14_ClearDiagnosticInformation(void) __asm__("KWP_SID14_CLEARDIAGNOSTICINFORMATION");
unsigned char KWP_SID14_ClearGroup(unsigned group)
    __asm__("KWP_SID14_CLEARGROUP");

void Set_kwp_nrc(void)
{
    ZS_U8(kwp_nrc) = KWP_NRC_0x11_SERVICE_NOT_SUPPORTED;
}

void SetBits_kwp_comms_flags(void)
{
    _putbit(1, kwp_comms_flags, 10);
}

/* 0FEh the fault memory cleared, 0FDh refused, 0FFh another group */
unsigned char KWP_SID14_ClearGroup(unsigned group)
{
    if (group != 0xFF00 && group != 0)
        return 0xFF;
    return DTC_Clear_FaultMemory() == 0 ? 0xFE : 0xFD;
}

void KWP_SID14_ClearDiagnosticInformation(void)
{
    const unsigned char *req;
    unsigned char r;

    if (ZS_U16(kwp_msg_len) != 3) {
        ZS_U8(kwp_nrc) = KWP_NRC_0x79_WRONG_LENGTH;
        return;
    }
    req = (const unsigned char *)ZS_U16(kwp_req_ptr);
    r = KWP_SID14_ClearGroup((unsigned)req[0] << 8 | req[1]);
    if (r == 0xFE)
        ZS_U8(kwp_nrc) = 0;
    else if (r == 0xFF)
        ZS_U8(kwp_nrc) = KWP_NRC_0x31_REQUEST_OUT_OF_RANGE;
    else
        ZS_U8(kwp_nrc) = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
}
