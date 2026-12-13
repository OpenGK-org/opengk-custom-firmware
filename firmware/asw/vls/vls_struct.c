/*
 * The front and rear O2 sensor DTCs of bank 1 (the structure at
 * p_lam_bank1): the front sensor's signal against its limits (short to
 * ground / battery, open circuit by its internal resistance at +0C6H, the
 * heater's closed loop), its response in power-up cut (dd1f6) and when
 * stuck (dd204), the rear sensor's (dd220, dd22e), the CPS error
 * (Start_DTC_FSD) and the DTC refresh of all of them (dd1da). Per DTC
 * record (0D1DAH ...): its update, lv_lam_lim_1_err's bit from
 * dtc_status_work bit 6, and when its done byte (record + 0AH) has bit 5,
 * the DTC's bit in dtc_ncpl_1_ cleared. The structure's +120H/+121H collect
 * which checks ran (0EH: all three). Replaces vls_struct.a66. Callers
 * read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/dtc/dtc.h"
#include "asw/iga/iga.h"
#include "asw/vls/vls.h"
#include "asw/work/work.h"
#include "bits.h"

#define W(k) (*(unsigned *)(bank + (k)))
#define SW(k) (*(int *)(bank + (k)))
#define B(k) (*(unsigned char *)(bank + (k)))
#define CAM TST(lv_cam_ad_di_ivvt, 9)
#define ctl state_lam_ctl
#define puc lv_inh_int_puc_1
#define lim lv_lam_lim_1_err
#define NCPL ZS_U16(dtc_ncpl_1_)
#define NENA ZS_U16(dtc_nena_1_)
#define RESULT ZS_U8(dtc_test_result)

/* the records: status record, DTC descriptor */
#define UP dtc_rec_vls_up__addr, DTC_DESC(DTC_ID_0x13_P0130_P0131_P0132_VLS_UP)
#define UP_PUC dtc_rec_vls_up_puc__addr, DTC_DESC(DTC_ID_0x15_VLS_UP_PUC)
#define UP_STK dtc_rec_vls_up_stk__addr, DTC_DESC(DTC_ID_0x16_VLS_UP_STK)
#define UP_B dtc_rec_vls_up_b__addr, DTC_DESC(DTC_ID_0x14_P0134_VLS_UP_B)
#define UP_C dtc_rec_vls_up_c__addr, DTC_DESC(DTC_ID_0x17_P0170_VLS_UP_C)
#define DOWN dtc_rec_vls_down__addr, DTC_DESC(DTC_ID_0x18_P0136_P0137_P0138_VLS_DOWN)
#define DOWN_PUC dtc_rec_vls_down_puc__addr, DTC_DESC(DTC_ID_0x19_VLS_DOWN_PUC)
#define DOWN_B dtc_rec_p0140__addr, DTC_DESC(DTC_ID_0x1A_P0140_O2_B1S2_NO_ACTIVITY)

/* the DTC's bit in dtc_ncpl_1_ cleared when its record is done */
static void done(unsigned rec, unsigned mask)
{
    if (*(unsigned char *)(rec + 10) & 0x20)
        NCPL &= mask;
}

/* a record's update and its error bit in lv_lam_lim_1_err */
#define deb(...) deb_(__VA_ARGS__)       /* (the records expand to two arguments) */
#define deb_(rec, dtc, inc, max, bit) \
    do { DTC_Update_Debounced(rec, dtc, inc, max); _putbit(TST(dtc_status_work, 6), lim, bit); } while (0)
#define deb_obd(...) deb_obd_(__VA_ARGS__)
#define deb_obd_(rec, dtc, inc, max, bit) \
    do { DTC_Update_Debounced_OBD(rec, dtc, inc, max); _putbit(TST(dtc_status_work, 6), lim, bit); } while (0)
#define imm(...) imm_(__VA_ARGS__)
#define imm_(rec, dtc, bit) \
    do { DTC_Update_Immediate(rec, dtc); _putbit(TST(dtc_status_work, 6), lim, bit); } while (0)

