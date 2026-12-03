/*
 * The idle speed controller: its activation request (state_req_isc,
 * lv_dc_rbm bit 10), the P-D term (state_p_d_isc: off, active, ramping
 * out) and the I term (state_i_isc: off, integrating, ramping to the
 * passive value, ramping to a limit), the slow and fast parts of the P-D
 * term, and the torque reserve predicted from the speed gradient
 * (tq_add_is_bol). lv_dc_rbm bits 7-14 are the controller's flags here.
 * Replaces tq_isc.a66. Callers read no registers afterwards beyond R6-R9
 * (tools/callers.py; Calc_TQ_Add_CP's "reads RH4" after
 * Calc_TQ_Add_IS_Pred is a MOVB RL4 shifted left by 8).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Init_ISC_State(void) __asm__("INIT_ISC_STATE");
void Calc_TQ_DIF_P_D_IS(void) __asm__("CALC_TQ_DIF_P_D_IS");
void Calc_TQ_DIF_I_IS(void) __asm__("CALC_TQ_DIF_I_IS");
void Calc_ISC_StateReq(void) __asm__("CALC_ISC_STATEREQ");
void ClrBits_lv_dc_rbm_5d0(void) __asm__("CLRBITS_LV_DC_RBM_5D0");
void Calc_TQ_Add_IS_Pred(void) __asm__("CALC_TQ_ADD_IS_PRED");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define cdn lv_cdn_diag_maf_dif_ch_int
#define ACTIVE TST(lv_dc_rbm, 10)               /* the controller requested */
#define STAND TST(cdn, 11)
#define IDLE TST(cdn, 14)
#define DT TST(lv_ch, 6)                        /* a gear engaged (drive) */
#define N_GRD_FIL ZS_S16(lv_tq_c71a)            /* n_grd filtered, 8.8 */
#define N_GRD_F8 ZS_S8(lv_tq_c231)
#define P_D_NEW ZS_S16(lv_tq_c720)
#define RAMP_T ZS_U16(lv_tq_c722)
#define I_PAS ZS_S16(tqi_dif_i_is)              /* the passive value */
#define I_ACC ZS_S32(lv_tq_c72e)                /* 32-bit; high word st_tqi_dif_i_is */
#define I_ACC_LO ZS_U16(lv_tq_c72e)
#define I_ST ZS_S16(st_tqi_dif_i_is)
#define I_LIM ZS_S16(lv_tq_c72c)                /* the limit ramped to */
#define I_TGT ZS_S16(lv_tq_c726)                /* the passive value ramped to */
#define REQ_ACC ZS_S16(st_isc_req)
#define PU_DLY ZS_U16(lv_isc_c734)
#define N_DIF_OFS ZS_S16(lv_tq_c73c)
#define HI8(x) ((unsigned char)((unsigned)(x) >> 8))
#define SHL8(b) ((unsigned)(int)(b) << 8)
#define OFS(x) ((unsigned)(x) + 0x8000U)

static int pas_i(void)
{
    return TST(state_out_fault, 14) ? c_tq_pas_i_acc_is : c_tq_pas_i_is;
}

void Init_ISC_State(void)
{
    int p;

    state_p_d_isc = 0;
    tq_dif_p_d_is = 0;
    state_i_isc = 0;
    p = pas_i();
    tq_dif_i_is = p;
    I_ST = p;
    I_ACC_LO = 0;
}

/* the step towards to from v over the ramp time t, at least 1 (-1 down) */
static int ramp(int v, int to, unsigned t)
{
    int r = Div_S16_Round_Sat(Sat_Sub_S16(to, v), t);

    if (v > to)
        return r >= -1 ? -1 : r;
    return r <= 1 ? 1 : r;
}

static unsigned uabs(int x)
{
    return x < 0 ? -(unsigned)x : (unsigned)x;
}

