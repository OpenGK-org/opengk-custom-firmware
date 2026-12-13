/*
 * Ignition coil diagnosis per cylinder (cyl_knk 0-3): the coil current
 * duration (0FA42H + 2c, x 2/3 into 0F700H + 2c; bit 15 says it never
 * reached the current), its byte copy (0C2E6H + c), the DTCs (records
 * 0D3A8H + 0EH c) against the minimum for speed and load, the misfire
 * coils (igc_diag_mis) or, without misfire detection, the cylinders taken
 * out of injection (msk_cyl_igc_off, all back if three or more fail) and the
 * injection mask. Replaces igc.a66. A variable shift keeps the count's low
 * 4 bits (SHL Rw, Rw). Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/dtc/dtc.h"

void Diag_IGC_Duration(void) __asm__("DIAG_IGC_DURATION");
void Diag_IGC_Misfire(void) __asm__("DIAG_IGC_MISFIRE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
/* a flag by its name (as bits.h, whose BIT this module defines its own way) */
#define FLAG(m)        TST(m##__word, m##__bit)
#define PUTFLAG(v, m)  _putbit((v), m##__word, m##__bit)
#define U8(n) ZS_U8(n)
#define RAW(c) (*(unsigned *)(dur_igc_raw_0___addr + 2U * (c)))
#define DUR(c) (*(unsigned *)(v_dur_igc_0___addr + 2U * (c)))
#define DUR8(c) (*(unsigned char *)(v_dur_igc_envd_0___addr + (c)))
#define BIT(c) (1U << ((c) & 15U))
#define hold U8(dly_igc_diag)
#define off U8(msk_cyl_igc_off)

/* the DTC of cylinder k (0-3): its status into lv_dur_igc_0_err bit 4+k */
static void dtc(unsigned k)
{
    unsigned rec = dtc_rec_p0351__addr + 0x0EU * k;

    DTC_Update_Debounced(rec, DTC_DESC(DTC_ID_0x34_P0351_COIL_A) + 0x16U * k, c_abc_inc_igc, c_abc_max_igc);
    /* one bit (BMOV) as the assembly, not a read-modify-write of the word */
    switch (k) {
    case 0: PUTFLAG(TST(dtc_status_work, 6), lv_dur_igc_0_err); break;
    case 1: PUTFLAG(TST(dtc_status_work, 6), lv_dur_igc_1_err); break;
    case 2: PUTFLAG(TST(dtc_status_work, 6), lv_dur_igc_2_err); break;
    default: PUTFLAG(TST(dtc_status_work, 6), lv_dur_igc_3_err); break;
    }
    if (*(unsigned char *)(rec + 0x0A) & 0x20)
        ZS_U16(dtc_ncpl_3_) &= ~(0x10U << k);
}

/* the DTC result for cylinder c: 1 never reached the current (below the
   speed limit, else no cylinder: 4), 4 no duration, 2 too short */
static unsigned judge(unsigned c, int mis)
{
    unsigned d = DUR(c);

    if (d & 0x8000) {
        if (n_32 < c_igc_dur_n_max_diag)
            U8(dtc_test_result) = 1;
        else
            return 4;
    } else if ((d & 0x7FFF) == 0) {
        U8(dtc_test_result) = 4;
        if (mis)
            igc_diag_mis |= BIT(c);
    } else {
        Get_Byte_Y_Axis(CAL_AT(ldpm_n_32__fac_er), n_32);
        Get_Byte_X_Axis(CAL_AT(ldpm_maf_hb__fac_er), U8(maf_word_byte_1_));
        if ((DUR(c) & 0x7FFF) < Read_Table_Indexed(CAL_AT(id_t_igc_dur_min__n__maf))) {
            U8(dtc_test_result) = 2;
            if (mis)
                igc_diag_mis |= BIT(c);
        }
    }
    return c;
}

void Diag_IGC_Duration(void)
{
    unsigned c, k;

    if (FLAG(lv_es))
        return;
    c = U8(cyl_knk);
    DUR(c) = RAW(c) > 0xBFFF ? 0xFFFF : (unsigned)(((unsigned long)RAW(c) * 0xAAAAU) >> 15);
    if (FLAG(lv_conf_mis))
        igc_diag_mis &= ~BIT(c);

    if ((ZS_U16(lv_inj_pattern) & 0xFF) || (U8(msk_inj_cyl_ok) & 0x0F) || FLAG(lv_es) ||
        FLAG(lv_st) || !FLAG(lv_cdn_vb_obd1) || FLAG(lv_maf_err) || FLAG(lv_maf_plaus_err) || FLAG(lv_cam_err) ||
        mpl_iga_act != 0) {
        hold = 0x14;
        return;
    }
    if (hold != 0) {
        hold--;
        return;
    }
    if (tco < c_tco_igc_dur_min)
        return;
    DUR8(c) = (DUR(c) & 0x7FFF) >= 0x7FF ? 0xFF : DUR(c) >> 3;

    if (FLAG(lv_conf_mis)) {
        k = judge(c, 1);
        if (k <= 3)
            dtc(k);
        return;
    }
    k = judge(c, 0);
    if (k <= 3) {
        dtc(k);
        if (TST(lv_dur_igc_0_err, 4 + k))
            off |= 1U << k;
        else
            off &= ~(1U << k);
    }
    if (FLAG(lv_dur_igc_0_err) + FLAG(lv_dur_igc_1_err) + FLAG(lv_dur_igc_2_err) +
        FLAG(lv_dur_igc_3_err) >= 3)
        off = 0;
    U8(msk_inj_cyl_ok) = inh_iv_as | (FLAG(lv_conf_mis) ? inh_iv_mis : off) | U8(imob_inj_cut);
}

void Diag_IGC_Misfire(void)
{
    if (FLAG(lv_conf_mis))
        igc_diag_mis = 0;
    else
        off = 0;
}
