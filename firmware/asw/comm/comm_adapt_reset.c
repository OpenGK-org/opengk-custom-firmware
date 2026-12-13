/*
 * KWP: the adaptation resets by local identifier (50h-5Ch), each gated on
 * the ignition (lv_ecu_stat bit 9) and the engine state, with its negative
 * response code (22h conditions not met, 31h out of range) in RL4.
 *
 * The assembly dispatched through the table at 610CH (data_0xa0500.a66)
 * into arms that ended in a shared tail popping what the dispatcher had
 * pushed, which kept it in assembly. Here the dispatcher is a switch and
 * each arm a near function returning its code; the table still holds the
 * arms' offsets (data, which nothing jumps through any more), so this
 * module stays where int.a66 was in the layout (as int.c until it was
 * named for what it holds). Every caller zero-extends
 * the identifier (MOVBZ R12) and reads only RL4 (tools/callers.py).
 * Replaces int.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "kwp_ids.h"
#include "asw/asw.h"
#include "asw/bank/bank.h"
#include "asw/cam/cam.h"
#include "asw/diag/diag.h"
#include "asw/knk/knk.h"
#include "asw/mem/mem.h"
#include "asw/seg/seg.h"
#include "asw/tps/tps.h"
#include "asw/tq/tq.h"
#include "bits.h"

#define ARM(f, n) unsigned char _near f(void) __asm__(n);
ARM(Reset_Adapt_Group, "RESET_ADAPT_GROUP") ARM(Reset_Adapt_Group_2, "RESET_ADAPT_GROUP_2")
ARM(KWP_Reset_Adapt_MafGate, "KWP_RESET_ADAPT_MAFGATE") ARM(KWP_Reset_TPS_AdMmv, "KWP_RESET_TPS_ADMMV")
ARM(KWP_Reset_Adapt_LamGate, "KWP_RESET_ADAPT_LAMGATE") ARM(KWP_Reset_ER_Adapt, "KWP_RESET_ER_ADAPT")
ARM(KWP_Reset_IGA_ER_Mem, "KWP_RESET_IGA_ER_MEM") ARM(KWP_Reset_CPPWM_AdMem, "KWP_RESET_CPPWM_ADMEM")
ARM(KWP_Reset_Adapt_PlGate, "KWP_RESET_ADAPT_PLGATE") ARM(KWP_Reset_Cam_Edges, "KWP_RESET_CAM_EDGES")
ARM(return_error_code_0x31_out_of_range, "RETURN_ERROR_CODE_0X31_OUT_OF_RANGE")

#define CDN lv_cdn_diag_maf_dif_ch_int
#define IGN FLAG(lv_igk)

/* idle (CDN bit 11) with the tester's session */
#define IDLE_SESSION (TST(CDN, 11) && IGN)
/* idle or the closed-loop state (bit 14), with the session */
#define CL_SESSION ((TST(CDN, 11) || TST(CDN, 14)) && IGN)

unsigned char _near Reset_Adapt_Group(void)
{
    if (!IDLE_SESSION)
        return KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
    Call_Reset_amp_ad();
    Set_maf_fac_alti_mmv();
    Init_IGA_Knk_Adapt();
    Set_ratio_tqi_bas_max_stnd_2();
    Calc_TPS_AD_MMV_IS();
    if (conf_lam != 0)
        Reset_ctr_cold_st_b96();
    Reset_cppwm_ad_mem();
    Reset_TQ_Dif_IS_Ad();
    if (FLAG(lv_conf_mis))
        Calc_ER_Thd_Adapt();
    Reset_iga_er_ad_mem();
    Calc_Cam_Ref_Edges();
    return 0;
}

unsigned char _near Reset_Adapt_Group_2(void)
{
    if (!IDLE_SESSION)
        return KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
    Call_Reset_amp_ad();
    Set_maf_fac_alti_mmv();
    return 0;
}

unsigned char _near KWP_Reset_Adapt_MafGate(void)
{
    if (!CL_SESSION)
        return KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
    Init_IGA_Knk_Adapt();
    Set_ratio_tqi_bas_max_stnd_2();
    return 0;
}

unsigned char _near KWP_Reset_TPS_AdMmv(void)
{
    if (!IDLE_SESSION)
        return KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
    Calc_TPS_AD_MMV_IS();
    return 0;
}

unsigned char _near KWP_Reset_Adapt_LamGate(void)
{
    if (!CL_SESSION || conf_lam == 0)
        return KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
    Reset_ctr_cold_st_b96();
    return 0;
}

unsigned char _near KWP_Reset_ER_Adapt(void)
{
    if (!FLAG(lv_conf_mis))
        return KWP_NRC_0x31_REQUEST_OUT_OF_RANGE;
    if (!IDLE_SESSION)
        return KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
    Calc_ER_Thd_Adapt();
    return 0;
}

unsigned char _near KWP_Reset_IGA_ER_Mem(void)
{
    if (!IDLE_SESSION)
        return KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
    Reset_iga_er_ad_mem();
    return 0;
}

unsigned char _near KWP_Reset_CPPWM_AdMem(void)
{
    if (!IDLE_SESSION)
        return KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
    Reset_cppwm_ad_mem();
    return 0;
}

unsigned char _near KWP_Reset_Adapt_PlGate(void)
{
    /* idle, closed loop or part load (lv_pl bit 0), with the session */
    if (!((TST(CDN, 11) || TST(CDN, 14) || FLAG(lv_pl)) && IGN))
        return KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
    Reset_TQ_Dif_IS_Ad();
    return 0;
}

unsigned char _near KWP_Reset_Cam_Edges(void)
{
    if (!IDLE_SESSION)
        return KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
    Calc_Cam_Ref_Edges();
    return 0;
}

unsigned char _near return_error_code_0x31_out_of_range(void)
{
    return KWP_NRC_0x31_REQUEST_OUT_OF_RANGE;
}

unsigned char KWP_IO_Reset_Adaptives(unsigned char lid)
{
    switch (lid) {
    case KWP_IOCLID_0x50_ADAPT_ALL: return Reset_Adapt_Group();
    case KWP_IOCLID_0x51_ADAPT_ALTITUDE: return Reset_Adapt_Group_2();
    case KWP_IOCLID_0x52_ADAPT_KNOCK: return KWP_Reset_Adapt_MafGate();
    case KWP_IOCLID_0x53_ADAPT_TPS_IDLE: return KWP_Reset_TPS_AdMmv();
    case KWP_IOCLID_0x54_ADAPT_LAMBDA_COLD: return KWP_Reset_Adapt_LamGate();
    case KWP_IOCLID_0x55_ADAPT_IDLE_TORQUE: return KWP_Reset_Adapt_PlGate();
    case KWP_IOCLID_0x59_ADAPT_IGN_ROUGHNESS: return KWP_Reset_IGA_ER_Mem();
    case KWP_IOCLID_0x5A_ADAPT_PURGE: return KWP_Reset_CPPWM_AdMem();
    case KWP_IOCLID_0x5B_ADAPT_MISFIRE: return KWP_Reset_ER_Adapt();
    case KWP_IOCLID_0x5C_ADAPT_CAM_EDGES: return KWP_Reset_Cam_Edges();
    default: return return_error_code_0x31_out_of_range();
    }
}