/* the sensor DTCs' records with their own debounce constants */
#define DEB_UP() deb(UP, c_abc_inc_vls_up, c_abc_max_vls_up, 3)
#define DEB_DOWN() deb(DOWN, c_abc_inc_vls_down, c_abc_max_vls_down, 8)

/* dtc_nena_1_'s bits cleared (with the ignition-on flags, unless IVVT) */
static void clr_nena(unsigned mask)
{
    if (FLAG(lv_igk) && FLAG(lv_cdn_vb_obd1) && !CAM)
        NENA &= mask;
}

void Start_DTC_FSD(void)
{
    ZS_U8(dtc_abc_fsd) = 1;
    DTC_Update_Immediate(dtc_rec_fsd__addr, DTC_DESC(DTC_ID_0x24_P0171_P0172_FSD));
    PUTFLAG(TST(dtc_status_work, 6), lv_fsd_1_err);
    if (ZS_U8(dtc_done_fsd) & 0x20)
        ZS_U16(dtc_ncpl_2_) &= 0xFFEF;
}

/* the DTC multiplex value from its status nibble */
static unsigned mux(unsigned char st)
{
    st &= 0x0F;
    if (st == 2)
        return 1;
    if (st == 1)
        return 2;
    if (st == 4)
        return 3;
    return 0;
}

void Diag_DTC_VLS_Up(void)
{
    if (conf_lam == 0)
        return;
    ZS_U16(dtc_mux_vls_up) = mux(ZS_U8(dtc_st_vls_up));
    ZS_U8(dtc_vls_up_sub) = 0;
    RESULT = 0;
    ZS_U8(dtc_flg_vls_up) = 1;
    DEB_UP();
    done(dtc_rec_vls_up__addr, 0xFFF7);
    ZS_U8(dtc_flg_vls_up_puc) = 1;
    deb_obd(UP_PUC, c_abc_inc_vls_up_puc, c_abc_max_vls_up_puc, 5);
    done(dtc_rec_vls_up_puc__addr, 0xFFDF);
    ZS_U8(dtc_flg_vls_up_stk) = 1;
    deb_obd(UP_STK, c_abc_inc_vls_up_stk, c_abc_max_vls_up_stk, 6);
    done(dtc_rec_vls_up_stk__addr, 0xFFBF);
    ZS_U8(dtc_flg_vls_up_b) = 1;
    imm(UP_B, 4);
    done(dtc_rec_vls_up_b__addr, 0xFFEF);
    ZS_U8(dtc_flg_vls_up_c) = 1;
    imm(UP_C, 7);
    done(dtc_rec_vls_up_c__addr, 0xFF7F);
    if (conf_cat_eff != 1)
        return;
    ZS_U16(dtc_mux_vls_down) = mux(ZS_U8(dtc_st_vls_down));
    ZS_U8(dtc_vls_down_sub) = 0;
    ZS_U8(dtc_flg_vls_down) = 1;
    DEB_DOWN();
    done(dtc_rec_vls_down__addr, 0xFEFF);
    ZS_U8(dtc_flg_vls_down_puc) = 1;
    deb_obd(DOWN_PUC, c_abc_inc_vls_down_puc, c_abc_max_vls_down_puc, 9);
    done(dtc_rec_vls_down_puc__addr, 0xFDFF);
    ZS_U8(dtc_vls_down_rst) = 0;
    PUTFLAG(0, lv_end_vls_down_1_puc);
}

/* the heater-related DTC (record 0D212H, status 17H) */
static void up_c(int proc)
{
    Eval_DTC_Status(0x17);
    imm(UP_C, 7);
    done(dtc_rec_vls_up_c__addr, 0xFF7F);
    if (proc)
        DTC_Status_Proc_3(0x17);
}

