/*
 * The front and rear O2 sensor DTCs of bank 1 (the structure at
 * p_lam_bank1): the front sensor's signal against its limits (short to
 * ground / battery, open circuit by its internal resistance at +0C6H, the
 * heater's closed loop), its response in power-up cut (dd1f6) and when
 * stuck (dd204), the rear sensor's (dd220, dd22e), the CPS error
 * (Set_lv_cps_err) and the DTC refresh of all of them (dd1da). Per DTC
 * record (0D1DAH ...): its update, lv_lam_lim_1_err's bit from
 * dtc_status_work bit 6, and when its done byte (record + 0AH) has bit 5,
 * the DTC's bit in diag_f864 cleared. The structure's +120H/+121H collect
 * which checks ran (0EH: all three). Replaces vls_struct.a66. Callers
 * read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Set_lv_cps_err(void) __asm__("SET_LV_CPS_ERR");
void Diag_DTC_dd1da(void) __asm__("DIAG_DTC_DD1DA");
void Diag_DTC_dd212(void) __asm__("DIAG_DTC_DD212");
void Diag_DTC_dd1dab(void) __asm__("DIAG_DTC_DD1DAB");
void Check_fd66_Stub(void) __asm__("CHECK_FD66_STUB");
void Check_CatStruct_Stub(void) __asm__("CHECK_CATSTRUCT_STUB");
void Diag_DTC_dd1f6(void) __asm__("DIAG_DTC_DD1F6");
void Diag_DTC_dd204(void) __asm__("DIAG_DTC_DD204");
void Diag_DTC_dd220(void) __asm__("DIAG_DTC_DD220");
void Diag_DTC_dd22e(void) __asm__("DIAG_DTC_DD22E");

void Check_N_Window(unsigned p) __asm__("CHECK_N_WINDOW");
void DTC_Status_Proc_3(unsigned code) __asm__("DTC_STATUS_PROC_3");
void DTC_Update_Debounced(unsigned rec, unsigned dtc, unsigned inc, unsigned max) __asm__("DTC_UPDATE_DEBOUNCED");
void DTC_Update_Debounced_OBD(unsigned rec, unsigned dtc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED_OBD");
void DTC_Update_Immediate(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMMEDIATE");
void Eval_DTC_Status(unsigned bit) __asm__("EVAL_DTC_STATUS");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define W(k) (*(unsigned *)(bank + (k)))
#define SW(k) (*(int *)(bank + (k)))
#define B(k) (*(unsigned char *)(bank + (k)))
#define CAM TST(lv_cam_ad_di_ivvt, 9)
#define ctl state_lam_ctl
#define puc lv_inh_int_puc_1
#define lim lv_lam_lim_1_err
#define F864 ZS_U16(diag_f864)
#define F872 ZS_U16(g_f872)
#define RESULT ZS_U8(dtc_test_result)

/* the records: status record, DTC descriptor */
#define UP 0xD1DA, 0x53D0
#define UP_PUC 0xD1F6, 0x53FC
#define UP_STK 0xD204, 0x5412
#define UP_B 0xD1E8, 0x53E6
#define UP_C 0xD212, 0x5428
#define DOWN 0xD220, 0x543E
#define DOWN_PUC 0xD22E, 0x5454
#define DOWN_B 0xD23C, 0x546A

