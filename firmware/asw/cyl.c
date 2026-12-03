/*
 * Sequential fuel cut-off: the cylinder selection case (case_sel_cyl 1:
 * stopping, 2: speed rising, 3: part load, from the power-latch and
 * load-change flags as they change, lv_dc_rbm bits 5/6), the number of
 * cylinders cut (nr_sel_cyl: stepped, all 8, or c_nr_sel_cyl_1..3) and its
 * pattern (nr_pat_sel_cyl), the anti-jerk hold (t_fcut_aj from the drive
 * train oscillation time) and the injection pattern update. Replaces
 * cyl.a66. The assembly's BCMP chains: BCMP sets V to the OR of the two
 * bits and C to their AND (PSW.2 is V). Callers read no registers
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_Cyl_Select_Seq(void) __asm__("CALC_CYL_SELECT_SEQ");
void Calc_Cyl_Select_Case(void) __asm__("CALC_CYL_SELECT_CASE");
void SeqFuelCut_CylSel(void) __asm__("SEQFUELCUT_CYLSEL");
void Calc_Inj_Pattern(void) __asm__("CALC_INJ_PATTERN");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define dc lv_dc_rbm
#define step ZS_U8(lv_cyl_c230)

/* the cut pattern for this case and number of cylinders */
static void pattern(void)
{
    Get_Byte_Y_Axis(CAL_AT(ldp_case_sel_cyl__pat_sel_cyl), case_sel_cyl);
    Get_Byte_X_Axis(CAL_AT(ldp_nr_sel_cyl__pat_sel_cyl), nr_sel_cyl);
    nr_pat_sel_cyl = Read_Byte_Far_Scaled(CAL_AT(id_pat_sel_cyl));
}

/* the drive train oscillation time by gear (manual), halved into the
   anti-jerk hold */
static void osc_time(void)
{
    if (TST(abs_def, 4)) {
        t_osc_dt = 0;
    } else {
        Get_IP_Byte_Y_Axis(CAL_AT(ldp_gr_mt__t_osc_dt), gr_mt);
        t_osc_dt = Read_Byte_Far(CAL_AT(id_t_osc_dt));
    }
    t_fcut_aj = t_osc_dt >> 1;
}

/* one more cylinder every 4 calls up to 8 */
void Calc_Cyl_Select_Seq(void)
{
    if (step == 4) {
        step = 1;
        nr_sel_cyl++;
    } else {
        step++;
    }
    if (nr_sel_cyl <= 8) {
        _putbit(1, dc, 3);
        pattern();
    } else {
        _putbit(0, dc, 3);
        nr_sel_cyl = 1;
        step = 0;
    }
}

void Calc_Cyl_Select_Case(void)
{
    if (case_sel_cyl == 0)
        return;
    step = 0;
    if (t_fcut_aj != 0)
        t_fcut_aj--;
    if (t_fcut_aj != 0) {
        ZS_U16(g_f946) = 1;
        return;
    }
    nr_sel_cyl = 8;
    pattern();
    ZS_U16(g_f946) = 0;
    _putbit(0, dc, 4);
    _putbit(0, dc, 3);
    case_sel_cyl = 0;
}

/* a case's cut: stepped (the anti-jerk cut, or no automatic gearbox),
   all 8 without heating or power-up inhibit, else n cylinders and the
   anti-jerk hold once; after the stepped cut ends, case 1 ends and cases
   2 and 3 go to 1 if the engine is stopping */
static void select(unsigned char n, int to_stop)
{
    if (lc_ena_fcut_aj == 0 || TST(abs_def, 4)) {
        Calc_Cyl_Select_Seq();
        if (!TST(dc, 3))
            case_sel_cyl = to_stop && TST(lv_pl, 2) ? 1 : 0;
    } else if (!TST(lv_ch, 6) && lc_inh_dt_pu == 0) {
        nr_sel_cyl = 8;
        pattern();
        case_sel_cyl = 0;
    } else {
        nr_sel_cyl = n;
        pattern();
        _putbit(1, dc, 3);
        if (!TST(dc, 4)) {
            _putbit(1, dc, 4);
            osc_time();
            ZS_U16(g_f946) = 1;
        }
    }
}

static void stop_cut(void)
{
    nr_pat_sel_cyl = 0;
    case_sel_cyl = 0;
}

void SeqFuelCut_CylSel(void)
{
    if (case_sel_cyl == 0) {
        _putbit(0, dc, 3);
        nr_sel_cyl = 1;
        step = 0;
        osc_time();
        ZS_U16(g_f946) = 0;
        _putbit(0, dc, 4);
        if (TST(dc, 5) && TST(lv_pl, 2))
            case_sel_cyl = 1;
        if (TST(dc, 6) && (TST(lv_cdn_diag_maf_dif_ch_int, 14) || TST(lv_pl, 1)))
            case_sel_cyl = 2;
        if (TST(dc, 6) && TST(lv_pl, 0))
            case_sel_cyl = 3;
    }
    if (TST(lv_cdn_diag_maf_dif_ch_int, 11) || TST(lv_pl, 4) || !TST(can_fd58, 9)) {
        stop_cut();
    } else if (case_sel_cyl == 1) {
        if (TST(lv_pl, 0) || TST(lv_cdn_diag_maf_dif_ch_int, 14) || TST(lv_pl, 1)) {
            stop_cut();
        } else if (TST(lv_pl, 6)) {
            nr_sel_cyl = 8;
            pattern();
            case_sel_cyl = 0;
        } else {
            select(c_nr_sel_cyl_1, 0);
        }
    } else if (case_sel_cyl == 2) {
        if (n_grd <= c_n_grd_min_sel_ris || n_dif_cor >= c_n_dif_max_sel_ris ||
            TST(lv_cdn_diag_maf_dif_ch_int, 13))
            stop_cut();
        else
            select(c_nr_sel_cyl_2, 1);
    } else if (case_sel_cyl == 3) {
        if (ZS_U8(lv_tps_f4b6) >= c_tps_grd_max_sel_rpl || maf_word >= c_maf_max_sel_rpl)
            stop_cut();
        else
            select(c_nr_sel_cyl_3, 1);
    }
    if (nr_pat != nr_pat_sel_cyl)
        Calc_Inj_Pattern();
    _putbit(TST(lv_pl, 1), dc, 5);
    _putbit(TST(lv_pl, 2), dc, 6);
}
