/*
 * The automatic transmission's torque converter load (tq_conv, ramped in
 * and out by a small state machine) and the catalyst-heating torque
 * reserve. Replaces conv.a66.
 *
 * The converter runs every call under condition bit 14 and every other
 * call otherwise (lv_act_aj bit 8 toggles each call); its timers count in
 * calls, halved with the slower rate (shift 2 instead of 1). lv_act_aj
 * bit 7 keeps abs_def bit 2 (the transmission engaged), bit 6 the
 * anti-jerk delay passed. The flag bits are written with _putbit
 * (BSET/BCLR): compiler issue 33. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Set_Dc332_ef0(void) __asm__("SET_DC332_EF0");
void Calc_TQ_Add_CH(void) __asm__("CALC_TQ_ADD_CH");
void Reset_tq_conv_036(void) __asm__("RESET_TQ_CONV_036");
void Calc_TqConverter(void) __asm__("CALC_TQCONVERTER");

#define BIT(n) (1U << (n))
#define TST(w, n) (((w) & BIT(n)) != 0)
#define aj lv_act_aj
#define st_conv  ZS_S16(st_tq_conv)
#define conv_sm  ZS_U8(st_tq_conv_sm)
#define conv_dly ZS_U8(tq_conv_dly)
#define conv_stp ZS_S16(tq_conv_step)
#define aj_ctr   ZS_U8(tq_conv_aj_ctr)

#define IP_TQ_ADD_CH_LO  IP3D(0x4BFA)   /* over n_32, tqi_req_tra */
#define IP_FAC_CH        IP3D(0x4C06)   /* over t_ast, tco_st */
#define IP_TQ_ADD_CH_IS  IP3D(0x4C12)   /* over n_32, tqi_req_tra */
#define IP_N_TUR_CONV    IP3D(0x4C1E)   /* over gr_at, vs */
#define IP_FAC_TQ_TRA    IP3D(0x4C2A)   /* over t_tq_conv_tra, toil_gb_inter */

static inline __attribute__((always_inline)) int ofs(unsigned v)
{
    return (int)(v + 0x8000U);
}

static int max0(int a)
{
    return a > 0 ? a : 0;
}

void Set_Dc332_ef0(void)
{
    ZS_U8(g_c332) = 1;
}

/* With catalyst heating (lv_ch bit 3): the reserve from the maps (the idle
   one under condition bit 14), scaled by the start-time factor and
   fac_ch_red; its actual part (at most tq_add_req_act) and that part
   filtered upward. Otherwise both fall by c_tq_add_ch_lgrd a call to 0. */
void Calc_TQ_Add_CH(void)
{
    unsigned f;
    int t;

    if (TST(lv_ch, 3)) {
        f = Get_IP_Byte_3D_Table_DWord_XByte_YWord(IP_FAC_CH, t_ast, tco_st);
        f = (unsigned)fac_ch_red * f;
        tq_add_ch = MulDiv_S16_Sat(ofs(Get_IP_Word_3D_Table_DWord_XWord_YByte(
                                       TST(lv_cdn_diag_maf_dif_ch_int, 14) ? IP_TQ_ADD_CH_IS
                                                                           : IP_TQ_ADD_CH_LO,
                                       n_32, tqi_req_tra)),
                                   f, 0x4000);
        tq_add_req_act_ch = tq_add_ch >= tq_add_req_act ? tq_add_req_act : tq_add_ch;
        if (tq_add_req_act_fil_ch < tq_add_req_act_ch) {
            t = (int)Sat_Add_U16(c_tq_add_ch_fil_lgrd, (unsigned)tq_add_req_act_fil_ch);
            tq_add_req_act_fil_ch = t > tq_add_req_act_ch ? tq_add_req_act_ch : t;
        } else {
            tq_add_req_act_fil_ch = tq_add_req_act_ch;
        }
        return;
    }
    if (tq_add_ch > tq_add_req_act)
        tq_add_ch = tq_add_req_act;
    if (tq_add_ch > 0)
        tq_add_ch = max0(Sat_Sub_S16_Min(tq_add_ch, (int)c_tq_add_ch_lgrd));
    if (tq_add_req_act_fil_ch > 0)
        tq_add_req_act_fil_ch = max0(Sat_Sub_S16_Min(tq_add_req_act_fil_ch, (int)c_tq_add_ch_lgrd));
}

void Reset_tq_conv_036(void)
{
    tq_conv = 0;
    t_tq_conv_tra = 0;
}

/* a timer map over the given temperature, in calls */
static unsigned char t_map(unsigned ax_off, unsigned ax_pag, unsigned char x, unsigned off,
                           unsigned pag, unsigned sh)
{
    Get_IP_Byte_Y_Axis(ax_off, ax_pag, x);
    return (unsigned char)((unsigned)Get_IP_Byte_2D_Table(off, pag) >> sh);
}

/* the ramp step that reaches st_tq_conv in the given time (at least 1) */
static void ramp_step(unsigned char t)
{
    int s;

    if (st_conv == 0) {
        conv_stp = 0;
        return;
    }
    s = Div_S16_Round_Sat(st_conv, t);
    conv_stp = s > 1 ? s : 1;
}