/* the DTC's bit in diag_f864 cleared when its record is done */
static void done(unsigned rec, unsigned mask)
{
    if (*(unsigned char *)(rec + 10) & 0x20)
        F864 &= mask;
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

/* g_f872's bits cleared (with the ignition-on flags, unless IVVT) */
static void clr_f872(unsigned mask)
{
    if (TST(can_fd58, 9) && TST(can_fd58, 11) && !CAM)
        F872 &= mask;
}

void Set_lv_cps_err(void)
{
    ZS_U8(lv_cps_d2c9) = 1;
    DTC_Update_Immediate(0xD2C8, 0x5546);
    _putbit(TST(dtc_status_work, 6), lv_cps_err, 4);
    if (ZS_U8(diag_d2d2) & 0x20)
        ZS_U16(dtc_st_grp_cp) &= 0xFFEF;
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

void Diag_DTC_dd1da(void)
{
    if (conf_lam == 0)
        return;
    ZS_U16(dtc_mux_vls_up) = mux(ZS_U8(dtc_st_vls_up));
    ZS_U8(dtc_vls_up_sub) = 0;
    RESULT = 0;
    ZS_U8(dtc_flg_vls_up) = 1;
    DEB_UP();
    done(0xD1DA, 0xFFF7);
    ZS_U8(dtc_flg_vls_up_puc) = 1;
    deb_obd(UP_PUC, c_abc_inc_vls_up_puc, c_abc_max_vls_up_puc, 5);
    done(0xD1F6, 0xFFDF);
    ZS_U8(dtc_flg_vls_up_stk) = 1;
    deb_obd(UP_STK, c_abc_inc_vls_up_stk, c_abc_max_vls_up_stk, 6);
    done(0xD204, 0xFFBF);
    ZS_U8(dtc_flg_vls_up_b) = 1;
    imm(UP_B, 4);
    done(0xD1E8, 0xFFEF);
    ZS_U8(dtc_flg_vls_up_c) = 1;
    imm(UP_C, 7);
    done(0xD212, 0xFF7F);
    if (conf_cat_eff != 1)
        return;
    ZS_U16(dtc_mux_vls_down) = mux(ZS_U8(dtc_st_vls_down));
    ZS_U8(dtc_vls_down_sub) = 0;
    ZS_U8(dtc_flg_vls_down) = 1;
    DEB_DOWN();
    done(0xD220, 0xFEFF);
    ZS_U8(dtc_flg_vls_down_puc) = 1;
    deb_obd(DOWN_PUC, c_abc_inc_vls_down_puc, c_abc_max_vls_down_puc, 9);
    done(0xD22E, 0xFDFF);
    ZS_U8(dtc_vls_down_rst) = 0;
    _putbit(0, lv_cp_set_close, 8);
}

/* the heater-related DTC (record 0D212H, status 17H) */
static void up_c(int proc)
{
    Eval_DTC_Status(0x17);
    imm(UP_C, 7);
    done(0xD212, 0xFF7F);
    if (proc)
        DTC_Status_Proc_3(0x17);
}

void Diag_DTC_dd212(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);

    if (!TST(can_fd58, 11) || !TST(ctl, 0) || tco <= c_tco_min_lam_lim_diag)
        return;
    if (TST(lv_cps_err, 5) || TST(lv_cps_err, 6) || CAM || TST(lim, 13)) {
        if (!CAM)
            F872 &= 0xFF7F;
        return;
    }
    if (!TST(lv_inh_fsd_cp, 7) && (TST(ctl, 3) || TST(ctl, 2)) && conf_cat_eff == 1)
        Check_N_Window(0xC952);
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
void Diag_DTC_dd1dab(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);

    if (TST(ctl, 0) && TST(ctl, 3) && !TST(lv_cps_err, 5) && !TST(lv_cps_err, 6) && !TST(puc, 10)) {
        B(0x120) |= 2;
        if (B(0x118) < c_t_dly_lam_lim_vls_diag) {
            B(0x118)++;
            goto high;
        }
        if (!CAM)
            _putbit(1, lv_cp_set_close, 7);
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
                done(0xD1DA, 0xFFF7);
            }
            goto high;
        }
        if (W(0x110) != 1)
            goto high;
        if (CAM || ZS_U8(dtc_flg_vls_up) == 0) {
            B(0x118) = 0;
            B(0x119) = 0;
            if (!CAM)
                _putbit(0, lv_cp_set_close, 7);
        }
        if (!CAM)
            DEB_UP();
        goto high;
    }
    if (TST(ctl, 0) && !TST(lv_cps_err, 5) && !TST(lv_cps_err, 6) && !TST(puc, 10)) {
        B(0x120) |= 2;
        if (B(0x122) > c_t_lam_lim_aft_lscl && W(0x110) == 1 && !CAM)
            ZS_U8(dtc_done_vls_up) |= 0x20;
    } else if ((TST(lv_cps_err, 5) || TST(lv_cps_err, 6)) && !CAM) {
        F872 &= 0xFFF7;
    }
    B(0x118) = 0;
    B(0x119) = 0;
    if (!CAM)
        _putbit(0, lv_cp_set_close, 7);

