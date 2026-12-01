/*
 * CAN1 default values for the TCU and TCS torque requests and the wheel
 * speeds when their frames are missing. Replaces tcu_default.a66. Callers
 * read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"

void CAN1_SetDefault_TcuSignals(void) __asm__("CAN1_SETDEFAULT_TCUSIGNALS");
void CAN1_SetDefault_TcsSignals(void) __asm__("CAN1_SETDEFAULT_TCSSIGNALS");
void CAN1_SetDefault_WheelSpeeds(void) __asm__("CAN1_SETDEFAULT_WHEELSPEEDS");
void Calc_MAF_Dif_CH_Upd(void) __asm__("CALC_MAF_DIF_CH_UPD");

#define BIT(n) (1U << (n))
#define lv_maf_9014a (*(const unsigned char *)0x014AU)     /* calibration, 9014AH */

/* a torque request byte (FFh: full, 0: none) as a torque: q * tq_stnd *
   140H / 100H, rounded, at most 7FFFh; also left at can1_tq_scale_tmp */
static __attribute__((noinline)) unsigned tq_scale(unsigned q)
{
    unsigned t = multipied_r12_r13_UGT_r14_rets_r4(q, tq_stnd * 0x140U, 0x100);

    ZS_U16(can1_tq_scale_tmp) = t;
    return t < 0x7FFF ? t : 0x7FFF;
}

void CAN1_SetDefault_TcuSignals(void)
{
    abs_def &= ~BIT(2);
    tar_gc = 0;
    ZS_U8(can_gear_tcu) = 0;
    lv_asr_req &= ~BIT(5);
    abs_def &= ~BIT(11);
    abs_def &= ~BIT(6);
    abs_def &= ~BIT(7);
    swi_cc = 0;
    g_sel_disp = 0;
    f_tcu = 0;
    tcu_obd = 0;
    ZS_U8(can_tcu_obd_status) = 0;
    abs_def &= ~BIT(3);
    abs_def &= ~BIT(1);
    tqi_tcu_can = 0xFF;
    tqi_gs_req = tq_scale(0xFF);
    toil_gb = 0xFF;
    n_tur_conv = 0;
}

void CAN1_SetDefault_TcsSignals(void)
{
    lv_asr_req &= ~BIT(4);
    abs_def &= ~BIT(13);
    lv_asr_req &= ~BIT(7);
    lv_asr_req &= ~BIT(6);
    abs_def &= ~BIT(5);
    abs_def &= ~BIT(12);
    wheel = 0;
    tqi_tcs_can = 0xFF;
    tqi_asr_req = tq_scale(0xFF);
    tqi_msr_can = 0;
    tqi_msr_req = tq_scale(0);
    tqi_slw_tcs_can = 0xFF;
    tqi_asr_slw_req = tq_scale(0xFF);
}

void CAN1_SetDefault_WheelSpeeds(void)
{
    wheel_fl_tcs = 0;
    wheel_fr_tcs = 0;
    wheel_rl_tcs = 0;
    wheel_rr_tcs = 0;
}

/* the diagnosis condition bit 1 from the calibration: set for 2, cleared
   for 3, else left (_putbit: as |= and &= the two become one
   read-modify-write of the word, compiler issue 33) */
void Calc_MAF_Dif_CH_Upd(void)
{
    if (lv_maf_9014a == 2)
        _putbit(1, lv_cdn_diag_maf_dif_ch_int, 1);
    else if (lv_maf_9014a == 3)
        _putbit(0, lv_cdn_diag_maf_dif_ch_int, 1);
}
