/*
 * Distance with the MIL on (ctr_km_mil_on: the high word of a 32-bit
 * count of speed pulses over vs_fac), kept in the NVM block at 5C6H with
 * its state byte g_c223 (1: counting) at 5CAH and the xor_routine sum at
 * 5CCH; also the purge adaptation save of 1FAH. Replaces diag_s5c6.a66.
 * The saves write the sum from a word on the user stack, which the
 * elevated write only records (bl_exec_src_ptr); where the C keeps it may
 * differ (compiler issue 36). Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"
#include "nvm.h"

void NVM_Save_s1fa(void) __asm__("NVM_SAVE_S1FA");
void Calc_Fcut_State(void) __asm__("CALC_FCUT_STATE");
void NVM_Restore_s5c6(void) __asm__("NVM_RESTORE_S5C6");
void NVM_Save_s5c6(void) __asm__("NVM_SAVE_S5C6");
void Reset__ctr_km_mil_on_166(void) __asm__("RESET__CTR_KM_MIL_ON_166");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define state ZS_U8(g_c223)
#define dist ZS_U32(g_c6fa)
#define last ZS_U16(g_c700)
/* the speed pulse counter: p_vs_meas -> its record, +4 -> the counter */
#define PULSES (**(unsigned **)(ZS_U16(p_vs_meas) + 4))

static void save_sum(unsigned k, unsigned n)
{
    volatile unsigned sum;

    sum = nvm_sum(k, n);
    nvm_write(k + n, (unsigned)&sum, 2);
}

void NVM_Save_s1fa(void)
{
    if (conf_cp != 0) {
        nvm_write(0x1FA, 0xF6AA, 2);
        nvm_write(0x1FC, 0xF6AC, 2);
    }
    save_sum(0x1FA, 4);
}

void Calc_Fcut_State(void)
{
    if (!TST(can_fd58, 9) || conf_vs == 3 || !TST(obd_sf, 10)) {
        _putbit(0, lv_fcut_fast, 15);
    } else if ((obd_sf & 0xC000) && !TST(obd_sf, 12)) {
        if (state != 1) {
            Reset__ctr_km_mil_on_166();
        } else if (TST(lv_fcut_fast, 15)) {
            unsigned now = PULSES, d = now - last;

            vs_pulse_nr = d;
            last = now;
            dist = Sat_Add_U32(dist, Div_U32_U16_Round32((unsigned long)d << 16, ZS_U16(vs_fac)));
        } else {
            last = PULSES;
            _putbit(1, lv_fcut_fast, 15);
        }
    } else if (TST(obd_sf, 11)) {
        Reset__ctr_km_mil_on_166();
    } else if (!TST(obd_sf, 12)) {
        state = 0;
    } else {
        _putbit(0, lv_fcut_fast, 15);
    }
    ctr_km_mil_on = ZS_U16(g_c6fc);
}

void NVM_Restore_s5c6(void)
{
    if (TST(can_fd58, 2) || NVM_U16(0x5CC) != nvm_sum(0x5C6, 6)) {
        Reset__ctr_km_mil_on_166();
        return;
    }
    ZS_U16(g_c6fa) = NVM_U16(0x5C6);
    ZS_U16(g_c6fc) = NVM_U16(0x5C8);
    ctr_km_mil_on = ZS_U16(g_c6fc);
    state = NVM_U8(0x5CA);
    _putbit(0, lv_fcut_fast, 15);
}

void NVM_Save_s5c6(void)
{
    nvm_write(0x5C6, 0xC6FA, 4);
    nvm_write(0x5CA, 0xC223, 1);
    save_sum(0x5C6, 6);
}

void Reset__ctr_km_mil_on_166(void)
{
    ctr_km_mil_on = 0;
    ZS_U16(g_c6fa) = 0;
    ZS_U16(g_c6fc) = 0;
    state = 1;
    _putbit(0, lv_fcut_fast, 15);
}