void Diag_DTC_VLS_Up_C(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);

    if (!FLAG(lv_cdn_vb_obd1) || !TST(ctl, 0) || tco <= c_tco_min_lam_lim_diag)
        return;
    if (FLAG(lv_cps_err) || FLAG(lv_cps_mecha_err) || CAM || TST(lim, 13)) {
        if (!CAM)
            NENA &= 0xFF7F;
        return;
    }
    if (!TST(lv_inh_fsd_cp, 7) && (TST(ctl, 3) || TST(ctl, 2)) && conf_cat_eff == 1)
        Check_N_Window(&fsd_win_n_32_unt);
    if (!TST(ctl, 4) || !TST(ctl, 15)) {
        if (!CAM)
            up_c(0);
        return;
    }
    if (TST(ctl, 2) && W(0x6A) < c_vls_up_max_diag) {
        _putbit(1, lv_inh_fsd_cp, 7);
        RESULT = 2;
        if (!CAM)
            up_c(1);
        return;
    }
    if (TST(ctl, 3) && (W(0x6A) > c_vls_up_min_diag || W(0xC6) > c_r_up_max_ls_scg)) {
        _putbit(1, lv_inh_fsd_cp, 7);
        RESULT = 1;
        if (!CAM)
            up_c(1);
        return;
    }
    if (!CAM)
        up_c(0);
}

/* the front sensor's short to ground (+110H = 1), to battery (2), open
   circuit (3) and the heater's closed loop (4) */
void Diag_DTC_VLS_Up_Circuit(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);

    if (TST(ctl, 0) && TST(ctl, 3) && !FLAG(lv_cps_err) && !FLAG(lv_cps_mecha_err) && !TST(puc, 10)) {
        B(0x120) |= 2;
        if (B(0x118) < c_t_dly_lam_lim_vls_diag) {
            B(0x118)++;
            goto high;
        }
        if (!CAM)
            PUTFLAG(1, lam_lim_vls_diag);
        if ((cp_state != 1 && cp_state != 0) || cp_tra_state != 0) {
            B(0x119) = 0;
            goto high;
        }
        if (B(0x119) < c_t_dly_cps_close_vls_diag) {
            B(0x119)++;
            if (B(0x119) >= c_t_dly_cps_close_vls_diag)
                W(0x11E) = W(0xC4);
            goto high;
        }
        if (W(0xC4) == W(0x11E))
            goto high;
        W(0x11E) = W(0xC4);
        if (W(0x6A) < c_vls_up_min_diag && W(0xC6) <= c_r_up_max_ls_scg) {
            W(0x110) = 1;
            RESULT = 2;
            if (!CAM) {
                DEB_UP();
                done(dtc_rec_vls_up__addr, 0xFFF7);
            }
            goto high;
        }
        if (W(0x110) != 1)
            goto high;
        if (CAM || ZS_U8(dtc_flg_vls_up) == 0) {
            B(0x118) = 0;
            B(0x119) = 0;
            if (!CAM)
                PUTFLAG(0, lam_lim_vls_diag);
        }
        if (!CAM)
            DEB_UP();
        goto high;
    }
    if (TST(ctl, 0) && !FLAG(lv_cps_err) && !FLAG(lv_cps_mecha_err) && !TST(puc, 10)) {
        B(0x120) |= 2;
        if (B(0x122) > c_t_lam_lim_aft_lscl && W(0x110) == 1 && !CAM)
            ZS_U8(dtc_done_vls_up) |= 0x20;
    } else if ((FLAG(lv_cps_err) || FLAG(lv_cps_mecha_err)) && !CAM) {
        NENA &= 0xFFF7;
    }
    B(0x118) = 0;
    B(0x119) = 0;
    if (!CAM)
        PUTFLAG(0, lam_lim_vls_diag);

