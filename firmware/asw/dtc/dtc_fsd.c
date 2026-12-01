/*
 * DTC setters of the oxygen sensor, catalyst, purge and thermostat
 * monitors: each sets dtc_test_result from its fault bit (else leaves
 * it), updates its record unless lv_cam_ad_di_ivvt bit 9 holds them, and
 * copies the status into its error bit and clears its group bit when the
 * done byte says so. Replaces dtc_fsd.a66. Callers read no registers
 * afterwards beyond R6-R9 (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"

void Diag_DTC_dd1be(void) __asm__("DIAG_DTC_DD1BE");
void Diag_Cat_Eff_SetDTC(void) __asm__("DIAG_CAT_EFF_SETDTC");
void Diag_CP_FSD_SetDTC(void) __asm__("DIAG_CP_FSD_SETDTC");
void Diag_DTC_dd282(void) __asm__("DIAG_DTC_DD282");
void Diag_DTC_dd29e(void) __asm__("DIAG_DTC_DD29E");
void Diag_DTC_dd290(void) __asm__("DIAG_DTC_DD290");
void Diag_DTC_dd266(void) __asm__("DIAG_DTC_DD266");
void Diag_DTC_dd274(void) __asm__("DIAG_DTC_DD274");
void Diag_DTC_dd2c8(void) __asm__("DIAG_DTC_DD2C8");
void DTC_Status_Proc_3(unsigned code) __asm__("DTC_STATUS_PROC_3");
void DTC_Update_Imm_V2(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMM_V2");
void DTC_Update_Immediate(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMMEDIATE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define result ZS_U8(dtc_test_result)
#define held TST(lv_cam_ad_di_ivvt, 9)
#define lam_err (*(volatile unsigned *)lv_lam_lim_1_err__addr)
#define cps_err (*(volatile unsigned *)lv_cps_err__addr)
#define grp_cp ZS_U16(dtc_st_grp_cp)
#define grp_lam ZS_U16(diag_f864)

/* the record's update, its status into err.bit, its group bit cleared
   (grp &= keep) when the done byte has bit 5 (a macro: _putbit's bit
   number is a constant) */
#define UPDATE(upd, rec, code, err, bit, done, grp, keep) do { \
        upd(rec, code); \
        _putbit(TST(dtc_status_work, 6), err, bit); \
        if (ZS_U8(done) & 0x20) \
            grp &= keep; \
    } while (0)

void Diag_DTC_dd1be(void)
{
    if (TST(lv_inh_fsd_cp, 8))
        result = 8;
    UPDATE(DTC_Update_Immediate, 0xD1BE, 0x53A4, lam_err, 1, g_d1c8, grp_lam, 0xFFFD);
}

void Diag_Cat_Eff_SetDTC(void)
{
    if (TST(lv_inh_fsd_cp, 10))
        result = 2;
    if (!held)
        UPDATE(DTC_Update_Immediate, 0xD2AC, 0x551A, cps_err, 2, dtc_done_o2_1, grp_cp, 0xFFFB);
}

/* the purge flow DTC, and with it the coupled lambda DTC (0D23CH) */
void Diag_CP_FSD_SetDTC(void)
{
    int fault = TST(lv_inh_fsd_cp, 11);

    if (fault)
        result = 8;
    if (held)
        return;
    UPDATE(DTC_Update_Imm_V2, 0xD2BA, 0x5530, cps_err, 3, dtc_done_o2_2, grp_cp, 0xFFF7);
    if (fault) {
        if ((grp_cp & 8) || !TST(cps_err, 3))
            return;
        result = 8;
    } else if ((grp_lam & 0x200) || TST(lam_err, 9) || (grp_cp & 8) || TST(cps_err, 3)) {
        return;
    }
    UPDATE(DTC_Update_Immediate, 0xD23C, 0x546A, lam_err, 10, diag_d246, grp_lam, 0xFBFF);
}

void Diag_DTC_dd282(void)
{
    if (TST(lv_inh_fsd_cp, 2))
        result = 2;
    if (held)
        return;
    UPDATE(DTC_Update_Immediate, 0xD282, 0x54D8, lam_err, 15, diag_d28c, grp_lam, 0x7FFF);
    if (ZS_U8(sum_obd_diag_ram_sum_cat_eff_1_diag) != 0xFF)
        ZS_U8(sum_obd_diag_ram_sum_cat_eff_1_diag)++;
}

void Diag_DTC_dd29e(void)
{
    if (TST(lv_act_diagcps, 9))
        result = 8;
    if (!held)
        UPDATE(DTC_Update_Immediate, 0xD29E, 0x5504, cps_err, 1, dtc_done_o2_0, grp_cp, 0xFFFD);
}

void Diag_DTC_dd290(void)
{
    if (TST(lv_act_diagcps, 10))
        result = 8;
    if (!held)
        UPDATE(DTC_Update_Immediate, 0xD290, 0x54EE, cps_err, 0, g_d29a, grp_cp, 0xFFFE);
}

void Diag_DTC_dd266(void)
{
    if (TST(lv_act_diagcps, 12))
        result = 8;
    if (!held)
        UPDATE(DTC_Update_Immediate, 0xD266, 0x54AC, lam_err, 13, dtc_done_o2h_0, grp_lam, 0xDFFF);
}

void Diag_DTC_dd274(void)
{
    if (TST(lv_err_pres_mwss, 2))
        result = 8;
    if (!held)
        UPDATE(DTC_Update_Immediate, 0xD274, 0x54C2, lam_err, 14, dtc_done_o2h_1, grp_lam, 0xBFFF);
}

void Diag_DTC_dd2c8(void)
{
    if (TST(lv_inh_fsd_cp, 5))
        result = 1;
    else if (TST(lv_inh_fsd_cp, 4))
        result = 2;
    if (held)
        return;
    UPDATE(DTC_Update_Immediate, 0xD2C8, 0x5546, cps_err, 4, diag_d2d2, grp_cp, 0xFFEF);
    DTC_Status_Proc_3(0x24);
}
