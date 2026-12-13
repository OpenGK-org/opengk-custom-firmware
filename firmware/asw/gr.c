/*
 * The gear and the drive train (manual gearbox; with an automatic, the
 * TCU's gear): the speed/vehicle-speed ratio (n_vs_ratio, filtered by
 * speed and gear), the gear it gives (gr_sub) accepted as gr_mt after
 * c_gear_dly_n calls of the same answer (sooner from neutral: t_plaus_gr,
 * t_not_plaus_gr; the last answer in gr_sub_prev, the last gear in gr_mt_last),
 * held while the speed gradient changes direction (lv_ch bits 12-14);
 * and whether the drive train is engaged (lv_ch bit 6: the clutch switch,
 * or the speed rise after a shift (bits 10/11), the throttle, the speed
 * difference to the reference and its change, power-up cut; bit 8 the
 * last power-up cut flag). Replaces gr.a66. Callers read no registers
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "bits.h"

#define cdn lv_cdn_diag_maf_dif_ch_int
#define B(n) ZS_U8(n)
#define W(n) ZS_U16(n)

/* drive train engaged; the timers that lead there cleared */
static void engaged(void)
{
    PUTFLAG(1, lv_dt);
    t_dt_is_shift = 0;
    t_pv_av_gr_sub = 0;
}

void DriveTrain_Engaged(void)
{
    unsigned r;
    int d;

    if (TST(cdn, 11)) {
        PUTFLAG(0, lv_dt);
        return;
    }
    if (FLAG(lv_at)) {                      /* automatic */
        PUTFLAG(TST(abs_def, 2) && vs >= c_vs_min_dt, lv_dt);
        return;
    }
    if (lc_dt_cs_use != 0) {                    /* the clutch switch */
        if (!TST(lv_ch, 7) && FLAG(lv_dt))
            PUTFLAG(0, lv_dt);
        else if (gr_mt == 0 && vs < c_vs_min_dt)
            PUTFLAG(0, lv_dt);
        else if (FLAG(lv_dt))
            ;
        else if (vs > c_vs_min_dt && gr_mt == 0)
            PUTFLAG(0, lv_dt);
        else if (n_grd > c_n_grd_min_dt)
            PUTFLAG(1, lv_dt);
        _putbit(FLAG(lv_dt), lv_ch, 7);
        return;
    }

    /* the speed rising after a shift (bit 10), from its start (bit 11) */
    if (pv_av == 0 && vs > c_vs_n_rise_gear_shift && n_eng > c_n_rise_gear_shift && FLAG(lv_dt)) {
        if (FLAG(lv_n_gear_shift_beg_auth)) {
            n_gear_shift_beg = n_eng;
            PUTFLAG(0, lv_n_gear_shift_beg_auth);
            t_n_rise_gear_shift = c_t_n_rise_gear_shift;
        }
        if (Sat_Add_U16_FFFF(n_gear_shift_beg,
                             Get_IP_Word_3D_Table_DWord_XByte_YWord(IP3D(ip3d_n_gear_shift_ofs__near), maf_word, gear)) < n_eng &&
            t_n_rise_gear_shift != 0) {
            PUTFLAG(1, lv_n_rise_gear_shift);
            PUTFLAG(1, lv_n_gear_shift_beg_auth);
        } else {
            PUTFLAG(0, lv_n_rise_gear_shift);
        }
        if (t_n_rise_gear_shift != 0)
            t_n_rise_gear_shift--;
    } else {
        PUTFLAG(0, lv_n_rise_gear_shift);
        PUTFLAG(1, lv_n_gear_shift_beg_auth);
    }

    if (vs < c_vs_min_dt) {
        PUTFLAG(0, lv_dt);
        t_dt_trans = 0;
    } else if (TST(cdn, 14) && lc_clu_swi_hw != 0) {
        if (TST(lv_lam_fd2c, 10)) {
            PUTFLAG(0, lv_dt);
        } else {
            PUTFLAG(1, lv_dt);
            t_dt_trans = 0;
        }
    } else if (FLAG(lv_dt)) {                 /* engaged: open on a shift */
        int open = B(gr_mt_prev) != 0 && gr_mt != B(gr_mt_prev) &&
                   (((unsigned)c_n_32_gr_max << 5) < n_eng || tqi_req_driv < c_tqi_req_driv_gr_min);

        if (!open && pv_av < c_pv_av_dt_close_max) {
            r = Abs_S16(n_dif_ref_lpf_aj);
            open = r > Get_IP_Word_3D_Table_DWord_XByte_YByte(IP3D(ip3d_n_dif_ref_lpf_aj_min__near), gear, toil);
        }
        if (open || FLAG(lv_n_rise_gear_shift))
            PUTFLAG(0, lv_dt);
        t_dt_trans = 0;
    } else {
        if (FLAG(lv_puc)) {                    /* power-up cut */
            if (n_grd > c_n_grd_min_dt_puc) {
                if (!TST(lv_ch, 8))
                    t_dt_trans = 0;
                if (t_dt_trans >= c_t_dt_trans_puc)
                    engaged();
                else if (gr_sub == 0)
                    t_dt_trans = 0;
                else
                    t_dt_trans++;
            } else {
                t_dt_trans = 0;
            }
        } else {
            r = Get_IP_Word_2D_Table_DWord_YByte(IP2D(ip2d_n_dif_ref_lpf_aj_max__near), vs);
            if (pv_av > c_pv_av_dt_open_min && n_vs_ratio_fil < c_n_vs_ratio_fil_min &&
                Abs_S16(n_dif_ref_lpf_aj) < r) {
                if (TST(lv_ch, 8))
                    t_dt_trans = 0;
                if (t_dt_trans >= c_t_dt_trans_max)
                    engaged();
                else
                    t_dt_trans++;
            } else {
                d = Sat_Sub_S16(n_dif_ref_lpf_aj, ZS_S16(n_dif_ref_lpf_aj_prev));
                if (pv_av > c_pv_av_dt_open_2_min &&
                    (((int)r < n_dif_ref_lpf_aj && d < c_n_dif_ref_lpf_aj_grd_max) ||
                     ((int)(0U - r) > n_dif_ref_lpf_aj && d > c_n_dif_ref_lpf_aj_grd_min)))
                    engaged();
                t_dt_trans = 0;
                if (gr_sub != 0 && TST(cdn, 14)) {
                    if (TST(lv_ch, 8))
                        t_dt_is_shift = 0;
                    if (t_dt_is_shift > c_t_dt_is_shift)
                        engaged();
                    else
                        t_dt_is_shift++;
                } else {
                    t_dt_is_shift = 0;
                }
            }
            if (pv_av > c_pv_av_gr_sub && gr_sub != 0) {
                if (TST(lv_ch, 8))
                    t_pv_av_gr_sub = 0;
                if (t_pv_av_gr_sub > c_t_pv_av_gr_sub) {
                    engaged();
                    t_dt_trans = 0;
                } else {
                    t_pv_av_gr_sub++;
                }
            } else {
                t_pv_av_gr_sub = 0;
            }
        }
        _putbit(FLAG(lv_puc), lv_ch, 8);
    }
    W(n_dif_ref_lpf_aj_prev) = n_dif_ref_lpf_aj;
    B(gr_mt_prev) = gr_mt;
}