high:
    if (!TST(puc, 9)) {                         /* short to battery */
        B(0x120) |= 4;
        if (W(0x6A) > c_vls_up_max_diag) {
            W(0x110) = 2;
            RESULT = 1;
            if (!CAM) {
                DEB_UP();
                done(dtc_rec_vls_up__addr, 0xFFF7);
            }
        } else if (W(0x110) == 2 && !CAM) {
            DEB_UP();
        }
    }
    if (TST(puc, 11)) {
        B(0x114) = 0;
        if (FLAG(lv_igk) && FLAG(lv_cdn_vb_obd1) && !CAM)
            NENA &= 0xFFF7;
        goto out;
    }
    if (FLAG(lv_t_min_ls)) {             /* the heater's closed loop */
        B(0x120) |= 8;
        W(0x110) = 4;
        RESULT = 4;
        if (!CAM) {
            deb(UP, c_abc_max_vls_up, c_abc_max_vls_up, 3);
            done(dtc_rec_vls_up__addr, 0xFFF7);
        }
        goto out;
    }
    if (W(0x6A) > c_vls_up_afl_diag && W(0x6A) < c_vls_up_afr_diag) {   /* open circuit */
        if (!TST(ctl, 0) || CAM || lsh_up_bank_1_state_lsh_up != 4) {
            B(0x114) = 0;
        } else if (TST(lim, 11) && teg_dyn <= c_temp_min_ls_up) {
            B(0x114) = 0;
            NENA &= 0xFFF7;
        } else if (B(0x114) >= c_t_dly_vls_up_oc_diag && W(0xC6) > c_r_up_min_vls_up_oc) {
            B(0x120) |= 8;
            W(0x110) = 3;
            RESULT = 4;
            if (!CAM) {
                DEB_UP();
                done(dtc_rec_vls_up__addr, 0xFFF7);
            }
        } else {
            B(0x114)++;
        }
    } else {
        B(0x120) |= 8;
        B(0x114) = 0;
        if (W(0x110) == 3 && !CAM)
            DEB_UP();
    }
out:
    PUTFLAG(FLAG(lam_lim_vls_diag), lv_cp_set_close);
    if (!CAM && (NCPL & 0x0008) && B(0x120) == 0x0E) {
        NCPL &= 0xFFF7;
        if (!TST(lim, 3))
            ZS_U16(dtc_nrdy_1_) &= 0xFFF7;
    }
}

void Check_fd66_Stub(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);

    if (!TST(ctl, 0))
        B(0x122) = 0;
}

void Check_CatStruct_Stub(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);

    if (B(0x122) < 0xFF)
        B(0x122)++;
}

/* the front sensor's B DTC after the power-up-cut (bit 5) or stuck (bit 6) one */
static void up_b(unsigned char result)
{
    if (result)
        RESULT = result;
    imm(UP_B, 4);
    done(dtc_rec_vls_up_b__addr, 0xFFEF);
}

void Diag_DTC_VLS_Up_PUC(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);

    if (!FLAG(lv_puc) || !TST(state_lam_ctl2, 8) || W(0x66) <= c_maf_int_min_vls_up_diag ||
        W(0x66) >= c_maf_int_max_vls_up_diag || CAM || lsh_up_bank_1_state_lsh_up != 4)
        return;
    if (TST(puc, 12) || CAM || TST(lim, 3) || (TST(lim, 11) && teg_dyn <= c_temp_min_ls_up)) {
        clr_nena(0xFFCF);
        return;
    }
    if (W(0x6A) > c_vls_up_min_puc) {
        RESULT = 8;
        if (CAM)
            return;
        deb_obd(UP_PUC, c_abc_inc_vls_up_puc, c_abc_max_vls_up_puc, 5);
        done(dtc_rec_vls_up_puc__addr, 0xFFDF);
        if (!(NCPL & 0x0020) && TST(lim, 5))
            up_b(1);
    } else {
        if (CAM)
            return;
        deb_obd(UP_PUC, c_abc_inc_vls_up_puc, c_abc_max_vls_up_puc, 5);
        done(dtc_rec_vls_up_puc__addr, 0xFFDF);
        if (!(NCPL & 0x0020) && !TST(lim, 5) && !(NCPL & 0x0040) && !TST(lim, 6))
            up_b(0);
    }
}

