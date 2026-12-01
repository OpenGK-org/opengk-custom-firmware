/*
 * Idle speed actuator opening ramp (piecewise linear): opg_sp_pwl_isa
 * steps by c_lgrd_isa_pwl down, then up, st_isa_pwl times.
 * lv_iga_tra_knk bit 6: ramp started, 7: pwl_dly_ctr counted, 8: going up.
 * Replaces pwl.a66. Set_Df38d_c0e is a pointer-table target; callers read
 * no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_ISA_PWL_State(void) __asm__("CALC_ISA_PWL_STATE");
void Set_Df38d_c0e(void) __asm__("SET_DF38D_C0E");
void Calc_ISA_PWL(void) __asm__("CALC_ISA_PWL");
void Calc_ISA_Opening_Sp(void) __asm__("CALC_ISA_OPENING_SP");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define st ZS_U8(st_isa_pwl)
#define knk lv_iga_tra_knk

static void uncount(void)
{
    if (TST(knk, 7)) {
        if (pwl_dly_ctr != 0)
            pwl_dly_ctr--;
        _putbit(0, knk, 7);
    }
}

void Calc_ISA_PWL_State(void)
{
    if (!TST(can_fd58, 9) && TST(lv_cdn_diag_maf_dif_ch_int, 11) && c_lgrd_isa_pwl != 0) {
        Calc_ISA_PWL();
    } else if (TST(knk, 6)) {
        _putbit(0, knk, 6);
        uncount();
        st = 0;
        _putbit(0, knk, 8);
        ZS_U16(lv_isc_f98e) = 0;
    }
    Calc_ISA_Opening_Sp();
}

void Set_Df38d_c0e(void)
{
    st = 3;
}

void Calc_ISA_PWL(void)
{
    unsigned v;

    if (!TST(knk, 6)) {
        unsigned char d;

        _putbit(1, knk, 6);
        opg_sp_pwl_isa = opg_sp_isa;
        d = c_t_isa_open_dly;
        if (d != 0)
            ZS_U16(lv_isc_f98e) = d;
        else
            st = 3;
        pwl_dly_ctr++;
        _putbit(1, knk, 7);
    }
    if (st == 0)
        return;
    if (!TST(knk, 8)) {
        v = sub_r12_r13_rets_r4(opg_sp_pwl_isa, c_lgrd_isa_pwl);
        opg_sp_pwl_isa = v;
        if (v != 0)
            return;
        if (--st != 0) {
            _putbit(1, knk, 8);
            return;
        }
        uncount();
    } else {
        v = Add_r12_r13_Return_r4(opg_sp_pwl_isa, c_lgrd_isa_pwl);
        opg_sp_pwl_isa = v;
        if (v != 0xFFFF)
            return;
        st--;
        _putbit(0, knk, 8);
    }
}
