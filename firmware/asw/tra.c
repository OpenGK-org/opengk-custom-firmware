/*
 * The torque request's transient (tq_req_tra_clu following tq_req_clu):
 * state 1 rising, 2 falling, in three ranges split by c_tq_tra_thd_up_1/2
 * (rising) and c_tq_tra_thd_down_1/2 (falling); per range and direction a
 * time table by speed and gear (idle, manual/automatic; mostly scaled by
 * the factor by pv_av), and the step the remaining difference over that
 * time, at least 1 up or -1 down. lv_carb_err bit 0 a transient running,
 * 1 the speed gradient past its threshold in range 2, 2 the last idle flag
 * in range 1. And the oil temperature model (toil_mdl, 32 bits with
 * g_c980). Replaces tra.a66. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_TOil_Model(void) __asm__("CALC_TOIL_MODEL");
void Init_TOil_Model(void) __asm__("INIT_TOIL_MODEL");
void Calc_TQ_Req_Tra(void) __asm__("CALC_TQ_REQ_TRA");
void Calc_TQ_Tra_Ramp(void) __asm__("CALC_TQ_TRA_RAMP");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define cdn lv_cdn_diag_maf_dif_ch_int
#define STATE ZS_U16(tq_req_tra_state)
#define RANGE ZS_U16(tq_range)
#define TOIL ZS_U32(g_c980)                             /* high word toil_mdl */
#define CLU tq_req_tra_clu
#define OLD tq_req_tra_old_clu
#define STEP ZS_S16(st_tq_tra_ramp)

void Calc_TOil_Model(void)
{
    unsigned char t;

    if (TST(cdn, 11) || TST(lv_pl, 4))
        return;
    Get_IP_Byte_Y_Axis(CAL_AT(ldp_n_32__toil_mdl), n_32);
    Get_IP_Byte_X_Axis(CAL_AT(ldp_maf__toil_mdl), ZS_U8(lv_iga_cc2b));
    t = Get_IP_Byte_3D_Table(CAL_AT(ip_toil_mdl__n_32__maf));
    TOIL = Interp_Lin_U32(TOIL, (unsigned)t << 8, c_toil_mdl_crlc);
}

void Init_TOil_Model(void)
{
    unsigned char t;

    TOIL = 0;
    t = sub_r12_13_ret_r4((unsigned char)Ret_Const_fe0f(tco_st, 0xC0), 8);
    toil_mdl_byte_3_ = t < c_toil_mdl_ini ? t : c_toil_mdl_ini;
}

/* a time table by speed and gear, manual or automatic */
static unsigned char tbl(unsigned at_off, unsigned at_pag, unsigned mt_off, unsigned mt_pag)
{
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_110), n_32);
    if (TST(abs_def, 4)) {
        Get_IP_Byte_X_Axis(CAL_AT(ldpm_gr_at_2), gr_at);
        return Get_IP_Byte_3D_Table(at_off, at_pag);
    }
    Get_IP_Byte_X_Axis(CAL_AT(ldpm_gr_mt_2), gr_mt);
    return Get_IP_Byte_3D_Table(mt_off, mt_pag);
}

/* one step up (at least 1) or down (at most -1) of the difference d over
   t_tra; without a time the target at once (0 then) */
static int step(int d, int up)
{
    if (t_tra == 0) {
        CLU = tq_req_clu;
        return 0;
    }
    STEP = Div_S16_Round_Sat(d, t_tra);
    if (up)
        CLU = Sat_Add_S16(CLU, STEP > 1 ? STEP : 1);
    else
        CLU = Sat_Add_S16(CLU, STEP < -1 ? STEP : -1);
    return 1;
}