/* The converter load the transmission reports through the slip (the
   turbine speed over n_sp_is): st_tq_conv. tq_conv follows it: after a
   delay ramps up to it (state 1), holds it (2), ramps down when the
   transmission disengages (3). */
void Calc_TqConverter(void)
{
    unsigned sh = TST(lv_cdn_diag_maf_dif_ch_int, 14) ? 1 : 2;
    unsigned f, b, q;

    if (!TST(lv_cdn_diag_maf_dif_ch_int, 14) && !TST(aj, 8))
        goto out;
    if (!TST(abs_def, 4)) {
        tq_conv = 0;
        _putbit(0, aj, 6);
        t_tq_conv_tra = 0;
        goto out;
    }
    if (lc_n_tur_conv_etcu_act != 0 && !TST(lv_asr_req, 9) && vs >= c_vs_min_n_tur_conv_etcu)
        n_tur_conv_inter = n_tur_conv;
    else
        n_tur_conv_inter = ofs(Get_IP_Word_3D_Table_DWord_XByte_YByte(IP_N_TUR_CONV, gr_at, vs));
    if (lc_toil_gb_etcu_act != 0 && !TST(lv_asr_req, 8))
        toil_gb_inter = toil_gb;
    else
        toil_gb_inter = toil;
    if (TST(abs_def, 2))
        t_tq_conv_tra = (unsigned char)Sat_Add_U8(t_tq_conv_tra, 1U << sh);
    else
        t_tq_conv_tra = 0;
    n_ratio_conv = (unsigned char)Div_Ratio_U8_Sat((unsigned)Max0_S16(n_tur_conv_inter), n_sp_is);
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_toil_gb_inter_fac_conv), toil_gb_inter);
    f = Get_IP_Word_2D_Table(CAL_AT(ip_fac_conv));
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_n_ratio_conv_fac_tq_conv), n_ratio_conv);
    b = (unsigned)Get_IP_Byte_3D_Table_DWord_XByte_YByte(IP_FAC_TQ_TRA, t_tq_conv_tra,
                                                         toil_gb_inter) << 8;
    q = multipied_r12_r13_UGT_r14_rets_r4(n_sp_is, n_sp_is, 0x40);
    q = Mul_Q15_Sat(Get_IP_Word_2D_Table(CAL_AT(ip_fac_tq_conv)), q);
    q = Sat_Add_S16_v2(Mul_U16_Hi(f, q), tq_dif_is_ad_conv);
    q = multipied_r12_r13_UGT_r14_rets_r4(q, b, 0x6400);
    st_conv = (int)q < 0 ? 0 : (int)q;

    switch (conv_sm) {
    case 0:
        if (!TST(abs_def, 2)) {
            tq_conv = 0;
            break;
        }
        if (!TST(aj, 7))
            conv_dly = t_map(CAL_AT(ldp_toil_gb_inter_t_dly_conv), toil_gb_inter,
                             CAL_AT(ip_t_dly_conv), sh);
        if (conv_dly > 0)
            conv_dly--;
        if (conv_dly == 0) {
            conv_sm = 1;
            if (st_conv != 0)
                ramp_step(t_map(CAL_AT(ldp_toil_gb_t_ramp_conv_pos), toil_gb,
                                CAL_AT(ip_t_ramp_conv_pos), sh));
            else
                conv_stp = 0;
        }
        break;
    case 1:
        if (TST(abs_def, 2)) {
            if (tq_conv >= st_conv) {
                conv_sm = 2;
            } else {
                int t = Sat_Add_S16(tq_conv, conv_stp);
                tq_conv = t >= st_conv ? st_conv : t;
            }
            break;
        }
        /* fall through: disengaged */
    case 2:
        if (conv_sm == 2 && TST(abs_def, 2)) {
            tq_conv = st_conv;
            break;
        }
        conv_sm = 3;
        if (st_conv != 0)
            ramp_step(t_map(CAL_AT(ldp_toil_gb_t_ramp_conv_neg), toil_gb,
                            CAL_AT(ip_t_ramp_conv_neg), sh));
        else
            conv_stp = 0;
        break;
    case 3:
        if (tq_conv == 0) {
            conv_sm = 0;
        } else if (TST(abs_def, 2) && !TST(aj, 7)) {
            conv_sm = 1;
        } else {
            int d = (int)((unsigned)tq_conv - (unsigned)conv_stp);
            tq_conv = d < 0 ? 0 : d;
        }
        break;
    default:
        conv_sm = 0;
        tq_conv = 0;
        conv_dly = 0;
        break;
    }

    /* the anti-jerk delay after the transmission engages */
    if (!TST(aj, 7) || !TST(abs_def, 2)) {
        aj_ctr = t_map(CAL_AT(ldp_toil_gb_inter_t_dly_n_sp_is), toil_gb_inter,
                       CAL_AT(ip_t_dly_n_sp_is), sh);
        _putbit(TST(abs_def, 2), aj, 7);
    }
    if (!TST(aj, 7))
        _putbit(0, aj, 6);
    else if (aj_ctr > 0)
        aj_ctr--;
    else
        _putbit(1, aj, 6);
out:
    _putbit(!TST(aj, 8), aj, 8);
}
