/*
 * Idle speed actuator opening ramp (piecewise linear): opg_sp_pwl_isa
 * steps by c_lgrd_isa_pwl down, then up, st_isa_pwl times.
 * lv_iga_tra_knk bit 6: ramp started, 7: pwl_dly_ctr counted, 8: going up.
 * Replaces pwl.a66. Set_PWL_State_3 is a pointer-table target; callers read
 * no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/sys/sys.h"
#include "bits.h"

void Set_PWL_State_3(void) __asm__("SET_PWL_STATE_3");
void Calc_ISA_PWL(void) __asm__("CALC_ISA_PWL");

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
    if (!TST(lv_ecu_stat, 9) && TST(lv_cdn_diag_maf_dif_ch_int, 11) && c_lgrd_isa_pwl != 0) {
        Calc_ISA_PWL();
    } else if (TST(knk, 6)) {
        _putbit(0, knk, 6);
        uncount();
        st = 0;
        _putbit(0, knk, 8);
        ZS_U16(tmr_isa_open_dly) = 0;
    }
    Calc_ISA_Opening_Sp();
}

void Set_PWL_State_3(void)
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
            ZS_U16(tmr_isa_open_dly) = d;
        else
            st = 3;
        pwl_dly_ctr++;
        _putbit(1, knk, 7);
    }
    if (st == 0)
        return;
    if (!TST(knk, 8)) {
        v = Sat_Sub_U16(opg_sp_pwl_isa, c_lgrd_isa_pwl);
        opg_sp_pwl_isa = v;
        if (v != 0)
            return;
        if (--st != 0) {
            _putbit(1, knk, 8);
            return;
        }
        uncount();
    } else {
        v = Sat_Add_U16_FFFF(opg_sp_pwl_isa, c_lgrd_isa_pwl);
        opg_sp_pwl_isa = v;
        if (v != 0xFFFF)
            return;
        st--;
        _putbit(0, knk, 8);
    }
}
