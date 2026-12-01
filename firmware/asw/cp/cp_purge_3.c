/*
 * Canister purge: the release conditions, the purge duration state
 * machine (cp_t_state) and the purge limits with the reasons it stops.
 * Replaces cp_purge_3.a66.
 *
 * CanPurge_State_Ctl, EvapEmission_Duration_TCP and CanPurge_Calc_Limits
 * are near (CanPurge_SetAct_3 calls them with CALLA). lv_cp_act bits:
 * 5 purge released, 14 a new purge starts, 6 purge active; 7-13 the
 * reason it is held (the lowest set one; the higher ones cleared with it).
 * The flag bits are written with _putbit (BSET/BCLR), in the assembly's
 * order: compiler issue 33. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void CanPurge_Set_TState(void) __asm__("CANPURGE_SET_TSTATE");
void Lookup_TI_AST_CP(void) __asm__("LOOKUP_TI_AST_CP");
void CanPurge_SetAct(void) __asm__("CANPURGE_SETACT");
void CanPurge_SetAct_3(void) __asm__("CANPURGE_SETACT_3");
void _near CanPurge_State_Ctl(void) __asm__("CANPURGE_STATE_CTL");
void _near EvapEmission_Duration_TCP(void) __asm__("EVAPEMISSION_DURATION_TCP");
void _near CanPurge_Calc_Limits(void) __asm__("CANPURGE_CALC_LIMITS");

#define BIT(n) (1U << (n))
#define TST(w, n) (((w) & BIT(n)) != 0)
#define act lv_cp_act
#define carrier lam_bank_1_lam_up_lam_up_carrier
#define t_ast_min ZS_U16(lv_ti_cf16)
#define fuel_lim  ZS_U16(lv_cp_cf10)
#define flow_lim  ZS_U16(cp_flow_lim)
#define flow      ZS_S16(cp_flow)

/* held for the reason of bit b: b set, the higher reasons and bit 6 cleared */
#define HOLD_7()  do { _putbit(1, act, 7); _putbit(0, act, 8); HOLD_9_CLR(); } while (0)
#define HOLD_8()  do { _putbit(1, act, 8); HOLD_9_CLR(); } while (0)
#define HOLD_9_CLR() do { _putbit(0, act, 9); _putbit(0, act, 10); _putbit(0, act, 11); \
                          _putbit(0, act, 12); _putbit(0, act, 13); _putbit(0, act, 6); } while (0)
#define HOLD_9()  do { _putbit(1, act, 9); _putbit(0, act, 10); _putbit(0, act, 11); \
                       _putbit(0, act, 12); _putbit(0, act, 13); _putbit(0, act, 6); } while (0)
#define HOLD_10() do { _putbit(1, act, 10); _putbit(0, act, 11); _putbit(0, act, 12); \
                       _putbit(0, act, 13); } while (0)


static inline __attribute__((always_inline)) int ofs(unsigned v)
{
    return (int)(v + 0x8000U);
}

void CanPurge_Set_TState(void)
{
    if (conf_cp != 0)
        cp_t_state = 0;
}

/* the start time the purge waits for, over tco_st */
void Lookup_TI_AST_CP(void)
{
    if (conf_cp == 0)
        return;
    Get_Byte_Y_Axis(CAL_AT(ldp_tco_st_id_t_ast_cp), tco_st);
    t_ast_min = Read_Word_Far(CAL_AT(id_t_ast_cp__tco_st));
}

void CanPurge_SetAct(void)
{
    if (conf_cp != 0) {
        _putbit(1, act, 14);
        _putbit(0, act, 6);
    }
}

void CanPurge_SetAct_3(void)
{
    CanPurge_State_Ctl();
    EvapEmission_Duration_TCP();
    if (TST(act, 5) && !TST(lv_fcut_fast, 11))
        CanPurge_Calc_Limits();
    else
        _putbit(0, act, 11);
}

/* released after the start time, with the coolant warm, outside the
   start and the cut-off conditions; otherwise everything is reset */
void _near CanPurge_State_Ctl(void)
{
    if (TST(lv_ast, 2) || TST(lv_cdn_diag_maf_dif_ch_int, 11) || TST(lv_pl, 4) ||
        t_ast <= t_ast_min || tco < c_tco_min_cp) {
        _putbit(0, act, 5);
        _putbit(0, act, 6);
        cp_t_state = 0;
        cp_state = 0;
        _putbit(1, act, 14);
        _putbit(0, act, 12);
        _putbit(0, act, 13);
        return;
    }
    _putbit(1, act, 5);
}

/* the end of a purge phase: to state 3 with the adaptation time */
static void to_ad(unsigned t_ad)
{
    cp_t_state = 3;
    t_cp = 0;
    t_cp_ad_1 = t_ad;
}

/* a purge phase of length t_max: it ends early (keeping the rest for the
   adaptation) at low load in purge state 4 after c_t_min_cp */
static void phase(unsigned t_max)
{
    if (cp_state == 4 && cl_mmv < c_cl_min_cp && t_cp > c_t_min_cp) {
        t_cp_ad_1 = t_max + c_ti_t_ad_1 - t_cp;
        cp_t_state = 3;
        t_cp = 0;
        return;
    }
    t_cp++;
    if (t_cp >= t_max)
        to_ad(c_ti_t_ad_1);
}

/* states: 1 the first purge phase, 2 the next ones, 3 the adaptation
   between them */