void Calc_TQ_DIF_P_D_IS(void)
{
    Calc_ISC_StateReq();
    N_GRD_FIL = Interp_S16(N_GRD_FIL, SHL8(n_grd), c_crlc_n_grd);
    N_GRD_F8 = HI8(N_GRD_FIL);
    if (lc_tq_dif_p_d_inh_as || lc_isc_inh) {
        tq_dif_p_d_is = 0;
        tq_dif_p_d_slow_is = 0;
        tq_dif_p_d_fast_is = 0;
        return;
    }
    switch (state_p_d_isc) {
    case 0:
        if (ACTIVE) {
            state_p_d_isc = 1;
            _putbit(0, lv_dc_rbm, 9);
        }
        tq_dif_p_d_is = 0;
        break;
    case 1:
        if (STAND) {
            state_p_d_isc = 0;
        } else if (!ACTIVE) {                   /* ramp out */
            state_p_d_isc = 2;
            tq_add_p_d_ramp = ramp(tq_dif_p_d_is, 0, DT ? c_t_ramp_lim_p_d_dt_is : c_t_ramp_lim_p_d_is);
            _putbit(1, lv_dc_rbm, 8);
        }
        if (state_p_d_isc != 1)
            break;
        n_grd_p_d_is = lc_n_grd_fil_p_d_inh_as ? n_grd : N_GRD_F8;
        if (DT) {
            unsigned p = Get_IP_Word_3D_Table_DWord_XByte_YWord(IP3D(0x4740), OFS(n_dif_cor),
                                                                (unsigned char)(n_grd_p_d_is + 0x80));
            unsigned f;

            Get_Byte_Y_Axis(CAL_AT(ldp_gr_mt_2), gr_mt);
            f = Read_Word_Far(CAL_AT(id_fac_p_d_dt_is));
            P_D_NEW = Mul_Q15_Sat_Signed((int)OFS(p), f);
            if (P_D_NEW > tq_dif_p_d_is || P_D_NEW > c_tq_min_p_d_act)
                _putbit(1, lv_dc_rbm, 9);
            if (TST(lv_dc_rbm, 9))
                tq_dif_p_d_is = P_D_NEW;
        } else {
            unsigned char g;

            fac_n_grd_is = Get_IP_Byte_3D_Table_DWord_XWord_YByte(IP3D(0x4758), tco, t_ast);
            g = Mul_S8_Q7_Sat((unsigned)(int)n_grd_p_d_is, fac_n_grd_is);
            tq_dif_p_d_is = (int)OFS(Get_IP_Word_3D_Table_DWord_XByte_YWord(IP3D(0x474C), OFS(n_dif_cor),
                                                                            (unsigned char)(0x80 + g)));
        }
        break;
    case 2:
        if (STAND || tq_dif_p_d_is == 0) {
            state_p_d_isc = 0;
            _putbit(0, lv_dc_rbm, 8);
        } else if (ACTIVE) {
            state_p_d_isc = 1;
            _putbit(0, lv_dc_rbm, 8);
            _putbit(0, lv_dc_rbm, 9);
        }
        if (uabs(tq_add_p_d_ramp) > uabs(tq_dif_p_d_is))
            tq_dif_p_d_is = 0;
        else
            tq_dif_p_d_is = Sat_Add_S16(tq_dif_p_d_is, tq_add_p_d_ramp);
        break;
    default:
        break;
    }
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tco_is_1), tco);
    Get_IP_Word_X_Axis(CAL_AT(ldp_tq_dif_p_d_is), OFS(tq_dif_p_d_is));
    if (lc_tq_p_d_slow_inh_as) {
        tq_dif_p_d_slow_is = 0;
    } else {
        unsigned f = Get_IP_Word_3D_Table(CAL_AT(ip_fac_p_d_slow_tco_is));

        tq_dif_p_d_slow_is = Mul_Q15_Sat_Signed(tq_dif_p_d_is, f);
    }
    Get_IP_Word_X_Axis(CAL_AT(ldp_tq_add_ch), OFS(tq_add_ch));
    {
        unsigned f = Get_IP_Word_3D_Table(CAL_AT(ip_fac_p_d_fast_tco_is));

        tq_dif_p_d_fast_is = Mul_Q15_Sat_Signed(tq_dif_p_d_is, f);
    }
}

/* towards the limit the I term is outside of (state 3) */
static void ramp_to_limit(int tol, int bol)
{
    state_i_isc = 3;
    if (tol < tq_dif_i_is) {
        tq_add_i_ramp = Div_S16_Round_Sat(Sat_Sub_S16(tol, tq_dif_i_is), RAMP_T);
        if (tq_add_i_ramp >= -1)
            tq_add_i_ramp = -1;
        I_LIM = tol;
    } else {
        tq_add_i_ramp = Div_S16_Round_Sat(Sat_Sub_S16(bol, tq_dif_i_is), RAMP_T);
        if (tq_add_i_ramp <= 1)
            tq_add_i_ramp = 1;
        I_LIM = bol;
    }
}

