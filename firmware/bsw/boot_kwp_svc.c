/*
 * Four of the bootloader's KWP services, reached through page 0's service
 * tables (KWP_ServiceTable_Dispatch): 81H StartCommunication, 3EH
 * TesterPresent, 28H/29H CommunicationControl, 11H ECUReset.
 *
 * A service reads the request at kwp_req_ptr (its first byte after the SID)
 * and its length in kwp_msg_len, and leaves the response's length there and
 * the negative response code in kwp_nrc (0: positive). kwp_comms_flags bit
 * 10: no response to send; bit 13: the session's request done (ECUReset:
 * armed, the next call resets). bl_prog_comm_flags bits 2/3: communication
 * started; kwp_prog_flags bit 8: CommunicationControl's last was 28H.
 *
 * All far; the dispatcher reads nothing they leave in registers.
 */
#include <c166.h>
#include "zone_syms.h"
#include "kwp_ids.h"

void KWP_BL_SID_81_StartCommunication(void) __asm__("KWP_BL_SID_81_STARTCOMMUNICATION");
void KWP_BL_SID_3E_TesterPresent(void) __asm__("KWP_BL_SID_3E_TESTERPRESENT");
void KWP_BL_SID_28_29_CommunicationControl(void) __asm__("KWP_BL_SID_28_29_COMMUNICATIONCONTROL");
void KWP_BL_SID_11_ECUReset(void) __asm__("KWP_BL_SID_11_ECURESET");

#define B(a)   (*(unsigned char *)(a))
#define W(a)   (*(unsigned *)(a))
#define REQ    ((unsigned char *)W(kwp_req_ptr__addr))
#define LEN    W(kwp_msg_len__addr)
#define NRC    B(kwp_nrc__addr)
#define FMT    B(kwp_req_sid__addr)
#define ENG_STATE B(st_eng_pwr__addr)

/* EFH 8FH: the key bytes */
void KWP_BL_SID_81_StartCommunication(void)
{
    _putbit(0, bl_prog_comm_flags, 3);
    _putbit(1, bl_prog_comm_flags, 2);
    REQ[0] = 0xEF;
    REQ[1] = 0x8F;
    LEN = 3;
    NRC = 0;
}

/* 3E: answered; 3E 00: answered with the 00; 3E 80: no response */
void KWP_BL_SID_3E_TesterPresent(void)
{
    NRC = 0;
    if (LEN != 2) {
        if (LEN != 1)
            NRC = KWP_NRC_0x79_WRONG_LENGTH;
        return;
    }
    if (REQ[0] == KWP_TP_0x00_ANSWER)
        LEN = 2;
    else if (REQ[0] == KWP_TP_0x80_NO_ANSWER)
        _putbit(1, kwp_comms_flags, 10);
    else
        NRC = KWP_NRC_0x12_SUBFUNCTION_NOT_SUPPORTED;
}

/* 01: answered; 02: no response; else 22H */
void KWP_BL_SID_28_29_CommunicationControl(void)
{
    NRC = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
    if (LEN == 2) {
        if (REQ[0] == KWP_RESP_REQ_0x01_YES) {
            LEN = 1;
            NRC = 0;
        } else if (REQ[0] == KWP_RESP_REQ_0x02_NO) {
            NRC = 0;
            _putbit(1, kwp_comms_flags, 10);
        }
    }
    if (NRC == 0)
        _putbit(FMT == 0x28, kwp_prog_flags, 8);
}

/* 11 01 arms the reset (bit 13) and answers; called again, it resets */
void KWP_BL_SID_11_ECUReset(void)
{
    if (!_getbit(bl_mode_status_flags, 5) && ENG_STATE != 0 && ENG_STATE != 5) {
        NRC = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
        return;
    }
    if (_getbit(kwp_comms_flags, 13)) {
        _putbit(0, kwp_comms_flags, 13);
        __asm__ volatile ("SRST");
        return;
    }
    if (LEN != 2) {
        NRC = KWP_NRC_0x79_WRONG_LENGTH;
    } else if (REQ[0] != 1) {
        NRC = KWP_NRC_0x12_SUBFUNCTION_NOT_SUPPORTED;
    } else {
        LEN = 1;
        NRC = 0;
        _putbit(1, kwp_comms_flags, 13);
    }
}
