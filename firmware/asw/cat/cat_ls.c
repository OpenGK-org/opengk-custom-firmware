/*
 * The catalyst's post-start delay (the integrated air mass after a cold
 * start against the delay the catalyst temperature allows), the bank
 * structure's selection with its state words saved, and the two lambda
 * sensor diagnosis groups (scheduler tasks): the rear sensor's signal,
 * DTCs and readiness, then the front sensor's, the catalyst efficiency
 * and the controller's limits, each with its round-robin counters.
 *
 * The groups hand registers on, as the assembly did: every callee keeps
 * R6-R9, so Diag_LS_Down_Response gets the R8/R9 the scheduler left,
 * Diag_LS_Up_Response that R8 and p_lam_bank1 (Group 2 loads R9 with it),
 * Calc_Lam_Ctl_Limits that R7 and Calc_TI_AD_ADD_MMV that R6. The groups
 * take them as c166_regparam (still restored) and pass them on. Replaces
 * cat_ls.a66. Callers read nothing afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

#define RP(r) __attribute__((c166_regparam(r)))

void Calc_Cat_Temp_Dly(void) __asm__("CALC_CAT_TEMP_DLY");
void Set_lv_cam_ad_di_ivvt_b5d8(void) __asm__("SET_LV_CAM_AD_DI_IVVT_B5D8");
void LS_Diag_Group_1(unsigned r8 RP("R8"), unsigned r9 RP("R9")) __asm__("LS_DIAG_GROUP_1");
void LS_Diag_Group_2(unsigned r6 RP("R6"), unsigned r7 RP("R7"), unsigned r8 RP("R8")) __asm__("LS_DIAG_GROUP_2");

void Diag_LS_Down_Response(unsigned r8 RP("R8"), unsigned r9 RP("R9")) __asm__("DIAG_LS_DOWN_RESPONSE");
void Diag_LS_Up_Response(unsigned r8 RP("R8"), unsigned r9 RP("R9")) __asm__("DIAG_LS_UP_RESPONSE");
void Calc_Lam_Ctl_Limits(unsigned r7 RP("R7")) __asm__("CALC_LAM_CTL_LIMITS");
void Calc_TI_AD_ADD_MMV(unsigned r6 RP("R6")) __asm__("CALC_TI_AD_ADD_MMV");

#define V(f, n) void f(void) __asm__(n);
V(Calc_MAF_MMV_Dly, "CALC_MAF_MMV_DLY") V(Calc_LS_Down_Sig, "CALC_LS_DOWN_SIG")
V(Diag_DTC_dd220, "DIAG_DTC_DD220") V(Diag_DTC_dd22e, "DIAG_DTC_DD22E")
V(Diag_Cat_Eff_VlsDown, "DIAG_CAT_EFF_VLSDOWN") V(Diag_FSD_CP_VlsDown, "DIAG_FSD_CP_VLSDOWN")
V(Calc_LSH_Down_OBD2_Temp, "CALC_LSH_DOWN_OBD2_TEMP") V(Calc_RBM_LSH_Down_OBD2, "CALC_RBM_LSH_DOWN_OBD2")
V(Calc_RBM_LS_Down_Swt, "CALC_RBM_LS_DOWN_SWT") V(Calc_RBM_VLS_Down_Plaus, "CALC_RBM_VLS_DOWN_PLAUS")
V(Calc_Inh_FSD_CP, "CALC_INH_FSD_CP") V(Calc_Cat_VLS_Diag, "CALC_CAT_VLS_DIAG")
V(Calc_LS_Up_Amplitude, "CALC_LS_UP_AMPLITUDE") V(Diag_DTC_dd1dab, "DIAG_DTC_DD1DAB")
V(Diag_DTC_dd1f6, "DIAG_DTC_DD1F6") V(Diag_DTC_dd212, "DIAG_DTC_DD212") V(Diag_DTC_dd204, "DIAG_DTC_DD204")
V(Calc_LSH_Up_OBD2_Temp, "CALC_LSH_UP_OBD2_TEMP") V(Check_CatStruct_Stub, "CHECK_CATSTRUCT_STUB")
V(Calc_RBM_VLS_Up_Plaus, "CALC_RBM_VLS_UP_PLAUS") V(Calc_RBM_VLS_Up_Frq, "CALC_RBM_VLS_UP_FRQ")
V(Calc_RBM_LSH_Up_OBD2, "CALC_RBM_LSH_UP_OBD2") V(CanPurge_Set_Close_3, "CANPURGE_SET_CLOSE_3")
V(Check_fd66_Stub, "CHECK_FD66_STUB") V(Calc_LS_Up_Switching, "CALC_LS_UP_SWITCHING")
V(Calc_Cat_MMV, "CALC_CAT_MMV") V(Diag_Cat_Eff_Main, "DIAG_CAT_EFF_MAIN") V(Calc_DynWatch_DYW, "CALC_DYNWATCH_DYW")

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define CAT state_cat_diag
#define W(k) (*(unsigned *)(b + (k)))
#define U8(n) ZS_U8(n)

void Calc_Cat_Temp_Dly(void)
{
    unsigned b = ZS_U16(p_lam_bank1);

    if (!TST(lv_inh_int_puc_1, 3) && ZS_U16(temp_cat_word) > c_temp_cat_dly_puc_min && W(0x106) == 4 &&
        (W(0x66) > c_maf_int_puc_min || W(0x64) > 0)) {
        _putbit(1, CAT, 14);
    } else {
        _putbit(0, CAT, 14);
        W(0x64) = 0;
    }
    if (TST(lv_pl, 2)) {
        /* part load: integrate the air mass */
        if (!TST(CAT, 15)) {
            _putbit(1, CAT, 15);
            _putbit(0, CAT, 13);
            W(0x62) = 0;
        }
        if (TST(lv_inh_fsd_cp, 1))
            W(0x66) = Sat_Add_U16_FFFF(W(0x66), Mul_U16_Hi(maf_kgh, 0x198));
        return;
    }
    if (TST(CAT, 15)) {
        /* the integral to the delay at the end of part load */
        _putbit(0, CAT, 15);
        if (TST(CAT, 14)) {
            unsigned x;

            Get_IP_Word_Y_Axis(CAL_AT(ldp_maf_int_puc_ip_maf_int), W(0x66));
            x = Sat_Add_U16_FFFF(W(0x64), Get_IP_Word_2D_Table(CAL_AT(ip_maf_int_dly_puc__maf_int_puc)));
            W(0x64) = x > c_maf_int_dly_puc_max ? c_maf_int_dly_puc_max : x;
        }
        W(0x66) = 0;
    }
    if (TST(state_lam_ctl, 0) && TST(CAT, 14)) {
        if (W(0x96) > c_vls_puc_dly_max_down) {
            _putbit(0, CAT, 13);
            W(0x64) = 0;
            W(0x62) = 0;
            return;
        }
        _putbit(1, CAT, 13);
        if (TST(lv_inh_fsd_cp, 1)) {
            unsigned f, d;

            Get_IP_Byte_Y_Axis(CAL_AT(ldp_cat_ip_fac_cat_dly_puc), *(unsigned char *)(b + 0x126));
            f = (unsigned)Get_IP_Byte_2D_Table(CAL_AT(ip_fac_cat_dly_puc__cat_diag)) << 8;
            d = Mul_U16_Hi(Mul_U16_Hi(maf_kgh, 0x198), f);
            if (d == 0)
                d = 1;
            W(0x64) = Sat_Sub_U16(W(0x64), d);
        }
        Get_IP_Word_Y_Axis(CAL_AT(ldp_maf_kgh_ip_t_dly_puc), maf_kgh);
        if (TST(lv_inh_fsd_cp, 12) && !TST(lv_cam_ad_di_ivvt, 6))
            W(0x62) = Get_IP_Word_2D_Table(CAL_AT(ip_t_dly_puc_pue__maf_kgh));
        else
            W(0x62) = Get_IP_Word_2D_Table(CAL_AT(ip_t_dly_puc__maf_kgh));
    } else {
        _putbit(0, CAT, 13);
        W(0x62) = 0;
    }
}

