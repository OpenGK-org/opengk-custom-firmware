/*
 * The injection pattern (nr_pat: the largest of the cylinder selection,
 * engine revolution and speed control requests, or 8 off; lv_inj_pattern
 * from the calibration table at 91D8AH, bit 15 set when the pattern grew),
 * and the IVVT oil control valve diagnosis: the electrical fault code
 * from the output stages (DTC 0D62CH, with its short-to-ground limp-home
 * request, lv_diag_trip_avl_ivvt bit 2), the trip and the mechanical
 * evaluation. Diag_DTC_dd62c returns lv_acp_err bit 2 in USR0 (_Bool), as
 * the assembly's BMOV PSW.6 did. Replaces slv_mec.a66. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_Inj_Pattern(void) __asm__("CALC_INJ_PATTERN");
void Diag_IVVT_Elec_Slv(void) __asm__("DIAG_IVVT_ELEC_SLV");
void Diag_IVVT_Trip_d62c(void) __asm__("DIAG_IVVT_TRIP_D62C");
_Bool Diag_DTC_dd62c(unsigned char code) __asm__("DIAG_DTC_DD62C");
void Diag_IVVT_Mec_Eval(void) __asm__("DIAG_IVVT_MEC_EVAL");
void DTC_Update_Debounced(unsigned rec, unsigned dtc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define trip lv_diag_trip_avl_ivvt
#define tra lv_iga_tra_knk
#define PATTERN(n) (*(const unsigned *)(0x1D8AU + 2U * (n)))   /* 91D8AH, through DPP0 */

void Calc_Inj_Pattern(void)
{
    if (!TST(can_fd58, 9)) {
        nr_pat = 8;
    } else {
        unsigned char m = nr_pat_sel_cyl > nr_pat_eng_rev ? nr_pat_sel_cyl : nr_pat_eng_rev;

        nr_pat = nr_pat_scc > m ? nr_pat_scc : m;
    }
    if (nr_pat > pat_inh_iv)
        ZS_U16(lv_inj_pattern) = PATTERN(nr_pat) | 0x8000;
    else
        ZS_U16(lv_inj_pattern) = (PATTERN(nr_pat) & 0x7FFF) | (ZS_U16(lv_inj_pattern) & 0x8000);
    pat_inh_iv = nr_pat;
    if (!TST(lv_pl, 2)) {
        _putbit(0, tra, 14);
        _putbit(nr_pat != 0, tra, 12);
        _putbit(nr_pat != 0, tra, 13);
    } else {
        _putbit(1, tra, 12);
        _putbit(1, tra, 13);
        _putbit(pat_inh_iv == 8, tra, 14);
    }
}

/* the output stages' fault code: 10h, | 1/2/4 by the first stage that
   reports (dtc_cond_s1..s3 bit 15) when lv_ivvt_fba6 says one does */
static unsigned char elec_code(void)
{
    if (vb <= c_vb_diag_ivvt || TST(trip, 0) || ivvt_in_1_struct_ctl_ivvt_lv_inh_ctl_diag_slv_ivvt != 0)
        return 0;
    if (!TST(ZS_U16(lv_ivvt_fba6), 15))
        return 0x10;
    if (TST(dtc_cond_s1, 15))
        return 0x11;
    if (TST(dtc_cond_s2, 15))
        return 0x12;
    if (TST(dtc_cond_s3, 15))
        return 0x14;
    return 0x10;
}

void Diag_IVVT_Elec_Slv(void)
{
    if (ivvt_in_1_struct_ivvt_lv_inh_ivvt != 0)
        return;
    ivvt_in_1_struct_diag_el_ivvt_ctr_diag_slv_ivvt++;
    if (ZS_U8(g_f5fd) != 0)
        ZS_U8(g_f5fd)--;
    else
        _putbit(Diag_DTC_dd62c(elec_code()), tra, 15);
    dtc_cond_s1 &= 0x7FFF;
    dtc_cond_s2 &= 0x7FFF;
    dtc_cond_s3 &= 0x7FFF;
    ZS_U16(lv_ivvt_fba6) &= 0x7FFF;
}

static void dtc(void)
{
    DTC_Update_Debounced(0xD62C, 0x5A9A, c_abc_inc_slv_ivvt, c_abc_max_slv_ivvt);
    _putbit(TST(dtc_status_work, 6), lv_acp_err, 2);
    if (ZS_U8(g_d636) & 0x20)
        ZS_U16(diag_f86e) &= 0xFFFB;
}

void Diag_IVVT_Trip_d62c(void)
{
    _putbit(0, trip, 1);
    _putbit(1, trip, 0);
    t_dly_diag_ivvt = 0;
    ZS_U8(lv_ivvt_d62d) = 1;
    dtc();
    _putbit(0, trip, 3);
    _putbit(0, trip, 4);
    _putbit(0, trip, 5);
}

_Bool Diag_DTC_dd62c(unsigned char code)
{
    if (code == 0) {
        _putbit(0, trip, 2);
    } else if (t_dly_diag_ivvt < c_dly_diag_slv_ivvt) {
        t_dly_diag_ivvt++;
        _putbit(0, trip, 2);
    } else {
        unsigned char d;

        ZS_U8(dtc_test_result) = code & 1 ? 1 : code & 2 ? 2 : code & 4 ? 4 : 0;
        dtc();
        /* which fault the stored DTC holds: bits 3, 4, 5 */
        if (TST(lv_acp_err, 2)) {
            d = ZS_U8(diag_d62c);
            _putbit((d & 1) != 0, trip, 3);
            _putbit((d & 3) == 2, trip, 4);
            _putbit((d & 3) == 0, trip, 5);
        } else {
            _putbit(0, trip, 3);
            _putbit(0, trip, 4);
            _putbit(0, trip, 5);
        }
        _putbit((ZS_U8(diag_d62c) & 2) && ZS_U8(lv_ivvt_d62d) >= c_abc_min_slv_ivvt_scg_lih &&
                tco >= c_tco_min_slv_ivvt_scg_lih && vs <= c_vs_max_slv_ivvt_scg_lih, trip, 2);
    }
    return TST(lv_acp_err, 2);
}

void Diag_IVVT_Mec_Eval(void)
{
    _putbit(!(TST(can_fd58, 9) && TST(can_fd58, 11) &&
              (lc_ocv_diag_es != 0 || (!TST(lv_cdn_diag_maf_dif_ch_int, 11) && !TST(lv_pl, 4)))),
            trip, 0);
    _putbit((TST(lv_cam_err, 5) && c_t_ast_inh_lih_ivvt < t_ast) || TST(lv_cam_err, 6) ||
            ivvt_in_1_struct_diag_mec_ivvt_lv_err_ad_mec_ref_ivvt != 0 ||
            ivvt_in_1_struct_diag_mec_ivvt_lv_err_cam_dif_ivvt != 0 ||
            ivvt_in_1_struct_diag_mec_ivvt_lv_err_tooth_off != 0 || TST(tra, 15),
            trip, 1);
}
