/*
 * The OBD readiness monitors' ratios (in-use performance): 19 monitors,
 * each a structure {numerator, denominator, flags} at the address in the
 * table at 46C0H (page 28H, 4 bytes apart; 0CF1AH.. in RAM), its
 * conditions at 0C370H + i (bit 0 the numerator may count, bit 1 not now,
 * bit 2 the denominator may count); counted once per drive cycle each
 * (flags bits 0/1). The drive cycle's general denominator (lv_dc_rbm bit 0:
 * ambient, pressure, after-start time, vehicle speed time and idle time,
 * state_dc_rbm bits 0-4) and the ignition-cycle count (bit 1), every 10th
 * call while OBD is on, the soft reset halving the ratios that reach FFFFh.
 * The assembly's loops write each monitor's fields back through the same
 * pointer (no effect). Replaces rbm_soft.a66. Callers read no registers
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Reset_RBM_Full(void) __asm__("RESET_RBM_FULL");
void Reset_RBM_Soft(void) __asm__("RESET_RBM_SOFT");
void RBM_Inc_IgnCyc_Ctr(void) __asm__("RBM_INC_IGNCYC_CTR");
void Calc_RBM_State(void) __asm__("CALC_RBM_STATE");
void RBM_Inc_CDN_Ctr(void) __asm__("RBM_INC_CDN_CTR");
void Calc_RBM_DriveCond(void) __asm__("CALC_RBM_DRIVECOND");

void NVM_Restore_s5dc(void) __asm__("NVM_RESTORE_S5DC");
void Set_Cat_Diag_Inh(void) __asm__("SET_CAT_DIAG_INH");
void Set_Cat_Diag_Inh_2(void) __asm__("SET_CAT_DIAG_INH_2");
void Snapshot_RBM_States(void) __asm__("SNAPSHOT_RBM_STATES");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define NMON 0x13
#define MON(i) ((unsigned *)((const unsigned *)0x46C0)[2 * (i)])    /* num, den, flags */
#define FLAGS(i) (*(unsigned char *)(MON(i) + 2))
#define COND(i) (((unsigned char *)0xC370)[i])
#define ST state_dc_rbm

static void clear_dc(void)
{
    _putbit(0, lv_dc_rbm, 1);
    _putbit(0, lv_dc_rbm, 0);
    ST = 0;
    t_ast_rbm = 0;
    t_vs_rbm = 0;
    t_is_rbm = 0;
}

void Reset_RBM_Full(void)
{
    unsigned i;

    NVM_Restore_s5dc();
    clear_dc();
    for (i = 0; i < NMON; i++)
        FLAGS(i) = 0;
}

void Reset_RBM_Soft(void)
{
    unsigned i;

    clear_dc();
    for (i = 0; i < NMON; i++) {
        unsigned *m = MON(i);

        FLAGS(i) = 0;
        if (m[1] >= 0xFFFF || m[0] >= 0xFFFF) {
            m[1] >>= 1;
            m[0] >>= 1;
        }
    }
    Set_Cat_Diag_Inh();
}

/* monitor i's numerator and denominator, once per drive cycle */
static void count(unsigned i)
{
    unsigned *m = MON(i);

    if (TST(lv_cat_diag_inh_1, 14))
        return;
    if (!(FLAGS(i) & 1) && (COND(i) & 1) && !(COND(i) & 2)) {
        m[0]++;
        FLAGS(i) |= 1;
    }
    if (TST(lv_dc_rbm, 0) && !(FLAGS(i) & 2) && !(COND(i) & 2) && (COND(i) & 4)) {
        m[1]++;
        FLAGS(i) |= 2;
    }
}

void RBM_Inc_IgnCyc_Ctr(void)
{
    unsigned i;

    Set_Cat_Diag_Inh_2();
    if (TST(obd_sf, 13)) {
        if (!TST(lv_dc_rbm, 1) && t_ast >= c_dly_ast_rbm) {
            if (ctr_igk_cyc_rbm >= 0xFFFF)
                ctr_igk_cyc_rbm = 0;
            else
                ctr_igk_cyc_rbm++;
            _putbit(1, lv_dc_rbm, 1);
        }
    } else if (TST(lv_dc_rbm, 2)) {             /* OBD just off */
        Calc_RBM_DriveCond();
    }
    if (ZS_U8(cnt_prescale_rbm) < 9) {
        ZS_U8(cnt_prescale_rbm)++;
    } else {
        ZS_U8(cnt_prescale_rbm) = 0;
        if (TST(obd_sf, 13))
            for (i = 0; i < NMON; i++)
                count(i);
    }
    _putbit(TST(obd_sf, 13), lv_dc_rbm, 2);
}

void Calc_RBM_State(void)
{
    if (!TST(obd_sf, 13) || TST(lv_dc_rbm, 0) || TST(lv_cat_diag_inh_1, 14))
        return;
    if (tam >= c_tam_min_rbm)
        ST |= 0x08;
    else
        ST &= 0xF7;
    if (amp > c_amp_min_rbm)
        ST |= 0x10;
    else
        ST &= 0xEF;
    if (!(ST & 0x08) || !(ST & 0x10)) {
        t_is_rbm = 0;
        return;
    }
    if (!(ST & 0x01) && !TST(lv_cdn_diag_maf_dif_ch_int, 11)) {   /* after-start time */
        if (t_ast_rbm < c_t_ast_rbm)
            t_ast_rbm++;
        else
            ST |= 0x01;
    }
    if (!(ST & 0x02) && ZS_U16(vs_rbm) >= c_vs_thd_rbm) {          /* time above a speed */
        if (c_t_vs_rbm > t_vs_rbm)
            t_vs_rbm++;
        else
            ST |= 0x02;
    }
    if (!(ST & 0x04)) {                                            /* continuous idle */
        if (TST(lv_cdn_diag_maf_dif_ch_int, 14) && pv_av <= c_pv_av_is_rbm && ZS_U16(vs_rbm) <= c_vs_thd_is_cdn_rbm) {
            if (t_is < t_is_rbm)
                t_is_rbm = 0;
            else if (t_is_rbm < c_t_is_rbm)
                t_is_rbm++;
            else
                ST |= 0x04;
        } else {
            t_is_rbm = 0;
        }
    }
    if ((ST & 0x1F) == 0x1F) {
        _putbit(1, lv_dc_rbm, 0);
        RBM_Inc_CDN_Ctr();
    }
}

void RBM_Inc_CDN_Ctr(void)
{
    if (ctr_cdn_obd_rbm >= 0xFFFF)
        ctr_cdn_obd_rbm = 0;
    else
        ctr_cdn_obd_rbm++;
}

void Calc_RBM_DriveCond(void)
{
    unsigned i;

    Snapshot_RBM_States();
    for (i = 0; i < NMON; i++)
        count(i);
    _putbit(0, lv_dc_rbm, 0);
    ST = 0;
}