static void log_event(unsigned char e)
{
    ((unsigned char *)0xF64EU)[U8(tq_mid_wr)] = e;
    U8(tq_mid_wr) = (U8(tq_mid_wr) + 1) & 0x1F;
    if (U8(tq_mid_wr) == U8(tq_mid_rd)) {
        _putbit(1, sched_flags, 2);
        U8(tq_mid_rd) = (U8(tq_mid_rd) + 1) & 0x1F;
    }
}

void Set_lv_cam_ad_di_ivvt_b5d8(void)
{
    _Bool odd;

    if (conf_lam == 0)
        return;
    if (!TST(lv_cam_ad_di_ivvt, 9)) {
        /* the state words into the bank structure, by field */
        unsigned b = 0xC74C;

        W(0x06) = state_lam_ctl;
        W(0x94) = diag_fd68 & 0x001F;
        W(0xBE) = diag_fd68 & 0xFFE0;
        W(0x46) = state_lam_ctl2 & 0x003F;
        W(0x68) = state_lam_ctl2 & 0xFFC0;
        W(0x148) = CAT & 0x0003;
        W(0x124) = CAT & 0x007C;
        W(0x17E) = CAT & 0x0180;
        W(0x1BC) = CAT & 0x1E00;
        W(0x60) = CAT & 0xE000;
    }
    ZS_U16(p_lam_bank1) = 0xC74C;
    /* every other call (bit 9 toggles): the two log entries */
    odd = TST(lv_cam_ad_di_ivvt, 9);
    _putbit(!odd, lv_cam_ad_di_ivvt, 9);
    if (!odd)
        return;
    log_event(0x12);
    log_event(0x13);
}