/* towards the passive value (state 2) */
static void ramp_to_passive(void)
{
    state_i_isc = 2;
    tq_add_i_ramp = ramp(tq_dif_i_is, I_PAS, RAMP_T);
    I_TGT = I_PAS;
    _putbit(1, lv_dc_rbm, 7);
}

/* one ramp step towards to, or onto it */
static void ramp_step(int to)
{
    unsigned d = Abs_Diff_S16(to, tq_dif_i_is);

    if (uabs(tq_add_i_ramp) < d)
        tq_dif_i_is = Sat_Add_S16(tq_dif_i_is, tq_add_i_ramp);
    else
        tq_dif_i_is = to;
    I_ST = tq_dif_i_is;
    I_ACC_LO = 0;
}

#define OUTSIDE(tol, bol) ((tol) < tq_dif_i_is || (bol) > tq_dif_i_is)

void Calc_TQ_DIF_I_IS(void)
{
    int tol, bol;

    if (DT) {
        tol = c_tq_tol_i_dt_is;
        bol = c_tq_bol_i_dt_is;
        RAMP_T = c_t_ramp_lim_i_dt_is;
    } else {
        tol = c_tq_tol_i_is;
        bol = c_tq_bol_i_is;
        RAMP_T = c_t_ramp_lim_i_is;
    }
    I_PAS = pas_i();
    if (lc_tq_dif_i_inh_as || lc_isc_inh) {
        tq_dif_i_is = 0;
        I_ST = 0;
        I_ACC_LO = 0;
        return;
    }
    if (lc_tq_add_i_inh_as) {
        tq_add_i_is = 0;
        return;
    }
    switch (state_i_isc) {
    case 0:
        if (ACTIVE)
            state_i_isc = 1;
        tq_dif_i_is = I_PAS;
        I_ST = I_PAS;
        I_ACC_LO = 0;
        return;
    case 1:
        if (STAND)
            state_i_isc = 0;
        else if (!ACTIVE)
            ramp_to_passive();
        else if (OUTSIDE(tol, bol))
            ramp_to_limit(tol, bol);
        if (state_i_isc != 1)
            return;
        n_grd_i_is = lc_n_grd_fil_i_inh_as ? n_grd : N_GRD_F8;
        if (DT) {
            Get_IP_Word_Y_Axis(CAL_AT(ldp_n_dif_cor__tq_i_dt_is), OFS(n_dif_cor));
            tq_add_i_is = (int)OFS(Get_IP_Word_2D_Table(CAL_AT(ip_tq_i_dt_is)));
        } else {
            tq_add_i_is = (int)OFS(Get_IP_Word_3D_Table_DWord_XByte_YWord(IP3D(0x4764), OFS(n_dif_cor),
                                                                          (unsigned char)(n_grd_i_is + 0x80)));
        }
        I_ACC = Sat_Add_S32(I_ACC, (long)((unsigned long)(long)tq_add_i_is << 8));
        if (tol < I_ST) {
            tq_dif_i_is = tol;
            I_ST = tol;
            I_ACC_LO = 0;
        } else if (bol > I_ST) {
            tq_dif_i_is = bol;
            I_ST = bol;
            I_ACC_LO = 0;
        } else {
            tq_dif_i_is = I_ST;
        }
        return;
    case 2:
        if (STAND || tq_dif_i_is == I_PAS) {
            state_i_isc = 0;
            _putbit(0, lv_dc_rbm, 7);
        } else if (ACTIVE) {
            if (OUTSIDE(tol, bol))
                ramp_to_limit(tol, bol);
            else
                state_i_isc = 1;
            _putbit(0, lv_dc_rbm, 7);
        }
        ramp_step(I_TGT);
        return;
    case 3:
        if (STAND)
            state_i_isc = 0;
        else if (!ACTIVE)
            ramp_to_passive();
        else if (!OUTSIDE(tol, bol))
            state_i_isc = 1;
        ramp_step(I_LIM);
        return;
    default:
        return;
    }
}