void Diag_DTC_VLS_Up_Stk(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);

    if (!TST(state_lam_ctl2, 13) || SW(0x0A) <= SW(0x12) || SW(0x0A) >= SW(0x14) ||
        B(0x6E) >= c_t_vls_cyc_max_stk || B(0x6D) >= c_t_vls_cyc_max_stk || CAM ||
        lsh_up_bank_1_state_lsh_up != 4)
        return;
    if (TST(puc, 13) || CAM || TST(lim, 3) || (TST(lim, 11) && teg_dyn <= c_temp_min_ls_up)) {
        clr_nena(0xFFAF);
        return;
    }
    if (Sat_Sub_U16(W(0x76), W(0x78)) < c_vls_dif_bol_tol_min) {
        RESULT = 8;
        if (CAM)
            return;
        deb_obd(UP_STK, c_abc_inc_vls_up_stk, c_abc_max_vls_up_stk, 6);
        done(dtc_rec_vls_up_stk__addr, 0xFFBF);
        if (!(NCPL & 0x0040) && TST(lim, 6))
            up_b(2);
    } else {
        if (CAM)
            return;
        deb_obd(UP_STK, c_abc_inc_vls_up_stk, c_abc_max_vls_up_stk, 6);
        done(dtc_rec_vls_up_stk__addr, 0xFFBF);
        if (!(NCPL & 0x0040) && !TST(lim, 6) && !(NCPL & 0x0020) && !TST(lim, 5))
            up_b(0);
    }
}

/* the rear sensor's short to ground (+112H = 1), to battery (2) and open
   circuit (3) */
void Diag_DTC_VLS_Down(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);
    int r = Sat_Add_S16(SW(0x0A) >> 1, SW(0x1E));

    if (!TST(ctl, 0) || !TST(ls_down_cur_carrier, 0) || TST(state_cat_diag, 13) ||
        ZS_U8(lv_cat_diag_cond) <= c_lam_temp_min_cat_dly || r <= SW(0x12) >> 1 || r >= SW(0x14) >> 1) {
        B(0x116) = 0;
        B(0x117) = 0;
    } else if (TST(puc, 15)) {
        B(0x116) = 0;
        B(0x117) = 0;
        clr_nena(0xFEFF);
    } else if (B(0x116) < c_t_dly_vls_down_min_diag) {
        B(0x116)++;
        if (B(0x116) >= c_t_dly_vls_down_min_diag)
            W(0x11C) = W(0xE6);
    } else if (W(0xE6) == W(0x11C)) {
        if (B(0x117) != 0 && B(0x117) < c_t_vls_down_min_scg)
            B(0x117)++;
    } else {
        W(0x11C) = W(0xE6);
        if (W(0x96) < c_vls_down_min_diag) {
            if (B(0x117) < c_t_vls_down_min_scg) {
                B(0x117)++;
            } else {
                W(0x112) = 1;
                B(0x121) |= 2;
                if (W(0xE8) <= c_r_down_max_ls_scg) {
                    RESULT = 2;
                    if (!CAM) {
                        DEB_DOWN();
                        done(dtc_rec_vls_down__addr, 0xFEFF);
                    }
                } else if (!CAM) {
                    DEB_DOWN();
                }
            }
        } else {
            B(0x117) = 0;
            B(0x121) |= 2;
            if (W(0x112) == 1 && !CAM)
                DEB_DOWN();
        }
    }

    if (!TST(puc, 14)) {                        /* short to battery */
        B(0x121) |= 4;
        if (W(0x96) > c_vls_down_max_diag) {
            W(0x112) = 2;
            RESULT = 1;
            if (!CAM) {
                DEB_DOWN();
                done(dtc_rec_vls_down__addr, 0xFEFF);
            }
        } else if (W(0x112) == 2 && !CAM) {
            DEB_DOWN();
        }
    } else {
        clr_nena(0xFEFF);
    }

    if (!TST(ls_down_cur_carrier, 0) || W(0x106) != 4 ||
        (temp_cat_word <= c_temp_cat_down_ls_ready && (CAM || TST(lim, 12)))) {
        B(0x115) = 0;
    } else if (TST(puc, 14)) {
        clr_nena(0xFEFF);
        B(0x115) = 0;
    } else if (W(0x96) > c_vls_down_afl_diag && W(0x96) < c_vls_down_afr_diag) {   /* open circuit */
        if (B(0x115) < c_t_dly_vls_down_oc_diag) {
            B(0x115)++;
            if (B(0x115) >= c_t_dly_vls_down_oc_diag)
                W(0x11A) = W(0xE6);
        } else if (W(0xE6) != W(0x11A)) {
            W(0x11A) = W(0xE6);
            B(0x121) |= 8;
            if (W(0xE8) > c_r_down_min_ls_oc) {
                W(0x112) = 3;
                RESULT = 4;
                if (!CAM) {
                    DEB_DOWN();
                    done(dtc_rec_vls_down__addr, 0xFEFF);
                }
            } else if (W(0x112) == 3 && !CAM) {
                DEB_DOWN();
            }
        }
    } else {
        B(0x115) = 0;
        B(0x121) |= 8;
        if (W(0x112) == 3 && !CAM)
            ZS_U8(dtc_done_vls_down) |= 0x20;
    }

    if (!CAM && (NCPL & 0x0100) && B(0x121) == 0x0E) {
        NCPL &= 0xFEFF;
        if (!TST(lim, 8))
            ZS_U16(dtc_nrdy_1_) &= 0xFEFF;
    }
}