high:
    if (!TST(puc, 9)) {                         /* short to battery */
        B(0x120) |= 4;
        if (W(0x6A) > c_vls_up_max_diag) {
            W(0x110) = 2;
            RESULT = 1;
            if (!CAM) {
                DEB_UP();
                done(0xD1DA, 0xFFF7);
            }
        } else if (W(0x110) == 2 && !CAM) {
            DEB_UP();
        }
    }
    if (TST(puc, 11)) {
        B(0x114) = 0;
        if (TST(can_fd58, 9) && TST(can_fd58, 11) && !CAM)
            F872 &= 0xFFF7;
        goto out;
    }
    if (TST(lv_cp_set_close, 12)) {             /* the heater's closed loop */
        B(0x120) |= 8;
        W(0x110) = 4;
        RESULT = 4;
        if (!CAM) {
            deb(UP, c_abc_max_vls_up, c_abc_max_vls_up, 3);
            done(0xD1DA, 0xFFF7);
        }
        goto out;
    }
    if (W(0x6A) > c_vls_up_afl_diag && W(0x6A) < c_vls_up_afr_diag) {   /* open circuit */
        if (!TST(ctl, 0) || CAM || lsh_up_bank_1_state_lsh_up != 4) {
            B(0x114) = 0;
        } else if (TST(lim, 11) && teg_dyn <= c_temp_min_ls_up) {
            B(0x114) = 0;
            F872 &= 0xFFF7;
        } else if (B(0x114) >= c_t_dly_vls_up_oc_diag && W(0xC6) > c_r_up_min_vls_up_oc) {
            B(0x120) |= 8;
            W(0x110) = 3;
            RESULT = 4;
            if (!CAM) {
                DEB_UP();
                done(0xD1DA, 0xFFF7);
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
    _putbit(TST(lv_cp_set_close, 7), lv_cp_set_close, 6);
    if (!CAM && (F864 & 0x0008) && B(0x120) == 0x0E) {
        F864 &= 0xFFF7;
        if (!TST(lim, 3))
            ZS_U16(obd_mode06_avail2) &= 0xFFF7;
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
    done(0xD1E8, 0xFFEF);
}

void Diag_DTC_dd1f6(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);

    if (!TST(lv_pl, 2) || !TST(state_lam_ctl2, 8) || W(0x66) <= c_maf_int_min_vls_up_diag ||
        W(0x66) >= c_maf_int_max_vls_up_diag || CAM || lsh_up_bank_1_state_lsh_up != 4)
        return;
    if (TST(puc, 12) || CAM || TST(lim, 3) || (TST(lim, 11) && teg_dyn <= c_temp_min_ls_up)) {
        clr_f872(0xFFCF);
        return;
    }
    if (W(0x6A) > c_vls_up_min_puc) {
        RESULT = 8;
        if (CAM)
            return;
        deb_obd(UP_PUC, c_abc_inc_vls_up_puc, c_abc_max_vls_up_puc, 5);
        done(0xD1F6, 0xFFDF);
        if (!(F864 & 0x0020) && TST(lim, 5))
            up_b(1);
    } else {
        if (CAM)
            return;
        deb_obd(UP_PUC, c_abc_inc_vls_up_puc, c_abc_max_vls_up_puc, 5);
        done(0xD1F6, 0xFFDF);
        if (!(F864 & 0x0020) && !TST(lim, 5) && !(F864 & 0x0040) && !TST(lim, 6))
            up_b(0);
    }
}

void Diag_DTC_dd204(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);

    if (!TST(state_lam_ctl2, 13) || SW(0x0A) <= SW(0x12) || SW(0x0A) >= SW(0x14) ||
        B(0x6E) >= c_t_vls_cyc_max_stk || B(0x6D) >= c_t_vls_cyc_max_stk || CAM ||
        lsh_up_bank_1_state_lsh_up != 4)
        return;
    if (TST(puc, 13) || CAM || TST(lim, 3) || (TST(lim, 11) && teg_dyn <= c_temp_min_ls_up)) {
        clr_f872(0xFFAF);
        return;
    }
    if (Sat_Sub_U16(W(0x76), W(0x78)) < c_vls_dif_bol_tol_min) {
        RESULT = 8;
        if (CAM)
            return;
        deb_obd(UP_STK, c_abc_inc_vls_up_stk, c_abc_max_vls_up_stk, 6);
        done(0xD204, 0xFFBF);
        if (!(F864 & 0x0040) && TST(lim, 6))
            up_b(2);
    } else {
        if (CAM)
            return;
        deb_obd(UP_STK, c_abc_inc_vls_up_stk, c_abc_max_vls_up_stk, 6);
        done(0xD204, 0xFFBF);
        if (!(F864 & 0x0040) && !TST(lim, 6) && !(F864 & 0x0020) && !TST(lim, 5))
            up_b(0);
    }
}

/* the rear sensor's short to ground (+112H = 1), to battery (2) and open
   circuit (3) */
void Diag_DTC_dd220(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);
    int r = Sat_Add_S16(SW(0x0A) >> 1, SW(0x1E));

    if (!TST(ctl, 0) || !TST(diag_fd68, 0) || TST(state_cat_diag, 13) ||
        ZS_U8(lv_cat_diag_cond) <= c_lam_temp_min_cat_dly || r <= SW(0x12) >> 1 || r >= SW(0x14) >> 1) {
        B(0x116) = 0;
        B(0x117) = 0;
    } else if (TST(puc, 15)) {
        B(0x116) = 0;
        B(0x117) = 0;
        clr_f872(0xFEFF);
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
                        done(0xD220, 0xFEFF);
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
                done(0xD220, 0xFEFF);
            }
        } else if (W(0x112) == 2 && !CAM) {
            DEB_DOWN();
        }
    } else {
        clr_f872(0xFEFF);
    }

    if (!TST(diag_fd68, 0) || W(0x106) != 4 ||
        (temp_cat_word <= c_temp_cat_down_ls_ready && (CAM || TST(lim, 12)))) {
        B(0x115) = 0;
    } else if (TST(puc, 14)) {
        clr_f872(0xFEFF);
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
                    done(0xD220, 0xFEFF);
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

    if (!CAM && (F864 & 0x0100) && B(0x121) == 0x0E) {
        F864 &= 0xFEFF;
        if (!TST(lim, 8))
            ZS_U16(obd_mode06_avail2) &= 0xFEFF;
    }
}

