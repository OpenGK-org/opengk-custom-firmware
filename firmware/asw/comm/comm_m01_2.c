/*
 * OBD-II mode 06, the on-board monitoring test results
 * (KWP_App_Read_DataBlock_By_RecordId): the request's test id (00H, 20H
 * ... A0H the supported ids; 01H/02H the O2 sensors and catalyst, 21H the
 * catalyst rate, 39H-3DH the EVAP system, 41H/42H the O2 heaters, 81H the
 * fuel system, A1H-A5H the misfire counts), the answer from the request's
 * next byte on, its length in RL4 counting the id byte; 0FEH an id not
 * supported, 0FFH the OBD services off (lv_conf_mis bit 4).
 *
 * Each test is 9 bytes: the id (but the first, whose id byte is the
 * request's), the test and unit and scaling ids, then the value, its
 * minimum and maximum (big-endian words), all 0 when the monitor is
 * available (obd_mode06_avail/_avail2, dtc_mil_grp) but hasn't completed
 * in this cycle (its done byte's bit 5). p_lam_bank1's record holds some
 * values.
 *
 * Far, called from comm_process.a66, which reads only RL4 afterwards
 * (tools/callers.py). Replaces comm_m01_2.a66 (its other services are C
 * since earlier today: comm_m01.c, comm_scale.c, comm_records.c).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"

unsigned char KWP_App_Read_DataBlock_By_RecordId(unsigned char *req) __asm__("KWP_APP_READ_DATABLOCK_BY_RECORDID");

/* misc_div.a66's 32-bit division: n in R4:R5, d in R10:R11, the quotient in R4 */
unsigned long Div_S32_Signed(long n __attribute__((c166_regparam("R4"))),
                             long d __attribute__((c166_regparam("R10"))))
    __asm__("DIV_S32_SIGNED");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define U8(n) ZS_U8(n)
#define U16(n) ZS_U16(n)
#define REC ((const unsigned char *)ZS_U16(p_lam_bank1))
#define RECW(k) (*(const unsigned *)(REC + (k)))
#define AVAIL(mask) ((U16(obd_mode06_avail) & (mask)) != 0)
#define AVAIL2(mask) ((U16(obd_mode06_avail2) & (mask)) != 0)
#define DONE(n) ((U8(n) & 0x20) != 0)
/* a test's results: none while its monitor is available and not done */
#define RESULTS(avail, done) (!(avail) || DONE(done))

static unsigned char *put(unsigned char *p, unsigned w)
{
    p[0] = (unsigned char)(w >> 8);
    p[1] = (unsigned char)w;
    return p + 2;
}

/* a test: [id,] test id, unit, then value, minimum, maximum or zeros */
static unsigned char *test(unsigned char *p, int id, unsigned char tid, unsigned char unit, _Bool ok,
                           unsigned v, unsigned min, unsigned max)
{
    if (id >= 0)
        *p++ = (unsigned char)id;
    *p++ = tid;
    *p++ = unit;
    if (!ok)
        v = min = max = 0;
    p = put(p, v);
    p = put(p, min);
    return put(p, max);
}

/* the supported ids: 4 bytes */
static unsigned char mask(unsigned char *p, unsigned char a, unsigned char d)
{
    p[0] = a;
    p[1] = 0;
    p[2] = 0;
    p[3] = d;
    return 5;
}

/* an O2 voltage threshold, x 40 */
static unsigned volts(unsigned x)
{
    return x * 40U;
}

/* a cycle difference, x 1000 / 64 (signed) */
static unsigned cyc(signed char x)
{
    return (unsigned)Div_S32_Signed((long)x * 1000, 0x40);
}

/* the purge valve's diagnosis, x 19E5H >> 12 */
static unsigned dia(unsigned char x)
{
    return (unsigned)((unsigned long)x * 0x19E5U >> 12);
}