void Init_GearRatio(void)
{
    B(gr_sub_prev) = 0;
    PUTFLAG(0, lv_n_grd_pos_prev);
    PUTFLAG(0, lv_n_grd_pos);
    t_not_plaus_gr = 0;
    t_plaus_gr = 0;
    t_gr_chg_lim = 0;
    gr_at = 0;
    gr_sub = 0;
    gear = 0;
    n_vs_ratio = 0;
    B(gr_mt_last) = 0;
    gr_mt = 0;
    PUTFLAG(1, lv_wide_rng_act_gr);
}

/* gr_sub accepted as the gear after dly calls of the same answer (from
   neutral, only with a delay of 0), neutral after dly0 calls without one */
static void accept(unsigned char dly, unsigned char dly0, int last_gear)
{
    if (gr_sub != 0) {
        if (B(gr_sub_prev) == 0) {
            t_not_plaus_gr = 0;
            t_plaus_gr++;
            if (dly != 0)
                return;
        } else if (t_plaus_gr < dly) {
            t_plaus_gr++;
            return;
        }
        if (last_gear)
            B(gr_mt_last) = gr_sub;
        gr_mt = gr_sub;
        t_plaus_gr = 0;
    } else {
        if (B(gr_sub_prev) != 0) {
            t_plaus_gr = 0;
            t_not_plaus_gr++;
            if (dly0 != 0)
                return;
        } else if (t_not_plaus_gr < dly0) {
            t_not_plaus_gr++;
            return;
        }
        gr_mt = 0;
        t_not_plaus_gr = 0;
    }
}