void Diag_DTC_dd22e(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);

    if (!TST(lv_pl, 2) || !TST(diag_fd68, 0) || W(0x66) <= c_maf_int_min_vls_down_diag ||
        W(0x66) >= c_maf_int_max_vls_down_diag || W(0x106) != 4)
        return;
    if (TST(lv_cat_diag_inh_1, 0) || CAM || TST(lim, 8) ||
        (TST(lim, 12) && temp_cat_word <= c_temp_cat_down_ls_ready)) {
        clr_f872(0xF9FF);
        return;
    }
    if (W(0x96) > c_vls_down_min_puc) {
        RESULT = 8;
        if (!CAM) {
            deb_obd(DOWN_PUC, c_abc_inc_vls_down_puc, c_abc_max_vls_down_puc, 9);
            done(0xD22E, 0xFDFF);
            if (!(F864 & 0x0200) && TST(lim, 9)) {
                RESULT = 1;
                imm(DOWN_B, 10);
                done(0xD23C, 0xFBFF);
            }
        }
    } else if (!CAM) {
        deb_obd(DOWN_PUC, c_abc_inc_vls_down_puc, c_abc_max_vls_down_puc, 9);
        done(0xD22E, 0xFDFF);
        if (!(F864 & 0x0200) && !TST(lim, 9) && !(ZS_U16(dtc_st_grp_cp) & 0x0008) && !TST(lv_cps_err, 3)) {
            imm(DOWN_B, 10);
            done(0xD23C, 0xFBFF);
        }
    }
    /* the CPS closes after as many down resets as the debounce needs */
    if (ZS_U8(dtc_vls_down_rst) < 0xFF)
        ZS_U8(dtc_vls_down_rst)++;
    if ((unsigned char)Div_U32_U16_Round(c_abc_max_vls_down_puc, c_abc_inc_vls_down_puc) > ZS_U8(dtc_vls_down_rst))
        _putbit(0, lv_cp_set_close, 8);
    else
        _putbit(1, lv_cp_set_close, 8);
}
