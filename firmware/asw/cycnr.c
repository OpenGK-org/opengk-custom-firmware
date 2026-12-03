/*
 * Front O2 sensor response diagnoses on bank 1 (the structure at
 * p_lam_bank1, read once on entry as the assembly kept it in R7/R9): the
 * lean/rich switching periods against their expected times by air mass
 * (DiagCP_SetActive: state +14AH, the period ratios and their difference,
 * lv_act_diagcps bit 10, DTC dd290), the cycle times against the maps by
 * speed and load with the delay adaptation's correction
 * (Set_lv_act_diagcps: lv_act_diagcps bit 9, DTC dd29e), and the check's
 * run time (bit 11). Replaces cycnr.a66. The divisions are the assembly's
 * 16-bit DIVU, by values its conditions keep nonzero. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void DiagCP_SetActive(void) __asm__("DIAGCP_SETACTIVE");
void Set_lv_act_diagcps(void) __asm__("SET_LV_ACT_DIAGCPS");
void Set_lv_act_diagcps_43F8(void) __asm__("SET_LV_ACT_DIAGCPS_43F8");
void Diag_DTC_dd290(void) __asm__("DIAG_DTC_DD290");
void Diag_DTC_dd29e(void) __asm__("DIAG_DTC_DD29E");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define act lv_act_diagcps
#define W(k) (*(unsigned *)(bank + (k)))
#define SW(k) (*(int *)(bank + (k)))
#define B(k) (*(unsigned char *)(bank + (k)))
#define SB(k) (*(signed char *)(bank + (k)))

/* without the delay adaptation: only the purge flags' reset */
static void inhibited(unsigned mask)
{
    if (TST(can_fd58, 12) && !TST(lv_cam_ad_di_ivvt, 9))
        ZS_U16(lv_cat_f874) &= mask;
}

/* a completed lean (rich: +2, +4) period: its count, sums and ratio to
   the expected time for the air mass */
static void period(unsigned bank, unsigned k, unsigned tbl_off, unsigned tbl_pag)
{
    unsigned char t;

    Get_Word_Y_Axis(CAL_AT(ldpm_maf_kgh_vls_cycnr), maf_kgh);
    t = Read_Byte_Far(tbl_off, tbl_pag);
    W(0x15E + k)++;
    W(0x16A + 2 * k) = Sat_Add_U16_FFFF(W(0x16A + 2 * k), W(0x15C));
    W(0x16C + 2 * k) = Sat_Add_U16_FFFF(W(0x16C + 2 * k), t);
    B(0x162 + k / 2) = Div_Frac_U16_Q16(W(0x15C), (unsigned)t << 1) >> 9;
    W(0x164 + k) = Sat_Add_U16_FFFF(W(0x164 + k), B(0x162 + k / 2));
}

static void restart(unsigned bank)
{
    W(0x15C) = 0;
    B(0x14A) = 0;
}

void DiagCP_SetActive(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);

    if (TST(state_cat_diag, 1) || !TST(state_lam_ctl2, 13))
        return;
    if (!TST(lv_cat_diag_inh_1, 4)) {
        inhibited(0xFFFE);
        return;
    }
    switch (B(0x14A)) {
    case 2:     /* rich: until the signal goes lean */
        if (W(0x6A) > W(0x158)) {
            W(0x15C) = 0;
        } else if (W(0x15E) > c_sum_cycnr_min_diag) {
            restart(bank);
        } else if (W(0x6A) < W(0x15A)) {
            period(bank, 0, CAL_AT(id_t_vls_cycnr_afl_max__maf_kgh));
            B(0x14A) = 1;
        } else if (W(0x14C) > Sat_Sub_U16(W(0x6A), c_vls_hys)) {
            W(0x15C)++;
        } else {
            restart(bank);
        }
        break;
    case 1:     /* lean: until the signal goes rich */
        if (W(0x6A) < W(0x15A)) {
            W(0x15C) = 0;
        } else if (W(0x160) > c_sum_cycnr_min_diag) {
            restart(bank);
        } else if (W(0x6A) > W(0x158)) {
            period(bank, 2, CAL_AT(id_t_vls_cycnr_afr_max__maf_kgh));
            B(0x14A) = 2;
        } else if (W(0x14C) < Sat_Add_U16_FFFF(W(0x6A), c_vls_hys)) {
            W(0x15C)++;
        } else {
            restart(bank);
        }
        break;
    default:
        if (W(0x6A) < W(0x15A))
            B(0x14A) = 1;
        else if (W(0x6A) > W(0x158))
            B(0x14A) = 2;
        break;
    }
    W(0x14C) = W(0x6A);
    if (W(0x15E) <= c_sum_cycnr_min_diag || W(0x160) <= c_sum_cycnr_min_diag)
        return;

    B(0x169) = W(0x166) / W(0x160);
    B(0x168) = W(0x164) / W(0x15E);
    B(0x17C) = Sat_Sub_S8(B(0x168), B(0x169));
    if (B(0x169) >= c_vls_cycnr_afr_ratio_mv_max || B(0x168) >= c_vls_cycnr_afl_ratio_mv_max ||
        SB(0x17C) <= c_vls_cycnr_dif_min || SB(0x17C) >= c_vls_cycnr_dif_max)
        _putbit(1, act, 10);
    _putbit(1, state_cat_diag, 1);
    Diag_DTC_dd290();
}