void Calc_TQ_Tra_Ramp(void)
{
    unsigned char k = Get_IP_Byte_2D_Table_DWord_YByte(IP2D(0x486C), pv_av);
    int d = 0;

    switch (RANGE) {
    case 1:
        if (TST(cdn, 14) != TST(lv_carb_err, 2)) {
            _putbit(TST(cdn, 14), lv_carb_err, 2);
            OLD = CLU;
        }
        if (STATE == 1) {
            if (TST(cdn, 14))
                t_tra = tbl(CAL_AT(ip_t_inc_tra_is_at), CAL_AT(ip_t_inc_tra_is_mt));
            else
                t_tra = tbl(CAL_AT(ip_t_inc_tra_1_at), CAL_AT(ip_t_inc_tra_1_mt));
            t_tra = Read_MulDiv_MD(t_tra, k);
            if (step(Sat_Sub_S16(tq_req_clu, OLD), 1) && CLU >= c_tq_tra_thd_up_1) {
                CLU = c_tq_tra_thd_up_1;
                _putbit(0, lv_carb_err, 2);
                RANGE = 2;
            }
        } else {
            if (TST(cdn, 14))
                t_tra = tbl(CAL_AT(ip_t_dec_tra_is_at), CAL_AT(ip_t_dec_tra_is_mt));
            else
                t_tra = tbl(CAL_AT(ip_t_dec_tra_1_at), CAL_AT(ip_t_dec_tra_1_mt));
            step(Sat_Sub_S16(tq_req_clu, OLD), 0);
        }
        break;
    case 2:
        if (STATE == 1) {
            if (n_grd < c_n_grd_thd_neg && !TST(lv_carb_err, 1)) {
                _putbit(1, lv_carb_err, 1);
                OLD = CLU;
            }
            if (TST(lv_carb_err, 1)) {
                t_tra = Read_MulDiv_MD(tbl(CAL_AT(ip_t_inc_tra_3_at), CAL_AT(ip_t_inc_tra_3_mt)), k);
                if (t_tra != 0)
                    d = tq_req_clu > c_tq_tra_thd_up_2 ? Sat_Sub_S16(tq_req_clu, OLD)
                                                       : Sat_Sub_S16(c_tq_tra_thd_up_2, c_tq_tra_thd_up_1);
                if (step(d, 1) && CLU >= c_tq_tra_thd_up_2)
                    RANGE = 3;
            } else {
                t_tra = Read_MulDiv_MD(tbl(CAL_AT(ip_t_inc_tra_2_at), CAL_AT(ip_t_inc_tra_2_mt)), k);
                if (step(Sat_Sub_S16(c_tq_tra_thd_up_2, c_tq_tra_thd_up_1), 1) && CLU >= c_tq_tra_thd_up_2) {
                    CLU = c_tq_tra_thd_up_2;
                    RANGE = 3;
                }
            }
        } else {
            if (n_grd > c_n_grd_thd_pos && !TST(lv_carb_err, 1)) {
                _putbit(1, lv_carb_err, 1);
                OLD = CLU;
            }
            if (TST(lv_carb_err, 1)) {
                t_tra = tbl(CAL_AT(ip_t_dec_tra_1_at), CAL_AT(ip_t_dec_tra_1_mt));
                if (t_tra != 0)
                    d = tq_req_clu < c_tq_tra_thd_down_1 ? Sat_Sub_S16(tq_req_clu, OLD)
                                                         : Sat_Sub_S16(c_tq_tra_thd_down_1, c_tq_tra_thd_down_2);
                if (step(d, 0) && CLU < c_tq_tra_thd_down_1)
                    RANGE = 1;
            } else {
                t_tra = tbl(CAL_AT(ip_t_dec_tra_2_at), CAL_AT(ip_t_dec_tra_2_mt));
                if (step(Sat_Sub_S16(c_tq_tra_thd_down_1, c_tq_tra_thd_down_2), 0) && CLU < c_tq_tra_thd_down_1) {
                    CLU = c_tq_tra_thd_down_1;
                    RANGE = 1;
                }
            }
        }
        break;
    case 3:
        if (STATE == 1) {
            if (TST(abs_def, 4) && vs < c_vs_max_t_tra && gr_at == 1 && n_grd > c_n_grd_min_t_tra &&
                tia < c_tia_max_t_tra && tco > c_tco_min_t_tra && amp > c_amp_min_t_tra && tps > c_tps_min_t_tra) {
                /* first gear pulling away (automatic): the word table, unscaled */
                Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_110), n_32);
                Get_IP_Byte_X_Axis(CAL_AT(ldpm_gr_at_2), gr_at);
                t_tra = Get_IP_Word_3D_Table(CAL_AT(ip_t_inc_tra_4_at));
            } else {
                t_tra = Read_MulDiv_MD(tbl(CAL_AT(ip_t_inc_tra_3_at), CAL_AT(ip_t_inc_tra_3_mt)), k);
            }
            step(Sat_Sub_S16(tq_req_clu, OLD), 1);
        } else {
            t_tra = tbl(CAL_AT(ip_t_dec_tra_3_at), CAL_AT(ip_t_dec_tra_3_mt));
            if (step(Sat_Sub_S16(tq_req_clu, OLD), 0) && CLU < c_tq_tra_thd_down_2) {
                CLU = c_tq_tra_thd_down_2;
                RANGE = 2;
            }
        }
        break;
    default:
        RANGE = 1;
        break;
    }
}

static void range_up(void)
{
    RANGE = CLU < c_tq_tra_thd_up_1 ? 1 : CLU < c_tq_tra_thd_up_2 ? 2 : 3;
}

static void range_down(void)
{
    RANGE = CLU < c_tq_tra_thd_down_1 ? 1 : CLU < c_tq_tra_thd_down_2 ? 2 : 3;
}

/* on the target: the transient ends */
static void done(void)
{
    CLU = tq_req_clu;
    OLD = tq_req_clu;
    _putbit(0, lv_carb_err, 1);
    _putbit(0, lv_carb_err, 0);
    STATE = 0;
}

/* a ramp step; past the target in direction up (or down), done */
static void ramp(int up)
{
    Calc_TQ_Tra_Ramp();
    if (up ? CLU < tq_req_clu : CLU > tq_req_clu)
        return;
    done();
}

void Calc_TQ_Req_Tra(void)
{
    unsigned a;
    int s;

    switch (STATE) {
    case 0:
        if (tq_req_clu == CLU)
            break;
        if (lc_tq_tra_inh != 0) {
            done();
            break;
        }
        _putbit(1, lv_carb_err, 0);
        if (tq_req_clu > CLU) {
            range_up();
            STATE = 1;
            ramp(1);
        } else {
            range_down();
            STATE = 2;
            ramp(0);
        }
        break;
    case 1:
        if (tq_req_clu < CLU) {                 /* turned down */
            OLD = CLU;
            STATE = 2;
            range_down();
            ramp(0);
        } else {
            ramp(1);
        }
        break;
    case 2:
        if (tq_req_clu > CLU) {                 /* turned up */
            OLD = CLU;
            STATE = 1;
            range_up();
            ramp(1);
        } else {
            ramp(0);
        }
        break;
    default:
        done();
        break;
    }
    a = tq_loss < 0 ? -(unsigned)tq_loss : (unsigned)tq_loss;
    s = Sat_Add_U16(a, CLU);
    tqi_req_tra = s > 0 ? s : 0;
    s = Sat_Sub_S16(tq_req_clu, CLU);
    tq_req_dif_tra = s > 0 ? s : 0;
    _putbit(TST(lv_asr_act, 3), lv_err_pres_mwss, 15);
}