/* misfire counts A2H-A5H: the cylinder's and its mean */
static unsigned char misfire(unsigned char *p, unsigned char id, unsigned grp, unsigned char st,
                             unsigned ctr, unsigned mmv)
{
    _Bool ok = !(U16(dtc_mil_grp) & grp) || (st & 0x20);

    p = test(p, -1, 0x0C, 0x24, ok, ctr, 0, 0xFFFF);
    test(p, id, 0x0B, 0x24, ok, mmv, 0, 0xFFFF);
    return 0x12;
}

unsigned char KWP_App_Read_DataBlock_By_RecordId(unsigned char *req)
{
    unsigned char id = req[0], *p = req + 1;
    _Bool ok;

    if (!TST(lv_conf_mis, 4))
        return 0xFF;
    switch (id) {
    case 0x00:
        return mask(p, U8(conf_lam) == 0 ? 0 : U8(conf_cat_eff) == 1 ? 0xC0 : 0x80, 1);
    case 0x20:
        return mask(p, 0x80, U8(conf_diagcp) != 0 ? 0xF9 : 0);
    case 0x40:
        return mask(p, 0xC0, 1);
    case 0x60:
        return mask(p, 0, 1);
    case 0x80:
        return mask(p, TST(lv_conf_mis, 1) ? 0x80 : 0, 1);
    case 0xA0:
        return mask(p, 0xF8, 0);

    case 0x01:                                      /* the upstream O2 sensor */
        if (U8(conf_lam) == 0)
            return 0xFE;
        ok = RESULTS(AVAIL(0x02), dtc_done_m06_o2up);
        p = test(p, -1, 0x01, 0x0A, ok, volts(c_vls_afl), 0, 0xFFFF);
        p = test(p, id, 0x02, 0x0A, ok, volts(c_vls_afr), 0, 0xFFFF);
        p = test(p, id, 0x82, 0x84, ok, ok ? cyc(ZS_S8(obd_c8c7)) : 0, ok ? cyc(c_vls_cyc_dif_min) : 0,
                 ok ? cyc(c_vls_cyc_dif_max) : 0);
        p = test(p, id, 0x87, 0x20, ok, REC[0x17A] * 4U, 0, c_vls_cyc_afr_ratio_mv_max * 4U);
        test(p, id, 0x88, 0x20, ok, REC[0x179] * 4U, 0, c_vls_cyc_afl_ratio_mv_max * 4U);
        return 0x2D;
    case 0x02:                                      /* the catalyst, the downstream sensor */
        if (U8(conf_cat_eff) != 1)
            return 0xFE;
        p = test(p, -1, 0x85, 0x20, RESULTS(AVAIL(0x04), dtc_done_m06_cat), REC[0x18F] * 2U, 0,
                 c_cycnr_vls_down_max * 2U);
        test(p, id, 0x86, 0x0A, RESULTS(AVAIL(0x08), dtc_done_m06_o2dn), volts(RECW(0x196)),
             volts(c_vls_down_pue_diag_min), 0xFFFF);
        return 0x12;
    case 0x21:                                      /* the catalyst's rate */
        if (!TST(lv_conf_mis, 1))
            return 0xFE;
        test(p, -1, 0xB4, 0x03, RESULTS(AVAIL2(0x8000), dtc_done_m06_misrate), (REC[0x126] * 25U) >> 4, 0,
             (c_cat_max_diag * 25U) >> 4);
        return 9;
    case 0x39:                                      /* the EVAP leak */
    case 0x3A:
        if (U8(conf_diagcp) == 0)
            return 0xFE;
        ok = RESULTS(AVAIL(0x1000), dtc_done_m06_cp_dtp) && ZS_S16(dtp_mv_mod_6_sword) < c_dtp_dif_min_diagcp;
        test(p, -1, 0xA2, 0xFE, ok, (unsigned)(ZS_S16(dtp_mv_mod_6_sword) / 2), 0xC000,
             (unsigned)(c_dtp_dif_diagcp / 2));
        return 9;
    case 0x3B:
        if (U8(conf_diagcp) == 0)
            return 0xFE;
        test(p, -1, 0xA2, 0x03, RESULTS(AVAIL(0x0800), dtc_done_m06_cp_dia), dia(U8(diagcp_dia_mod_6)), 0,
             dia(c_diagcp_dia_max));
        return 9;
    case 0x3C:
        if (U8(conf_diagcp) == 0)
            return 0xFE;
        ok = RESULTS(AVAIL(0x0400), dtc_done_m06_cp_dia2) && U8(diagcp_dia_mod_6) < c_diagcp_dia_max;
        test(p, -1, 0xA2, 0x03, ok, dia(U8(diagcp_dia_mod_6)), 0, dia(c_diagcp_dia_min));
        return 9;
    case 0x3D:
        if (U8(conf_diagcp) == 0)
            return 0xFE;
        test(p, -1, 0xA8, 0xFE, RESULTS(AVAIL(0x0040), dtc_done_m06_cp_cps),
             (unsigned)(ZS_S16(dtp_dif_cor_mod_6_sword) / 2), (unsigned)(c_dtp_dif_cps_diagcp / 2), 0x4000);
        return 9;
    case 0x41:                                      /* the O2 heaters */
        test(p, -1, 0xB0, 0x24, RESULTS(AVAIL2(0x2000), dtc_done_m06_lsh_up), RECW(0x1A6), 0,
             c_frc_stc_lsh_up_obd2);
        return 9;
    case 0x42:
        test(p, -1, 0xB0, 0x24, RESULTS(AVAIL2(0x4000), dtc_done_m06_lsh_down), RECW(0x1B4), 0,
             c_frc_stc_lsh_down_obd2);
        return 9;
    case 0x81:                                      /* the fuel system */
        ok = RESULTS(AVAIL(0x0010), dtc_done_m06_fsd);
        p = test(p, -1, 0xF0, 0x11, ok, RECW(0x1BE) / 5U, 0, c_t_sum_max_max_fsd / 5U);
        test(p, id, 0xF1, 0x11, ok, RECW(0x1C0) / 5U, 0, c_t_sum_min_max_fsd / 5U);
        return 0x12;
    case 0xA1:                                      /* the misfires */
        ok = !((U16(dtc_mil_grp) & 0x0080) && !DONE(dtc_st_mis_cyl0)) &&
             !((U16(dtc_mil_grp) & 0x0100) && !DONE(dtc_st_mis_cyl1)) &&
             !((U16(dtc_mil_grp) & 0x0200) && !DONE(dtc_st_mis_cyl2)) &&
             !((U16(dtc_mil_grp) & 0x0400) && !DONE(dtc_st_mis_cyl3));
        test(p, -1, 0x0C, 0x24, ok, U16(ctr_mis_tot_dc), 0, 0xFFFF);
        return 9;
    case 0xA2:
        return misfire(p, id, 0x0080, U8(dtc_st_mis_cyl0), U16(ctr_mis_dc_cyl_0_), U16(ctr_mis_dc_mmv_cyl_0_));
    case 0xA3:
        return misfire(p, id, 0x0400, U8(dtc_st_mis_cyl3), U16(ctr_mis_dc_cyl_3_), U16(ctr_mis_dc_mmv_cyl_3_));
    case 0xA4:
        return misfire(p, id, 0x0100, U8(dtc_st_mis_cyl1), U16(ctr_mis_dc_cyl_1_), U16(ctr_mis_dc_mmv_cyl_1_));
    case 0xA5:
        return misfire(p, id, 0x0200, U8(dtc_st_mis_cyl2), U16(ctr_mis_dc_cyl_2_), U16(ctr_mis_dc_mmv_cyl_2_));
    default:
        return 0xFE;
    }
}
