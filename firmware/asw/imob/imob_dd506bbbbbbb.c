/*
 * Immobiliser DTCs (records 0D506H, 0D4F8H, 0D514H, 0D522H) and the
 * SMARTRA command arming. Replaces imob_dd506bbbbbbb.a66. Each ends in
 * L_BCF16 (imob_fmy_dtc.c), which the assembly jumped to: a tail that
 * touches no stack and returns, so calling it does the same. All four are
 * pointer-table targets.
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"

void Diag_DTC_dd506bbbbbbb(void) __asm__("DIAG_DTC_DD506BBBBBBB");
void SMARTRA_cmd_Arm(void) __asm__("SMARTRA_CMD_ARM");
void SMARTRA_cmd_Arm_2(void) __asm__("SMARTRA_CMD_ARM_2");
void Diag_DTC_dd522(void) __asm__("DIAG_DTC_DD522");
void DTC_Update_Immediate(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMMEDIATE");
void Imob_DTC_update_comms(void) __asm__("IMOB_DTC_UPDATE_COMMS");
void Imob_Update_WarnLamp(unsigned on) __asm__("IMOB_UPDATE_WARNLAMP");
void L_BCF16(void) __asm__("L_BCF16");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define cmd     ZS_U8(smartra_cmd)
#define result  ZS_U8(dtc_test_result)
#define tries   ZS_U8(diag_ca3c)
#define auth    ZS_U8(imob_auth_state)

/* one ECU DTC: lv_ecu_err bit 'bit' from its status, the group's bit off
   (dtc_st_grp_ecu &= keep) when its done byte has bit 5 (a macro: the bit
   number of _putbit is a constant) */
#define DTC(rec, code, bit, done, keep) do { \
        DTC_Update_Immediate(rec, code); \
        _putbit(TST(dtc_status_work, 6), lv_ecu_err, bit); \
        if (ZS_U8(done) & 0x20) \
            ZS_U16(dtc_st_grp_ecu) &= keep; \
    } while (0)

void Diag_DTC_dd506bbbbbbb(void)
{
    result = 0;
    DTC(0xD506, 0x58CC, 13, dtc_done_imob_b, 0xDFFF);
    DTC(0xD4F8, 0x58B6, 12, dtc_done_imob_a, 0xEFFF);
    DTC(0xD514, 0x58E2, 14, dtc_done_imob_c, 0xBFFF);
    _putbit(0, imob_bw, 8);
    ans_err_com_imob = 0;
    _putbit(1, imob_bw, 1);
    _putbit(0, lv_fmy_imob, 11);
    _putbit(0, lv_fmy_imob, 1);
    _putbit(0, imob_bw, 9);
    cmd = 6;
    L_BCF16();
}

void SMARTRA_cmd_Arm(void)
{
    if (TST(lv_fmy_imob, 12) || TST(imob_bw, 2)) {
        _putbit(1, imob_bw, 1);
    } else {
        _putbit(1, imob_bw, 8);
        _putbit(0, imob_bw, 1);
    }
    cmd = 6;
    L_BCF16();
}

void SMARTRA_cmd_Arm_2(void)
{
    _putbit(0, imob_bw, 9);
    _putbit(0, imob_bw, 8);
    _putbit(1, imob_bw, 1);
    cmd = 0;
    L_BCF16();
}

/* the communication fault: reported after three bad authentications */
void Diag_DTC_dd522(void)
{
    if (TST(lv_fmy_imob, 0)) {
        if (TST(lv_fmy_imob, 10)) {
            _putbit(0, lv_fmy_imob, 10);
            if (tries >= 2)
                _putbit(1, imob_bw, 11);
            else
                tries++;
        } else {
            tries = 0;
            _putbit(0, imob_bw, 11);
        }
        Imob_DTC_update_comms();
    }
    if (ans_err_com_imob != 0 || TST(lv_fmy_imob, 11)) {
        if (auth < 3)
            auth++;
    } else {
        auth = 0;
    }
    if (auth >= 3)
        result = ans_err_com_imob == 2 || TST(lv_fmy_imob, 11) ? 8 : 2;
    DTC(0xD522, 0x58F8, 15, dtc_done_imob_d, 0x7FFF);
    if (TST(imob_bw, 2)) {
        _putbit(0, imob_bw, 2);
        Imob_Update_WarnLamp(0);
    }
    cmd = 0;
    L_BCF16();
}