void Calc_ISC_StateReq(void)
{
    if (!lc_isc_act_cdn_swi) {
        _putbit(IDLE, lv_dc_rbm, 10);
        return;
    }
    switch (state_req_isc) {
    case 0:
        if (TST(lv_dc_rbm, 11) && !TST(lv_pl, 4) && IDLE) {
            state_req_isc = 1;
            _putbit(0, lv_dc_rbm, 13);
            n_grd_fil_isc_act_ast = 0;
            REQ_ACC = 0;
        } else if (IDLE) {
            state_req_isc = 2;
        } else if (TST(lv_pl, 1)) {
            state_req_isc = 3;
        }
        _putbit(0, lv_dc_rbm, 10);
        _putbit(0, lv_dc_rbm, 12);
        _putbit(TST(lv_pl, 4), lv_dc_rbm, 11);
        return;
    case 1:                                     /* after start */
        if (TST(lv_pl, 1))
            state_req_isc = 3;
        else if (!IDLE)
            state_req_isc = 0;
        if (lc_isc_act_ast_cdn_swi) {
            _putbit(1, lv_dc_rbm, 10);
            return;
        }
        REQ_ACC = Interp_S16(REQ_ACC, SHL8(n_grd), c_crlc_n_grd_fil_isc_act_ast);
        n_grd_fil_isc_act_ast = HI8(REQ_ACC);
        if (n_grd_fil_isc_act_ast < 0) {
            _putbit(1, lv_dc_rbm, 13);
            if (Sat_Add_S16_v2(n_sp_is, c_n_dif_isc_act_ast) > n_C93C)
                _putbit(1, lv_dc_rbm, 10);
        } else if (TST(lv_dc_rbm, 13)) {
            _putbit(1, lv_dc_rbm, 10);
        }
        return;
    case 2:                                     /* idle */
        if (TST(lv_pl, 1))
            state_req_isc = 3;
        else if (!IDLE)
            state_req_isc = 0;
        _putbit(1, lv_dc_rbm, 10);
        return;
    case 3:                                     /* part load: after a delay */
        if (IDLE)
            state_req_isc = 2;
        else if (!TST(lv_pl, 1))
            state_req_isc = 0;
        if (!TST(lv_dc_rbm, 12) && TST(lv_pl, 1))
            PU_DLY = c_t_dly_isc_act_pu;
        else if (PU_DLY != 0)
            PU_DLY--;
        _putbit((vs == 0 || !DT) && PU_DLY == 0, lv_dc_rbm, 10);
        _putbit(TST(lv_pl, 1), lv_dc_rbm, 12);
        return;
    default:
        state_req_isc = 0;
        _putbit(0, lv_dc_rbm, 10);
        return;
    }
}

void ClrBits_lv_dc_rbm_5d0(void)
{
    _putbit(0, lv_dc_rbm, 14);
}

void Calc_TQ_Add_IS_Pred(void)
{
    int bol;

    if (IDLE) {
        Get_IP_Word_Y_Axis(CAL_AT(ldp_n_t_n_dif_ofs_pred), n_C93C);
        t_n_dif_ofs_pred = Get_IP_Byte_2D_Table(CAL_AT(ip_t_n_dif_ofs_pred__n));
        n_dif_ofs_pred = Mul_S16_Sat16(n_grd, t_n_dif_ofs_pred);
        N_DIF_OFS = Sat_Sub_S16(n_dif, n_dif_ofs_pred);
        if (n_grd_fil_isc_act_ast <= 0 && N_DIF_OFS >= 0)
            _putbit(1, lv_dc_rbm, 14);
        n_dif_pred = TST(lv_dc_rbm, 14) ? N_DIF_OFS : 0;
        Get_IP_Word_Y_Axis(CAL_AT(ldp_n_dif_pred_tq_add_is_bol), OFS(n_dif_pred));
        bol = Get_IP_Word_2D_Table(CAL_AT(ip_tq_add_is_bol__n_dif_pred));
    } else {
        t_n_dif_ofs_pred = 0;
        n_dif_ofs_pred = 0;
        N_DIF_OFS = n_dif;
        n_dif_pred = n_dif;
        bol = 0;
    }
    if (bol >= tq_add_is_bol)
        tq_add_is_bol = bol;
    else
        tq_add_is_bol = Interp_S16(tq_add_is_bol, bol, SHL8(c_tq_add_is_bol_crlc));
    if (IDLE) {
        int d = (int)((unsigned)tqi_add_max_tol - (unsigned)Sat_Add_S16(tqi_req_tra, tq_add_is_bol));

        if (d <= 0)
            tq_dif_add_is_tol = 0;
        else
            tq_dif_add_is_tol = d < c_tq_dif_add_is_tol ? d : c_tq_dif_add_is_tol;
    } else {
        tq_dif_add_is_tol = 0;
    }
}
