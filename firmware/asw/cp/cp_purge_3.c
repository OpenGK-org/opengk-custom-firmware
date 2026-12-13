/*
 * Canister purge: the release conditions, the purge duration state
 * machine (cp_t_state) and the purge limits with the reasons it stops.
 * Replaces cp_purge_3.a66.
 *
 * CanPurge_State_Ctl, EvapEmission_Duration_TCP and CanPurge_Calc_Limits
 * are near (CanPurge_SetAct_3 calls them with CALLA). flags_fd3a bits: 5
 * purge released, 14 a new purge starts, 6 purge active; 7-13 the reason
 * it is held (the lowest set one; the higher ones cleared with it). The
 * flag bits are written with _putbit (BSET/BCLR), in the assembly's order.
 * Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/cp/cp.h"
#include "bits.h"

void _near CanPurge_State_Ctl(void) __asm__("CANPURGE_STATE_CTL");
void _near EvapEmission_Duration_TCP(void) __asm__("EVAPEMISSION_DURATION_TCP");
void _near CanPurge_Calc_Limits(void) __asm__("CANPURGE_CALC_LIMITS");

#define carrier lam_bank_1_lam_up_lam_up_carrier
#define t_ast_min ZS_U16(t_ast_min_cp)
#define fuel_lim  ZS_U16(cp_fuel_lim)
#define flow_lim  ZS_U16(cp_flow_lim)
#define flow      ZS_S16(cp_flow)

/* held for the reason of bit b: b set, the higher reasons and bit 6 cleared */
#define HOLD_7()  do { PUTFLAG(1, cp_hold_lam); PUTFLAG(0, cp_hold_stop); HOLD_9_CLR(); } while (0)
#define HOLD_8()  do { PUTFLAG(1, cp_hold_stop); HOLD_9_CLR(); } while (0)
#define HOLD_9_CLR() do { PUTFLAG(0, cp_hold_phase); PUTFLAG(0, cp_hold_lam_state); PUTFLAG(0, cp_flow_test); \
                          PUTFLAG(0, cp_intr); PUTFLAG(0, cp_intr_max); PUTFLAG(0, lv_cp_act); } while (0)
#define HOLD_9()  do { PUTFLAG(1, cp_hold_phase); PUTFLAG(0, cp_hold_lam_state); PUTFLAG(0, cp_flow_test); \
                       PUTFLAG(0, cp_intr); PUTFLAG(0, cp_intr_max); PUTFLAG(0, lv_cp_act); } while (0)
#define HOLD_10() do { PUTFLAG(1, cp_hold_lam_state); PUTFLAG(0, cp_flow_test); PUTFLAG(0, cp_intr); \
                       PUTFLAG(0, cp_intr_max); } while (0)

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
        PUTFLAG(1, cp_new);
        PUTFLAG(0, lv_cp_act);
    }
}

void CanPurge_SetAct_3(void)
{
    CanPurge_State_Ctl();
    EvapEmission_Duration_TCP();
    if (FLAG(lv_cp_ena) && !FLAG(lv_wait_ramp_open_cp))
        CanPurge_Calc_Limits();
    else
        PUTFLAG(0, cp_flow_test);
}

/* released after the start time, with the coolant warm, outside the
   start and the cut-off conditions; otherwise everything is reset */