void Diag_DTC_VLS_Down_PUC(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);

    if (!FLAG(lv_puc) || !TST(ls_down_cur_carrier, 0) || W(0x66) <= c_maf_int_min_vls_down_diag ||
        W(0x66) >= c_maf_int_max_vls_down_diag || W(0x106) != 4)
        return;
    if (FLAG(lv_inh_vls_down_puc_diag_1) || CAM || TST(lim, 8) ||
        (TST(lim, 12) && temp_cat_word <= c_temp_cat_down_ls_ready)) {
        clr_nena(0xF9FF);
        return;
    }
    if (W(0x96) > c_vls_down_min_puc) {
        RESULT = 8;
        if (!CAM) {
            deb_obd(DOWN_PUC, c_abc_inc_vls_down_puc, c_abc_max_vls_down_puc, 9);
            done(dtc_rec_vls_down_puc__addr, 0xFDFF);
            if (!(NCPL & 0x0200) && TST(lim, 9)) {
                RESULT = 1;
                imm(DOWN_B, 10);
                done(dtc_rec_p0140__addr, 0xFBFF);
            }
        }
    } else if (!CAM) {
        deb_obd(DOWN_PUC, c_abc_inc_vls_down_puc, c_abc_max_vls_down_puc, 9);
        done(dtc_rec_vls_down_puc__addr, 0xFDFF);
        if (!(NCPL & 0x0200) && !TST(lim, 9) && !(ZS_U16(dtc_ncpl_2_) & 0x0008) && !FLAG(lv_vls_down_plaus_pue_1_err)) {
            imm(DOWN_B, 10);
            done(dtc_rec_p0140__addr, 0xFBFF);
        }
    }
    /* the CPS closes after as many down resets as the debounce needs */
    if (ZS_U8(dtc_vls_down_rst) < 0xFF)
        ZS_U8(dtc_vls_down_rst)++;
    if ((unsigned char)Div_U32_U16_Round(c_abc_max_vls_down_puc, c_abc_inc_vls_down_puc) > ZS_U8(dtc_vls_down_rst))
        PUTFLAG(0, lv_end_vls_down_1_puc);
    else
        PUTFLAG(1, lv_end_vls_down_1_puc);
}