/* a cycle time (x 100H) over the map's, / 4, at most 7FH */
static unsigned char ratio(unsigned t, unsigned map)
{
    unsigned r = map != 0 ? (t / map) >> 2 : 0x7F;

    return r < 0x7F ? r : 0x7F;
}

void Set_lv_act_diagcps(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);
    unsigned map, t;
    unsigned fac = (unsigned)c_fac_t_dly_i_ad_ls_frq_diag << 7;

    if (TST(state_cat_diag, 0))
        return;
    if (!TST(lv_cat_diag_inh_1, 4)) {
        inhibited(0xFFFD);
        return;
    }
    W(0x14E)++;
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32_vls_cyc), n_32);
    Get_IP_Word_X_Axis(CAL_AT(ldpm_maf_vls_cyc), maf_word);

    /* rich half-cycle, less the delay adaptation's correction */
    map = Get_IP_Word_3D_Table(CAL_AT(ip_t_vls_cyc_afr_max__n_32__maf));
    t = (unsigned)B(0x6D) << 8;
    if (W(0x2C) == 0 && W(0x28) != 0 && SW(0x30) > 0)
        t = Sub_Floor0_S16(t, Mul_S16_Hi_EAA0(Sat_Sub_S16_Min(SW(0x30), SW(0x2E)), fac));
    B(0x151) = ratio(t, map);
    W(0x154) = Sat_Add_U16_FFFF(W(0x154), B(0x151));
    W(0x172) = Sat_Add_U16_FFFF(W(0x172), B(0x6D));
    W(0x174) = Sat_Add_U16_FFFF(W(0x174), map);

    /* lean half-cycle, plus it */
    map = Get_IP_Word_3D_Table(CAL_AT(ip_t_vls_cyc_afl_max__n_32__maf));
    if (W(0x2C) != 0)
        t = Sat_Add_S16_v2((unsigned)B(0x6E) << 8, Mul_S16_Hi_EAA0(SW(0x32), fac));
    else
        t = Sat_Add_U16_FFFF((unsigned)B(0x6E) << 8, Mul_S16_Hi_EAA0(SW(0x2E), fac));
    B(0x150) = ratio(t, map);
    W(0x152) = Sat_Add_U16_FFFF(W(0x152), B(0x150));

    if (W(0x14E) <= c_sum_cyc_min_diag)
        return;
    B(0x179) = B(0x156) = W(0x152) / W(0x14E);
    B(0x17A) = B(0x157) = W(0x154) / W(0x14E);
    B(0x17B) = Sat_Sub_S8(B(0x156), B(0x157));
    if (B(0x157) > c_vls_cyc_afr_ratio_mv_max || B(0x156) > c_vls_cyc_afl_ratio_mv_max ||
        SW(0x4A) > c_t_dly_i_ad_ls_frq_diag_max || SB(0x17B) > c_vls_cyc_dif_max || SB(0x17B) < c_vls_cyc_dif_min)
        _putbit(1, act, 9);
    _putbit(1, state_cat_diag, 0);
    Diag_DTC_dd29e();
}

/* the check's run time in 10-call steps (lv_act_diagcps bit 11 when
   longer than c_t_ls_frq_diag) */
void Set_lv_act_diagcps_43F8(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);

    if (!TST(lv_cat_diag_inh_1, 4)) {
        B(0x178) = 0;
        return;
    }
    if (B(0x178) >= 10) {
        B(0x178) = 0;
        if (W(0x176) < 0xFFFF)
            W(0x176)++;
    } else {
        B(0x178)++;
    }
    _putbit(W(0x176) > c_t_ls_frq_diag, act, 11);
}
