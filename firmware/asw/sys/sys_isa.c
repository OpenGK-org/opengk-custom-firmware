/*
 * The idle speed actuator: its opening set point (the start's, the
 * transition from the start's to the model's by the step from the map
 * at 49F2H (speed, coolant) with lv_iga_tra_knk bits 9-11 the
 * transition's state, the model's; then the external adjustment, the
 * manual value, the emergency or warm-up values, the TPS-fault map at
 * 49EAH, plus the manual offset), its PWM duty from the map at 49FEH
 * (opening, battery) or the limp-home one, written to PW1 (PWM channel 1,
 * of the period PP1 + 1) unless state_out_req bit 7, PW0 cleared, and the
 * filtered opening; the reset; the transition's start.
 *
 * All far. Callers read nothing afterwards (tools/callers.py). Replaces
 * sys_isa.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "tables.h"
#include "cal.h"
#include "rt.h"
#include "asw/sys/sys.h"
#include "bits.h"

#define U16(n) ZS_U16(n)
#define KNK lv_iga_tra_knk
#define TRA U16(opg_sp_tra_st_mdl_isa)
#define MDL U16(opg_sp_mdl_isa)
#define PP0 ZS_SFR16(PP0_F038)            /* PWM channel 0 period (ESFR) */
#define PP1 ZS_SFR16(PP1_F03A)            /* PWM channel 1 period (ESFR) */
#define PW0 ZS_SFR16(PW0_FE30)
#define PW1 ZS_SFR16(PW1_FE32)

/* the PWM outputs: channel 1 the duty's share of its period, unless
   held; channel 0 off */
static void outputs(unsigned duty)
{
    if (!TST(state_out_req, 7))
        PW1 = (unsigned)((unsigned long)(unsigned)(PP1 + 1) * duty >> 16);
    PW0 = (unsigned)((unsigned long)(unsigned)(PP0 + 1) * 0U >> 16);
}

void Reset_ISA(void)
{
    KNK &= ~((1U << 9) | (1U << 10) | (1U << 11));
    U16(opg_av_isa) = 0;
    U16(opg_sp_isa) = 0;
    U16(isapwm_isa) = 0;
    outputs(0);
}

void UpdBits_lv_iga_tra_knk(void)
{
    _putbit(1, KNK, 9);
    _putbit(0, KNK, 10);
    _putbit(0, KNK, 11);
}

void Calc_ISA_Opening_Sp(void)
{
    unsigned sp;

    if (FLAG(lv_st)) {
        TRA = U16(opg_sp_st_isa);
        sp = TRA;
    } else if (TST(KNK, 9)) {
        unsigned step = Get_IP_Word_3D_Table_DWord_XByte_YWord(IP3D(ip3d_opg_sp_lgrd_st_isa__near), U16(n_eng), tco);

        if (Abs_Diff_U16(TRA, MDL) < step || (TST(KNK, 11) && TRA < MDL) || (TST(KNK, 10) && TRA > MDL) ||
            FLAG(lv_pl)) {
            /* the transition's end */
            TRA = MDL;
            KNK &= ~((1U << 9) | (1U << 10) | (1U << 11));
        } else if (TRA > MDL) {
            TRA = Sat_Sub_U16(TRA, step);
            _putbit(1, KNK, 11);
        } else {
            TRA = Sat_Add_U16_FFFF(TRA, step);
            _putbit(1, KNK, 10);
        }
        sp = TRA;
    } else {
        sp = MDL;
    }

    if (FLAG(lv_opg_sp_isa_ext_adj)) {
        U16(opg_sp_isa) = U16(opg_sp_isa_ext_adj);
    } else if (lc_opg_isa_man != 0) {
        U16(opg_sp_isa) = c_opg_isa_man;
    } else {
        if (FLAG(lv_es))
            sp = FLAG(lv_igk) ? c_opg_sp_es_isa : U16(opg_sp_pwl_isa);
        else if (FLAG(lv_tps_lih_act) && !FLAG(lv_ct))
            sp = Get_IP_Word_2D_Table_DWord_YWord(IP2D(ip2d_opg_sp_lih_isa__near), U16(n_eng));
        else if (lc_opg_sp_st_isa == 0)
            sp = MDL;
        U16(opg_sp_isa) = Sat_Add_S16_v2(sp, c_opg_ofs_isa_man);
    }

    if (FLAG(lv_isapwm_lih_act)) {
        U16(isapwm_isa) = U16(isapwm_lih);
        sp = U16(opg_av_lih_isa);
    } else {
        U16(isapwm_isa) = Get_IP_Word_3D_Table_DWord_XByte_YWord(IP3D(ip3d_isapwm_isa__near), U16(opg_sp_isa), vb);
        sp = U16(opg_sp_isa);
    }
    outputs(U16(isapwm_isa));
    U16(opg_av_isa) = Interp_U16(U16(opg_av_isa), sp, (unsigned)c_crlc_opg_av_isa << 8);
}
