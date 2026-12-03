/*
 * Ignition coil diagnosis per cylinder (ctr_cyl_knk 0-3): the coil current
 * duration (0FA42H + 2c, x 2/3 into 0F700H + 2c; bit 15 says it never
 * reached the current), its byte copy (0C2E6H + c), the DTCs (records
 * 0D3A8H + 0EH c) against the minimum for speed and load, the misfire
 * coils (igc_diag_mis) or, without misfire detection, the cylinders taken
 * out of injection (lv_iga_c2ea, all back if three or more fail) and the
 * injection mask. Replaces igc.a66. A variable shift keeps the count's low
 * 4 bits (SHL Rw, Rw). Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Diag_IGC_Duration(void) __asm__("DIAG_IGC_DURATION");
void Diag_IGC_Misfire(void) __asm__("DIAG_IGC_MISFIRE");
void DTC_Update_Debounced(unsigned rec, unsigned dtc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define U8(n) ZS_U8(n)
#define RAW(c) (*(unsigned *)(0xFA42U + 2U * (c)))
#define DUR(c) (*(unsigned *)(0xF700U + 2U * (c)))
#define DUR8(c) (*(unsigned char *)(0xC2E6U + (c)))
#define BIT(c) (1U << ((c) & 15U))
#define hold U8(lv_iga_c2e5)
#define off U8(lv_iga_c2ea)

/* the DTC of cylinder k (0-3): its status into lv_dur_igc_0_err bit 4+k */
static void dtc(unsigned k)
{
    unsigned rec = 0xD3A8U + 0x0EU * k;

    DTC_Update_Debounced(rec, 0x56A6U + 0x16U * k, c_abc_inc_igc, c_abc_max_igc);
    /* one bit (BMOV) as the assembly, not a read-modify-write of the word */
    switch (k) {
    case 0: _putbit(TST(dtc_status_work, 6), lv_dur_igc_0_err, 4); break;
    case 1: _putbit(TST(dtc_status_work, 6), lv_dur_igc_0_err, 5); break;
    case 2: _putbit(TST(dtc_status_work, 6), lv_dur_igc_0_err, 6); break;
    default: _putbit(TST(dtc_status_work, 6), lv_dur_igc_0_err, 7); break;
    }
    if (*(unsigned char *)(rec + 0x0A) & 0x20)
        ZS_U16(dtc_st_grp_igc) &= ~(0x10U << k);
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
        Get_Byte_X_Axis(CAL_AT(ldpm_maf_hb__fac_er), U8(lv_iga_cc2b));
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

    if (TST(lv_cdn_diag_maf_dif_ch_int, 11))
        return;
    c = U8(ctr_cyl_knk);
    DUR(c) = RAW(c) > 0xBFFF ? 0xFFFF : (unsigned)(((unsigned long)RAW(c) * 0xAAAAU) >> 15);
    if (TST(lv_conf_mis, 2))
        igc_diag_mis &= ~BIT(c);

    if ((ZS_U16(lv_inj_pattern) & 0xFF) || (U8(msk_inj_cyl_ok) & 0x0F) || TST(lv_cdn_diag_maf_dif_ch_int, 11) ||
        TST(lv_pl, 4) || !TST(can_fd58, 11) || TST(lv_cam_err, 2) || TST(lv_cam_err, 3) || TST(lv_cam_err, 6) ||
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

    if (TST(lv_conf_mis, 2)) {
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
    if (TST(lv_dur_igc_0_err, 4) + TST(lv_dur_igc_0_err, 5) + TST(lv_dur_igc_0_err, 6) +
        TST(lv_dur_igc_0_err, 7) >= 3)
        off = 0;
    U8(msk_inj_cyl_ok) = inh_iv_as | (TST(lv_conf_mis, 2) ? inh_iv_mis : off) | U8(imob_c286);
}

void Diag_IGC_Misfire(void)
{
    if (TST(lv_conf_mis, 2))
        igc_diag_mis = 0;
    else
        off = 0;
}