void _near EvapEmission_Duration_TCP(void)
{
    if (TST(act, 14)) {
        if (TST(act, 5)) {
            cp_t_state = 1;
            cp_state = 1;
            t_cp = 0;
            t_cp_ad_1 = 0;
            _putbit(0, act, 14);
        }
        return;
    }
    switch (cp_t_state) {
    case 0:
        t_cp = 0;
        break;
    case 1:
        phase(c_t_1_cp);
        break;
    case 2:
        phase(c_t_2_cp);
        break;
    case 3:
        t_cp++;
        if (t_cp >= t_cp_ad_1) {
            cp_t_state = 2;
            _putbit(0, lv_fcut_fast, 7);
            _putbit(0, lv_fcut_fast, 9);
            _putbit(0, lv_fcut_fast, 8);
            _putbit(0, act, 13);
            t_cp = 0;
            t_cp_ad_1 = 0;
        }
        break;
    default:
        to_ad(c_ti_t_ad_1);
        break;
    }
}

/* the fuel and flow limits over n_32 and the load, and why the purge is
   held: 7 the lambda controller near its limit, 8 the pressure, limits or
   state, 9 the adaptation phase or temperatures, 10 the lambda
   controller's state, 11-13 the flow test and the fuel-cut ramp */
void _near CanPurge_Calc_Limits(void)
{
    int m, inh;

    if (TST(state_out_act, 13) && !TST(act, 15))
        _putbit(0, lv_fcut_fast, 10);
    _putbit(TST(state_out_act, 13), act, 15);
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32_ip_rel_flow_min_cps), n_32);
    Get_IP_Byte_X_Axis(CAL_AT(ldpm_maf_ip_rel_flow_min_cps), ZS_U8(lv_iga_cc2b));
    fuel_lim = (unsigned)ofs(Get_IP_Word_3D_Table(CAL_AT(ip_fuel_flow_max_cp__n_32__maf)));
    flow_lim = Get_IP_Word_3D_Table(CAL_AT(ip_rel_flow_max_cps__n_32__maf));
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tia_ip_ti_lam_max_cp), tia);
    m = ofs(Get_IP_Word_2D_Table(CAL_AT(ip_ti_lam_max_cp__tia)));
    if ((m < lam_bank_1_lam_up_ti_lam || lam_bank_1_lam_up_ti_lam < c_ti_lam_min_cp) &&
        !TST(lv_act_diagcps, 3)) {
        HOLD_7();
        return;
    }
    _putbit(0, act, 7);
    inh = pat_inh_iv != 0 || TST(lv_pl, 2);
    if (inh || TST(lv_cp_set_close, 7) || TST(lv_act_diagcps, 3) || TST(lv_fcut_fast, 8) ||
        prs_cps < c_prs_max_1_cps || (cp_state == 1 && prs_cps < c_prs_max_2_cps) ||
        fuel_lim == 0 || flow_lim == 0) {
        if (inh && cp_norm_deac_state == 2 && cp_t_state == 3) {
            _putbit(1, lv_fcut_fast, 10);
            cl_mmv_norm_purge_end = cl_mmv;
        }
        HOLD_8();
        return;
    }
    _putbit(0, act, 8);
    if ((cp_t_state == 3 && (cp_state == 1 || cp_state == 2)) || TST(lv_inh_int_puc_1, 5) ||
        (carrier & 0x10) || (TST(lv_cdn_diag_maf_dif_ch_int, 14) && tia < c_tia_min_cp)) {
        HOLD_9();
        return;
    }
    _putbit(0, act, 9);
    _putbit(1, act, 6);
    if (TST(lv_inh_int_puc_1, 6) || !(carrier & 1) || (carrier & 8) || (carrier & 4) ||
        conf_cp == 1) {
        HOLD_10();
        return;
    }
    _putbit(0, act, 10);
    if (TST(lv_fcut_fast, 7)) {
        _putbit(0, act, 11);
        if (TST(lv_fcut_fast, 9)) {
            _putbit(0, act, 12);
            _putbit(1, act, 13);
        } else {
            _putbit(1, act, 12);
        }
        return;
    }
    if (!TST(lv_cp_set_close, 4)) {
        HOLD_8();
        return;
    }
    if (!TST(act, 11) && cp_norm_deac_state != 1) {
        flow = lam_bank_1_lam_up_lam_mv;
        Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tia_ip_ti_lam_max_cp), tia);
        m = ofs(Get_IP_Word_2D_Table(CAL_AT(ip_lam_0_cp_max__tia)));
        if (m <= flow || flow <= c_lam_0_cp_min) {
            _putbit(1, act, 8);
            to_ad(c_ti_t_ad_1);
        } else {
            _putbit(1, act, 11);
        }
        return;
    }
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32_ip_maf_cp_bol), n_32);
    if (TST(lv_cam_ad_di_ivvt, 8) && n_32 < c_n_cp_tol && n_32 > c_n_cp_bol &&
        prs_cps > c_prs_max_3_cps &&
        Get_IP_Byte_2D_Table(CAL_AT(ip_maf_cp_tol__n_32)) > ZS_U8(lv_iga_cc2b) &&
        Get_IP_Byte_2D_Table(CAL_AT(ip_maf_cp_bol__n_32)) < ZS_U8(lv_iga_cc2b)) {
        _putbit(1, act, 11);
        return;
    }
    _putbit(0, act, 11);
    _putbit(1, act, 10);
}
