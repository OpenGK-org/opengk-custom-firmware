/*
 * Immobilizer (SMARTRA): the communication-error DTCs and the command that
 * follows an exchange (L_BCF16: retry while the response is pending, else
 * fail with lv_fmy_imob bit 11), the fault memory's reset and DTC update.
 *
 * Split from imob_fmy.a66, which keeps SMARTRA_auth_protocol_sm (it pushes
 * R6 and dispatches into arms that pop it). L_BCF10 and L_BCF16 were labels
 * inside Imob_CommErr_DTC: imob_smartra.a66 jumps to them (`JMPA`), the
 * table at 0A0918H holds L_BCF16's offset and imob_dd506bbbbbbb.c calls it;
 * none of them passes anything, so they are functions here. They stay in
 * segment B with imob_smartra (the layout keeps this module there).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"

void Imob_CommErr_DTC(void) __asm__("IMOB_COMMERR_DTC");
void L_BCF10(void) __asm__("L_BCF10");
void L_BCF16(void) __asm__("L_BCF16");
void Reset_lv_fmy_imob_f86(void) __asm__("RESET_LV_FMY_IMOB_F86");
void Imob_DTC_Fmy(void) __asm__("IMOB_DTC_FMY");
void DTC_Update_Immediate(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMMEDIATE");
void Imob_DTC_update_comms(void) __asm__("IMOB_DTC_UPDATE_COMMS");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define CMD   ZS_U8(smartra_cmd)
#define READY ZS_U8(imob_resp_ready)

/* after an exchange: the command and the answer error from the status */
void L_BCF16(void)
{
    if (CMD == 0)
        return;
    if (TST(smartra_comms_status, 14)) {
        if (ans_err_com_imob != 3)
            ans_err_com_imob = 2;
        if (READY > 0)
            CMD = 1;
    }
    if (TST(smartra_comms_status, 13) || TST(smartra_comms_status, 15) || TST(lv_err_com_resp_imob, 0)) {
        if (ans_err_com_imob != 3)
            ans_err_com_imob = 1;
        if (READY > 0)
            CMD = 1;
    }
    if (READY != 0)
        return;
    if (CMD == 0 || CMD == 3 || CMD == 4 || CMD == 6)
        return;
    _putbit(1, lv_fmy_imob, 11);
    CMD = 4;
}

/* the DTC with its record and descriptor, its status bit in lv_ecu_err,
   the group bit cleared once it is done */
#define DTC(res, rec, desc, bit, done, grp)                    \
    do {                                                       \
        ZS_U8(dtc_test_result) = (res);                        \
        DTC_Update_Immediate(rec, desc);                       \
        _putbit(TST(dtc_status_work, 6), lv_ecu_err, bit);     \
        if (ZS_U8(done) & 0x20)                                \
            ZS_U16(dtc_st_grp_ecu) &= (grp);                   \
    } while (0)

void Imob_CommErr_DTC(void)
{
    ans_err_com_imob = 3;
    switch (ZS_U8(smartra_tx_len)) {
    case 1:
        DTC(1, 0xD506, 0x58CC, 13, dtc_done_imob_b, 0xDFFF);
        break;
    case 2:
        DTC(4, 0xD4F8, 0x58B6, 12, dtc_done_imob_a, 0xEFFF);
        break;
    case 3:
        DTC(4, 0xD514, 0x58E2, 14, dtc_done_imob_c, 0xBFFF);
        break;
    case 4:
        DTC(8, 0xD4F8, 0x58B6, 12, dtc_done_imob_a, 0xEFFF);
        break;
    case 0x11: case 0x12: case 0x13: case 0x14: case 0x15: case 0x16: case 0x17:
        DTC(1, 0xD4F8, 0x58B6, 12, dtc_done_imob_a, 0xEFFF);
        break;
    }
    CMD = 1;
    L_BCF16();
}

void L_BCF10(void)
{
    CMD = 4;
    L_BCF16();
}

void Reset_lv_fmy_imob_f86(void)
{
    _putbit(0, lv_fmy_imob, 2);
    _putbit(0, lv_fmy_imob, 1);
    _putbit(0, imob_bw, 1);
    _putbit(1, imob_bw, 8);
}

void Imob_DTC_Fmy(void)
{
    _putbit(1, lv_fmy_imob, 14);
    Imob_DTC_update_comms();
}
