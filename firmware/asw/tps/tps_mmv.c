/*
 * Throttle idle position adaptation tps_ad_mmv_is (a word; lv_tps_f78f is
 * its high byte, kept with the low byte in the NVM block at 1B0H, the
 * xor_routine sum at 1B2H). Replaces tps_mmv.a66. Both are accessed
 * through volatile pointers here, so the overlap is read as the assembly
 * reads it. NVM_Save_s1b0 writes the sum from a word on the user stack,
 * which the elevated write only records (bl_exec_src_ptr); where the C
 * keeps it may differ (compiler issue 36). Callers read no registers
 * afterwards (RH4 only by the AND/MOVBZ false find, tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"

void Learn_TPS_AdMmv_IS(void) __asm__("LEARN_TPS_ADMMV_IS");
void Restore_TPS_AdMmv_IS(void) __asm__("RESTORE_TPS_ADMMV_IS");
void Calc_TPS_AD_MMV_IS(void) __asm__("CALC_TPS_AD_MMV_IS");
void NVM_Save_s1b0(void) __asm__("NVM_SAVE_S1B0");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define ad    (*(volatile unsigned *)tps_ad_mmv_is__addr)
#define ad_lo (*(volatile unsigned char *)tps_ad_mmv_is__addr)
#define ad_hi (*(volatile unsigned char *)lv_tps_f78f__addr)
#define ad_old ZS_U16(lv_tps_f798)
#define MAX_IS ((unsigned)c_tps_max_is << 8)

void Learn_TPS_AdMmv_IS(void)
{
    unsigned lim;

    if (TST(lv_cam_err, 0)) {
        ad = MAX_IS;
        ad_old = ad;
        return;
    }
    if (tps >= c_tps_is || TST(lv_cam_err, 1))
        return;
    lim = ad_old;
    ad = Interp_U16(ad, (unsigned)ZS_U8(tps_mes_diag) << 8, (unsigned)c_tps_ad_crlc << 8);
    if (vs == 0 || TST(lv_cam_err, 7) || TST(lv_cam_err, 8))
        lim = Add_r12_r13_Return_r4(lim, (unsigned)c_tps_add << 8);
    if (lim < ad)
        ad = lim;
    if (ad_hi >= c_tps_max_is)
        ad = MAX_IS;
}

void Restore_TPS_AdMmv_IS(void)
{
    ZS_U8(tps_mes) = (unsigned char)((ZS_U16(lv_tps_fa7e) & 0x03FF) >> 2);
    if ((TST(lv_pl, 12) && conf_ad_rst != 0) || TST(can_fd58, 2) ||
        NVM_U16(0x1B2) != nvm_sum(0x1B0, 2)) {
        Calc_TPS_AD_MMV_IS();
        return;
    }
    ad_lo = NVM_U8(0x1B0);
    ad_hi = NVM_U8(0x1B1);
    if (ZS_U8(tps_mes) > ad_hi)
        ad_hi = (unsigned char)Sat_Add_U8(ad_hi, c_tps_add);
    if (ad_hi >= c_tps_max_is)
        ad = MAX_IS;
    ad_old = ad;
}

void Calc_TPS_AD_MMV_IS(void)
{
    if (ZS_U8(lv_sched_diag_inh) & 1) {
        ad = 0x8000;
    } else if (ZS_U8(tps_mes) < c_tps_mes_min_diag) {
        ad = MAX_IS;
    } else {
        ad = (unsigned)(unsigned char)Sat_Add_U8(ZS_U8(tps_mes), c_tps_add) << 8;
        if (ad_hi >= c_tps_max_is)
            ad = MAX_IS;
    }
    ad_old = ad;
}

void NVM_Save_s1b0(void)
{
    volatile unsigned sum;

    nvm_write(0x1B0, 0xF78E, 2);
    sum = nvm_sum(0x1B0, 2);
    nvm_write(0x1B2, (unsigned)&sum, 2);
}
