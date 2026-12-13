/*
 * Immobiliser DTCs (records 0D506H, 0D4F8H, 0D514H, 0D522H) and the
 * SMARTRA command arming. Replaces imob_dd506bbbbbbb.a66. Each ends in
 * Imob_Cmd_After_Exchange (imob_fmy.c), which the assembly jumped to: a tail that
 * touches no stack and returns, so calling it does the same. All four are
 * pointer-table targets.
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"
#include "asw/dtc/dtc.h"
#include "asw/imob/imob.h"
#include "bits.h"

#define cmd     ZS_U8(smartra_cmd)
#define result  ZS_U8(dtc_test_result)
#define tries   ZS_U8(ctr_cmd_tries_imob)
#define auth    ZS_U8(imob_auth_state)

/* one ECU DTC: lv_ecu_err bit 'bit' from its status, the group's bit off
   (dtc_ncpl_4_ &= keep) when its done byte has bit 5 (a macro: the bit
   number of _putbit is a constant) */
#define DTC(rec, code, bit, done, keep) do { \
        DTC_Update_Immediate(rec, code); \
        _putbit(TST(dtc_status_work, 6), lv_ecu_err, bit); \
        if (ZS_U8(done) & 0x20) \
            ZS_U16(dtc_ncpl_4_) &= keep; \
    } while (0)

void Diag_DTC_Imob(void)
{
    result = 0;
    DTC(dtc_rec_imob_b__addr, DTC_DESC(DTC_ID_0x4D_P1691_IMOB_ANTENNA), 13, dtc_done_imob_b, 0xDFFF);
    DTC(dtc_rec_imob_a__addr, DTC_DESC(DTC_ID_0x4C_P1693_IMOB_TRANSPONDER), 12, dtc_done_imob_a, 0xEFFF);
    DTC(dtc_rec_imob_c__addr, DTC_DESC(DTC_ID_0x4E_P1694_IMOB_INVALID_REQUEST), 14, dtc_done_imob_c, 0xBFFF);
    PUTFLAG(0, lv_lock_imob);
    ans_err_com_imob = 0;
    PUTFLAG(1, lv_ans_pos_imob);
    PUTFLAG(0, lv_ans_not_imob);
    PUTFLAG(0, lv_lih_imob);
    PUTFLAG(0, lv_secu_b_imob);
    cmd = 6;
    Imob_Cmd_After_Exchange();
}

void SMARTRA_cmd_Arm(void)
{
    if (FLAG(lv_secu_1_imob) || FLAG(lv_secu_2_imob)) {
        PUTFLAG(1, lv_ans_pos_imob);
    } else {
        PUTFLAG(1, lv_lock_imob);
        PUTFLAG(0, lv_ans_pos_imob);
    }
    cmd = 6;
    Imob_Cmd_After_Exchange();
}

void SMARTRA_cmd_Arm_2(void)
{
    PUTFLAG(0, lv_secu_b_imob);
    PUTFLAG(0, lv_lock_imob);
    PUTFLAG(1, lv_ans_pos_imob);
    cmd = 0;
    Imob_Cmd_After_Exchange();
}

/* the communication fault: reported after three bad authentications */
void Diag_DTC_Imob_D(void)
{
    if (TST(lv_fmy_imob, 0)) {
        if (FLAG(lv_ans_err_imob)) {
            PUTFLAG(0, lv_ans_err_imob);
            if (tries >= 2)
                PUTFLAG(1, lv_err_cod_imob);
            else
                tries++;
        } else {
            tries = 0;
            PUTFLAG(0, lv_err_cod_imob);
        }
        Imob_DTC_update_comms();
    }
    if (ans_err_com_imob != 0 || FLAG(lv_ans_not_imob)) {
        if (auth < 3)
            auth++;
    } else {
        auth = 0;
    }
    if (auth >= 3)
        result = ans_err_com_imob == 2 || FLAG(lv_ans_not_imob) ? 8 : 2;
    DTC(dtc_rec_imob_d__addr, DTC_DESC(DTC_ID_0x4F_P1690_IMOB_NO_RESPONSE), 15, dtc_done_imob_d, 0x7FFF);
    if (FLAG(lv_secu_2_imob)) {
        PUTFLAG(0, lv_secu_2_imob);
        Imob_Update_WarnLamp(0);
    }
    cmd = 0;
    Imob_Cmd_After_Exchange();
}
