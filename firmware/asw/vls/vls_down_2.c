/*
 * Rear O2 based diagnoses on bank 1 (the structure at p_lam_bank1, read
 * once on entry as the assembly kept it in R9): the catalyst efficiency
 * state machine (state byte +180H: the rear signal's response to the
 * front over the cycles, lv_inh_fsd_cp bit 10 aged), the fuel-system /
 * purge plausibility state machine (+190H, lv_inh_fsd_cp bits 11-15), the
 * power-up check reset and the rear O2 DTCs (records 0D2BAH, 0D23CH).
 * Replaces vls_down_2.a66. Diag_Cat_Eff_Ena (comm_lsh.a66) is near and
 * returns RL4. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Diag_Cat_Eff_VlsDown(void) __asm__("DIAG_CAT_EFF_VLSDOWN");
void Diag_FSD_CP_VlsDown(void) __asm__("DIAG_FSD_CP_VLSDOWN");
void Calc_LS_Down_OBD2_PUC(void) __asm__("CALC_LS_DOWN_OBD2_PUC");
void Diag_DTC_dd23c(void) __asm__("DIAG_DTC_DD23C");
unsigned char _near Diag_Cat_Eff_Ena(void) __asm__("DIAG_CAT_EFF_ENA");
void Diag_Cat_Eff_SetDTC(void) __asm__("DIAG_CAT_EFF_SETDTC");
void Diag_CP_FSD_SetDTC(void) __asm__("DIAG_CP_FSD_SETDTC");
void DTC_Update_Imm_V2(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMM_V2");
void DTC_Update_Immediate(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMMEDIATE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define inh lv_inh_fsd_cp
#define W(k) (*(unsigned *)(bank + (k)))
#define B(k) (*(unsigned char *)(bank + (k)))
#define VLS W(0x96)

static unsigned umax(unsigned a, unsigned b)
{
    return a > b ? a : b;
}

void Diag_Cat_Eff_VlsDown(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);

    if (TST(state_cat_diag, 8) || !TST(inh, 1))
        return;
    if (Diag_Cat_Eff_Ena() == 0) {
        B(0x180) = 1;
        return;
    }
    if (!TST(lv_pl, 2)) {
        B(0x180) = 2;
        return;
    }
    switch (B(0x180)) {
    case 1:
        break;
    case 2:     /* start: the rear signal now */
        W(0x182) = VLS;
        W(0x184) = VLS;
        maf_kgh_min_puc = maf_kgh;
        B(0x186) = 0;
        W(0x188) = 0;
        B(0x18E) = 0;
        B(0x180) = 4;
        break;
    case 4:     /* wait for the rear signal to fall below its start */
        if (maf_kgh <= c_maf_kgh_min_puc_down_diag || maf_kgh >= c_maf_kgh_max_puc_down_diag)
            break;
        if (W(0x182) <= c_vls_down_diag_min)
            B(0x180) = 1;
        else if (VLS < Read_MulDiv_MD(W(0x182), c_fac_vls_down_diag_max))
            B(0x180) = 8;
        break;
    case 8:     /* count the cycles it stays falling */
        if (VLS > Sat_Add_U16_FFFF(W(0x184), c_vls_down_hys)) {
            B(0x180) = 1;
        } else {
            W(0x184) = VLS;
            if (VLS > Read_MulDiv_MD(W(0x182), c_fac_vls_down_diag_min)) {
                if (B(0x186) < 0xFF)
                    B(0x186)++;
            } else {
                B(0x180) = 0x10;
            }
        }
        break;
    case 0x10:  /* the ratio to the expected cycles at the lowest flow */
        if (B(0x18A) < 0xFF) {
            unsigned r;

            B(0x18A)++;
            if (maf_kgh < maf_kgh_min_puc)
                maf_kgh_min_puc = maf_kgh;
            Get_IP_Word_Y_Axis(CAL_AT(ldp_maf_kgh__vls_down_max_cycnr), maf_kgh_min_puc);
            W(0x188) = Div_Frac_U16_Q16(B(0x186),
                                        (unsigned)Get_IP_Byte_2D_Table(CAL_AT(ip_vls_down_max_cycnr__maf_kgh)) << 8);
            W(0x18C) = Sat_Add_U16_FFFF(W(0x18C), W(0x188));
            r = Div_Ratio_U8_Sat(W(0x18C), (unsigned)B(0x18A) << 9);
            B(0x18E) = r;
            B(0x18F) = r;
        }
        B(0x180) = 0x20;
        break;
    case 0x20:
        if (B(0x18A) < c_sum_vls_down_diag_min) {
            B(0x180) = 1;
        } else {
            _putbit(B(0x18E) > c_cycnr_vls_down_max, inh, 10);
            _putbit(1, state_cat_diag, 8);
            Diag_Cat_Eff_SetDTC();
        }
        break;
    default:
        B(0x180) = 1;
        break;
    }
}

/* a rich step seen (bit 13): count it (+191H) and the misses (+192H) */
static void pue_seen(unsigned bank, int missed)
{
    _putbit(1, inh, 13);
    if (B(0x191) < 0xFF)
        B(0x191)++;
    if (missed) {
        if (B(0x192) < 0xFF)
            B(0x192)++;
    } else if (B(0x192) != 0) {
        B(0x192)--;
    }
    W(0x19C) = umax(W(0x198), W(0x19C));
    B(0x190) = 1;
}