void _near CanPurge_State_Ctl(void)
{
    if (FLAG(lv_ast) || FLAG(lv_es) || FLAG(lv_st) ||
        t_ast <= t_ast_min || tco < c_tco_min_cp) {
        PUTFLAG(0, lv_cp_ena);
        PUTFLAG(0, lv_cp_act);
        cp_t_state = 0;
        cp_state = 0;
        PUTFLAG(1, cp_new);
        PUTFLAG(0, cp_intr);
        PUTFLAG(0, cp_intr_max);
        return;
    }
    PUTFLAG(1, lv_cp_ena);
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
    if (FLAG(cp_new)) {
        if (FLAG(lv_cp_ena)) {
            cp_t_state = 1;
            cp_state = 1;
            t_cp = 0;
            t_cp_ad_1 = 0;
            PUTFLAG(0, cp_new);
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
            PUTFLAG(0, lv_ramp_open_end);
            PUTFLAG(0, lv_max_purge_end);
            PUTFLAG(0, lv_ramp_close_end);
            PUTFLAG(0, cp_intr_max);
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

    if (TST(state_out_act, 13) && !FLAG(cp_out_prev))
        PUTFLAG(0, lv_norm_purge_end_1);
    PUTFLAG(TST(state_out_act, 13), cp_out_prev);
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32_ip_rel_flow_min_cps), n_32);
    Get_IP_Byte_X_Axis(CAL_AT(ldpm_maf_ip_rel_flow_min_cps), ZS_U8(maf_word_byte_1_));
    fuel_lim = (unsigned)ofs(Get_IP_Word_3D_Table(CAL_AT(ip_fuel_flow_max_cp__n_32__maf)));
    flow_lim = Get_IP_Word_3D_Table(CAL_AT(ip_rel_flow_max_cps__n_32__maf));
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tia_ip_ti_lam_max_cp), tia);
    m = ofs(Get_IP_Word_2D_Table(CAL_AT(ip_ti_lam_max_cp__tia)));
    if ((m < lam_bank_1_lam_up_ti_lam || lam_bank_1_lam_up_ti_lam < c_ti_lam_min_cp) &&
        !FLAG(lv_act_diagcps)) {
        HOLD_7();
        return;
    }
    PUTFLAG(0, cp_hold_lam);
    inh = pat_inh_iv != 0 || FLAG(lv_puc);
    if (inh || FLAG(lam_lim_vls_diag) || FLAG(lv_act_diagcps) || FLAG(lv_ramp_close_end) ||
        prs_cps < c_prs_max_1_cps || (cp_state == 1 && prs_cps < c_prs_max_2_cps) ||
        fuel_lim == 0 || flow_lim == 0) {
        if (inh && cp_norm_deac_state == 2 && cp_t_state == 3) {
            PUTFLAG(1, lv_norm_purge_end_1);
            cl_mmv_norm_purge_end = cl_mmv;
        }
        HOLD_8();
        return;
    }
    PUTFLAG(0, cp_hold_stop);
    if ((cp_t_state == 3 && (cp_state == 1 || cp_state == 2)) || FLAG(lv_obd_auth_cp_close_1) ||
        (carrier & 0x10) || (FLAG(lv_is) && tia < c_tia_min_cp)) {
        HOLD_9();
        return;
    }
    PUTFLAG(0, cp_hold_phase);
    PUTFLAG(1, lv_cp_act);
    if (FLAG(lv_obd_auth_cp_min_1) || !(carrier & 1) || (carrier & 8) || (carrier & 4) ||
        conf_cp == 1) {
        HOLD_10();
        return;
    }
    PUTFLAG(0, cp_hold_lam_state);
    if (FLAG(lv_ramp_open_end)) {
        PUTFLAG(0, cp_flow_test);
        if (FLAG(lv_max_purge_end)) {
            PUTFLAG(0, cp_intr);
            PUTFLAG(1, cp_intr_max);
        } else {
            PUTFLAG(1, cp_intr);
        }
        return;
    }
    if (!FLAG(lv_lam_mv_ok)) {
        HOLD_8();
        return;
    }
    if (!FLAG(cp_flow_test) && cp_norm_deac_state != 1) {
        flow = lam_bank_1_lam_up_lam_mv;
        Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tia_ip_ti_lam_max_cp), tia);
        m = ofs(Get_IP_Word_2D_Table(CAL_AT(ip_lam_0_cp_max__tia)));
        if (m <= flow || flow <= c_lam_0_cp_min) {
            PUTFLAG(1, cp_hold_stop);
            to_ad(c_ti_t_ad_1);
        } else {
            PUTFLAG(1, cp_flow_test);
        }
        return;
    }
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_n_32_ip_maf_cp_bol), n_32);
    if (FLAG(lv_n_maf_dyw) && n_32 < c_n_cp_tol && n_32 > c_n_cp_bol &&
        prs_cps > c_prs_max_3_cps &&
        Get_IP_Byte_2D_Table(CAL_AT(ip_maf_cp_tol__n_32)) > ZS_U8(maf_word_byte_1_) &&
        Get_IP_Byte_2D_Table(CAL_AT(ip_maf_cp_bol__n_32)) < ZS_U8(maf_word_byte_1_)) {
        PUTFLAG(1, cp_flow_test);
        return;
    }
    PUTFLAG(0, cp_flow_test);
    PUTFLAG(1, cp_hold_lam_state);
}