void GearRatio_Detect(void)
{
    unsigned a;

    if (TST(cdn, 11) || FLAG(lv_st)) {
        gr_at = 0;
        gr_mt = 0;
        n_vs_ratio_fil = 0;
        B(gr_sub_prev) = 0;
        B(gr_mt_last) = 5;
        return;
    }
    if (FLAG(lv_at)) {                      /* automatic: the TCU's gear */
        gr_mt = 0;
        B(gr_mt_last) = 5;
        n_vs_ratio_fil = 0;
        gr_at = B(can_gear_tcu);
        gear = B(can_gear_tcu);
        return;
    }
    if (FLAG(lv_vs_err) || vs_word == 0) {
        if (vs_word == 0)
            B(gr_mt_last) = 0;
        n_vs_ratio = 0xFFFF;
        n_vs_ratio_fil = 0xFFFF;
        gr_mt = 0;
        B(gr_sub_prev) = 0;
        gr_sub = 0;
    } else if ((n_vs_ratio = Div_Frac_U16_Q16(n_eng >> 1, vs_word)) == 0xFFFF) {
        n_vs_ratio_fil = 0xFFFF;
        gr_mt = 0;
        B(gr_sub_prev) = 0;
        gr_sub = 0;
    } else {
        if (lc_gr_mt_cs_use != 0) {             /* with the clutch switch: open, no gear */
            if (FLAG(lv_dt)) {
                gr_mt = 0;
            } else {
                gr_sub = Get_Byte_2D_Table_DWord_YWord(IP2D(ip2d_gr_mt__near), n_vs_ratio);
                accept(c_gear_dly_1, c_gear_dly_2, 0);
            }
        } else {
            n_vs_ratio_fil = Interp_U16(n_vs_ratio_fil, n_vs_ratio,
                                        Get_Word_3D_Table_DWord_XByte_YByte(IP3D(ip3d_crlc_n_vs_ratio_fil__near), n_32, gr_mt));
            if (gr_mt == 0) {
                t_gr_chg_lim = 0;
                PUTFLAG(1, lv_wide_rng_act_gr);
            } else if (FLAG(lv_pl)) {
                PUTFLAG(1, lv_wide_rng_act_gr);
                t_gr_chg_lim = 0;
            } else {
                /* a steady speed gradient for c_gear_dly_5 calls allows a
                   change; its direction reversing restarts it */
                a = Abs_S16_Simple(n_grd);
                if ((int)a > (int)c_n_grd_gear_max) {
                    t_gr_chg_lim = 0;
                } else {
                    if (t_gr_chg_lim < c_gear_dly_5)
                        t_gr_chg_lim++;
                    if ((int)Abs_S16_Simple(n_grd) > (int)c_n_grd_gear_min && FLAG(lv_wide_rng_act_gr)) {
                        PUTFLAG(n_grd >= 0, lv_n_grd_pos);
                        if (FLAG(lv_n_grd_pos) != FLAG(lv_n_grd_pos_prev)) {
                            t_gr_chg_lim = 0;
                            PUTFLAG(TST(lv_ch, 13), lv_n_grd_pos_prev);
                        }
                    }
                }
                PUTFLAG(t_gr_chg_lim < c_gear_dly_5, lv_wide_rng_act_gr);
            }
            if (!FLAG(lv_dt) && lc_dt_cs_use == 0 && pv_av <= c_pv_av_gear_min) {
                gr_mt = 0;
                gr_sub = Get_Byte_2D_Table_DWord_YWord(IP2D(ip2d_gr_mt_rng_1__near), n_vs_ratio_fil);
            } else {
                if (FLAG(lv_wide_rng_act_gr)) {
                    gr_sub = Get_Byte_2D_Table_DWord_YWord(IP2D(ip2d_gr_mt_rng_1__near), n_vs_ratio_fil);
                    if (gr_sub == B(gr_mt_last) && gr_mt == 0)
                        gr_sub = Get_Byte_2D_Table_DWord_YWord(IP2D(ip2d_gr_mt_rng_2__near), n_vs_ratio_fil);
                } else {
                    gr_sub = Get_Byte_2D_Table_DWord_YWord(IP2D(ip2d_gr_mt_rng_2__near), n_vs_ratio_fil);
                }
                accept(c_gear_dly_3, c_gear_dly_4, 1);
            }
        }
        B(gr_sub_prev) = gr_sub;
    }
    gr_at = 0;
    gear = gr_mt;
}