void LS_Diag_Group_1(unsigned r8 RP("R8"), unsigned r9 RP("R9"))
{
    if (U8(diag_c242) == 0)
        Calc_MAF_MMV_Dly();
    if (U8(conf_cat_eff) != 1)
        return;
    Calc_LS_Down_Sig();
    if (U8(diag_c242) == 0) {
        Diag_DTC_dd220();
        Diag_DTC_dd22e();
    }
    Diag_Cat_Eff_VlsDown();
    Diag_FSD_CP_VlsDown();
    if (U8(diag_c243) == 0) {
        Calc_LSH_Down_OBD2_Temp();
        Calc_RBM_LSH_Down_OBD2();
        Calc_RBM_LS_Down_Swt();
        Calc_RBM_VLS_Down_Plaus();
    }
    Calc_Inh_FSD_CP();
    Calc_Cat_Temp_Dly();
    if (U8(diag_c242) == 0)
        Calc_Cat_VLS_Diag();
    Diag_LS_Down_Response(r8, r9);
}

/* a round-robin counter: down to 0, then back to n */
#define COUNT(c, n) do { if (U8(c) == 0) U8(c) = (n); else U8(c)--; } while (0)

void LS_Diag_Group_2(unsigned r6 RP("R6"), unsigned r7 RP("R7"), unsigned r8 RP("R8"))
{
    unsigned r9 = ZS_U16(p_lam_bank1);

    Calc_LS_Up_Amplitude();
    if (U8(diag_c242) == 0) {
        Diag_DTC_dd1dab();
        Diag_DTC_dd1f6();
        Diag_DTC_dd212();
    }
    if (U8(diag_c243) == 0) {
        Diag_DTC_dd204();
        Calc_LSH_Up_OBD2_Temp();
        Check_CatStruct_Stub();
        Calc_RBM_VLS_Up_Plaus();
        Calc_RBM_VLS_Up_Frq();
        Calc_RBM_LSH_Up_OBD2();
    }
    CanPurge_Set_Close_3();
    Check_fd66_Stub();
    Calc_LS_Up_Switching();
    if (U8(conf_cat_eff) == 1) {
        Calc_Cat_MMV();
        Diag_Cat_Eff_Main();
    }
    Diag_LS_Up_Response(r8, r9);
    if (U8(diag_c242) == 0 && !TST(lv_cam_ad_di_ivvt, 9))
        Calc_DynWatch_DYW();
    Calc_Lam_Ctl_Limits(r7);
    Calc_TI_AD_ADD_MMV(r6);
    COUNT(diag_c240, 9);
    COUNT(diag_c241, 1);
    COUNT(diag_c242, 9);
    COUNT(diag_c243, 0x63);
}
