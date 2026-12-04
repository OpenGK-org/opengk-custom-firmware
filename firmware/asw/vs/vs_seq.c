/*
 * The coolant sensor's raw value and sum for its mean (every call), then
 * one task per call in turn (lv_cyl_f4af 0-4): the temperature sensors with
 * the throttle detection and the warm-up bits, or one of the four
 * per-cylinder calculation groups.
 *
 * The assembly dispatched through the table at 4C7EH (data_0xa0500.a66)
 * into near arms ending in its tail, which popped the R9 it had pushed;
 * that kept vs_seq in assembly. Here the dispatcher is a switch and each
 * arm a near function; the table still holds the arms' offsets (nothing
 * jumps through it now), so this module stays where vs_seq.a66 was in the
 * layout, next to the near Acq_TCO_Mes and Acq_TIA_Mes. Callers read
 * nothing afterwards (tools/callers.py). Replaces vs_seq.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"

void Diag_TPS_Det(void) __asm__("DIAG_TPS_DET");
void _near Sched_TempDiag_Task(void) __asm__("SCHED_TEMPDIAG_TASK");
void _near CylSeq_Cyl1(void) __asm__("CYLSEQ_CYL1");
void _near CylSeq_Cyl2(void) __asm__("CYLSEQ_CYL2");
void _near CylSeq_Cyl3(void) __asm__("CYLSEQ_CYL3");
void _near CylSeq_Cyl4(void) __asm__("CYLSEQ_CYL4");

void _near Acq_TCO_Mes(void) __asm__("ACQ_TCO_MES");
void _near Acq_TIA_Mes(void) __asm__("ACQ_TIA_MES");
#define V(f, n) void f(void) __asm__(n);
V(Calc_TI_Pos_WallFilm, "CALC_TI_POS_WALLFILM") V(CylCalc_Group_1, "CYLCALC_GROUP_1")
V(CylCalc_Group_2, "CYLCALC_GROUP_2") V(CylCalc_Group_3, "CYLCALC_GROUP_3")
V(Inc_Ctr_Wup_DTC_Clr, "INC_CTR_WUP_DTC_CLR") V(Set_lv_act_aj, "SET_LV_ACT_AJ")
V(Tail_f0ae180_90e, "TAIL_F0AE180_90E")

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define STEP ZS_U8(lv_cyl_f4af)

void _near Sched_TempDiag_Task(void)
{
    Acq_TCO_Mes();
    Acq_TIA_Mes();
    /* the throttle detection, once warm or moving */
    if (!TST(lv_err_tps_det, 0) && (tco >= c_tco_min_fl || vs >= c_vs_min_fl))
        _putbit(1, lv_err_tps_det, 0);
    if (!TST(lv_pl, 11)) {
        if (tco <= 0x9F) {
            _putbit(1, obd_sf, 0);
        } else {
            _putbit(1, obd_sf, 1);
            /* warmed up by 1Ch since start: a warm-up cycle */
            if ((unsigned)tco > (unsigned)tco_st + 0x1C && !TST(lv_cdn_diag_maf_dif_ch_int, 11)) {
                _putbit(1, lv_pl, 11);
                Inc_Ctr_Wup_DTC_Clr();
            }
        }
    }
    Tail_f0ae180_90e();
}

void _near CylSeq_Cyl1(void)
{
    CylCalc_Group_1();
}

void _near CylSeq_Cyl2(void)
{
    Set_lv_act_aj();
}

void _near CylSeq_Cyl3(void)
{
    Calc_TI_Pos_WallFilm();
    CylCalc_Group_2();
}

void _near CylSeq_Cyl4(void)
{
    CylCalc_Group_3();
}

void Diag_TPS_Det(void)
{
    unsigned v = ZS_U16(g_fa80) & 0x3FF;

    v_tco_word = v << 6;
    ZS_U16(tco_adc_sum) += v;
    ZS_U8(tco_adc_cnt)++;
    switch (STEP) {
    case 0: Sched_TempDiag_Task(); break;
    case 1: CylSeq_Cyl1(); break;
    case 2: CylSeq_Cyl2(); break;
    case 3: CylSeq_Cyl3(); break;
    case 4: CylSeq_Cyl4(); break;
    }
    if (++STEP > 4)
        STEP = 0;
}