void Diag_FSD_CP_VlsDown(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);

    if (Diag_Cat_Eff_Ena() != 0 && !TST(inh, 15)) {
        _putbit(1, inh, 14);
    } else {
        _putbit(0, inh, 14);
        _putbit(1, inh, 13);
    }
    if (!TST(inh, 14)) {
        B(0x190) = 1;
        return;
    }
    if (VLS < c_vls_afl_thd_diag_ls_down)
        _putbit(1, lv_err_pres_mwss, 0);
    if (VLS > c_vls_afr_thd_diag_ls_down)
        _putbit(1, lv_err_pres_mwss, 1);
    if (TST(state_cat_diag, 13)) {
        W(0x19A) = umax(W(0x6A), W(0x19A));
        _putbit(W(0x19A) > c_vls_up_max_purge_vld, inh, 12);
    }

    switch (B(0x190)) {
    case 1:
        if (TST(lv_pl, 2)) {
            _putbit(0, inh, 12);
            W(0x19A) = 0;
            W(0x194) = 0;
            B(0x190) = 2;
        }
        return;
    case 2:
        if (!TST(lv_pl, 2)) {
            W(0x194) = VLS;
            _putbit(0, inh, 13);
            W(0x198) = 0;
            maf_int_pue = 0;
            B(0x190) = W(0x66) > c_maf_int_puc_beg_pue_diag ? 4 : 1;
        }
        return;
    case 4:
        if (TST(lv_pl, 2) || TST(inh, 13) || W(0x194) >= c_vls_down_pue_diag_ls_down) {
            B(0x190) = 1;
            return;
        }
        W(0x198) = umax(VLS, W(0x198));
        if (!TST(lv_cam_ad_di_ivvt, 9) && ZS_U8(diag_c240) == 0)
            maf_int_pue = Sat_Add_U16_FFFF(maf_int_pue, Mul_U16_Hi(maf_kgh, 0x7F8));
        if (W(0x198) >= c_vls_down_pue_diag_min)
            pue_seen(bank, 0);
        else if (maf_int_pue > c_maf_int_vls_down_pue && TST(inh, 12))
            pue_seen(bank, 1);
        if (B(0x191) >= c_ctr_end_vls_down_diag_pue) {
            _putbit(1, inh, 15);
            _putbit(B(0x192) >= c_ctr_max_vls_down_diag_pue && !TST(lv_err_pres_mwss, 1), inh, 11);
            Diag_CP_FSD_SetDTC();
            W(0x196) = W(0x19C);
        } else {
            _putbit(0, inh, 15);
        }
        return;
    default:
        B(0x190) = 1;
        return;
    }
}

void Calc_LS_Down_OBD2_PUC(void)
{
    if (conf_cat_eff != 1)
        return;
    maf_kgh_min_puc = 0;
    lam_bank_1_ls_down_obd2_struct_vls_down_tran_puc = 0;
    lam_bank_1_ls_down_obd2_struct_cycnr_vls_down_act = 0;
    lam_bank_1_ls_down_obd2_struct_ctr_vls_down_diag = 0;
    lam_bank_1_ls_down_obd2_struct_ctr_cycnr_quo_vls_down_sum = 0;
    lam_bank_1_ls_down_obd2_struct_cycnr_ratio_vls_down = 0;
    lam_bank_1_ls_down_obd2_struct_cycnr_quo_vls_down = 0;
    lam_bank_1_ls_down_obd2_struct_ls_down_obd2_carrier &= 0xFE7F;
    ZS_U8(obd_c8cc) = 2;
}

void Diag_DTC_dd23c(void)
{
    if (conf_cat_eff != 1)
        return;
    maf_int_pue = 0;
    if (!TST(lv_cam_ad_di_ivvt, 9)) {
        ZS_U8(dtc_test_result) = 0;
        DTC_Update_Imm_V2(0xD2BA, 0x5530);
        _putbit(TST(dtc_status_work, 6), lv_cps_err, 3);
        if (ZS_U8(dtc_done_o2_2) & 0x20)
            ZS_U16(dtc_st_grp_cp) &= 0xFFF7;
        if (!(ZS_U16(diag_f864) & 0x200) && !TST(lv_lam_lim_1_err, 9) && !(ZS_U16(dtc_st_grp_cp) & 8) &&
            !TST(lv_cps_err, 3)) {
            DTC_Update_Immediate(0xD23C, 0x546A);
            _putbit(TST(dtc_status_work, 6), lv_lam_lim_1_err, 10);
            if (ZS_U8(diag_d246) & 0x20)
                ZS_U16(diag_f864) &= 0xFBFF;
        }
    }
    _putbit(0, inh, 11);
    _putbit(0, inh, 15);
    _putbit(0, inh, 12);
    _putbit(0, inh, 14);
    lam_bank_1_ls_down_obd2_struct_ctr_vls_down_diag_pue = 0;
    lam_bank_1_ls_down_obd2_struct_ctr_diag_vls_down_diag_pue = 0;
    lam_bank_1_ls_down_obd2_struct_vls_diag_pue_ls_down = 0;
    lam_bank_1_ls_down_obd2_struct_vls_diag_pue_max_ls_down = 0;
    lam_bank_1_ls_down_obd2_struct_vls_up_cat_purge_max = 0;
    lam_bank_1_ls_down_obd2_struct_vls_down_pue = 0;
    _putbit(0, lv_err_pres_mwss, 0);
    _putbit(0, lv_err_pres_mwss, 1);
    ZS_U8(diag_c8dc) = 1;
}
