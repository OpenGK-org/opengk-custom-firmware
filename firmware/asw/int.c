/*
 * KWP: the adaptation resets by local identifier (50h-5Ch), each gated on
 * the session (can_fd58 bit 9) and the engine state, with its negative
 * response code (22h conditions not met, 31h out of range) in RL4.
 *
 * The assembly dispatched through the table at 610CH (data_0xa0500.a66)
 * into arms that ended in a shared tail popping what the dispatcher had
 * pushed, which kept it in assembly. Here the dispatcher is a switch and
 * each arm a near function returning its code; the table still holds the
 * arms' offsets (data, which nothing jumps through any more), so this
 * module stays where int.a66 was in the layout. Every caller zero-extends
 * the identifier (MOVBZ R12) and reads only RL4 (tools/callers.py).
 * Replaces int.a66.
 */
#include <c166.h>
#include "zone_syms.h"

#define ARM(f, n) unsigned char _near f(void) __asm__(n);
ARM(Reset_Adapt_Group, "RESET_ADAPT_GROUP") ARM(Reset_Adapt_Group_2, "RESET_ADAPT_GROUP_2")
ARM(KWP_Reset_Adapt_MafGate, "KWP_RESET_ADAPT_MAFGATE") ARM(KWP_Reset_TPS_AdMmv, "KWP_RESET_TPS_ADMMV")
ARM(KWP_Reset_Adapt_LamGate, "KWP_RESET_ADAPT_LAMGATE") ARM(KWP_Reset_ER_Adapt, "KWP_RESET_ER_ADAPT")
ARM(KWP_Reset_IGA_ER_Mem, "KWP_RESET_IGA_ER_MEM") ARM(KWP_Reset_CPPWM_AdMem, "KWP_RESET_CPPWM_ADMEM")
ARM(KWP_Reset_Adapt_PlGate, "KWP_RESET_ADAPT_PLGATE") ARM(KWP_Reset_Cam_Edges, "KWP_RESET_CAM_EDGES")
ARM(return_error_code_0x31_out_of_range, "RETURN_ERROR_CODE_0X31_OUT_OF_RANGE")
unsigned char KWP_io_adaptive_values_adjustment(unsigned char lid) __asm__("KWP_IO_ADAPTIVE_VALUES_ADJUSTMENT");

#define V(f, n) void f(void) __asm__(n);
V(Calc_Cam_Ref_Edges, "CALC_CAM_REF_EDGES") V(Calc_ER_Thd_Adapt, "CALC_ER_THD_ADAPT")
V(Calc_TPS_AD_MMV_IS, "CALC_TPS_AD_MMV_IS") V(Init_IGA_Knk_Adapt, "INIT_IGA_KNK_ADAPT")
V(Reset_TQ_Dif_IS_Ad, "RESET_TQ_DIF_IS_AD") V(Reset_cppwm_ad_mem_ee0, "RESET_CPPWM_AD_MEM_EE0")
V(Reset_ctr_cold_st_b96, "RESET_CTR_COLD_ST_B96") V(Reset_iga_er_ad_mem_142, "RESET_IGA_ER_AD_MEM_142")
V(Set_maf_fac_alti_mmv_7a6, "SET_MAF_FAC_ALTI_MMV_7A6")
V(Set_ratio_tqi_bas_max_stnd_2_750, "SET_RATIO_TQI_BAS_MAX_STND_2_750") V(Tail_f0c400c_918, "TAIL_F0C400C_918")

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define CDN lv_cdn_diag_maf_dif_ch_int
#define SESSION TST(can_fd58, 9)

/* idle (CDN bit 11) with the tester's session */
#define IDLE_SESSION (TST(CDN, 11) && SESSION)
/* idle or the closed-loop state (bit 14), with the session */
#define CL_SESSION ((TST(CDN, 11) || TST(CDN, 14)) && SESSION)

unsigned char _near Reset_Adapt_Group(void)
{
    if (!IDLE_SESSION)
        return 0x22;
    Tail_f0c400c_918();
    Set_maf_fac_alti_mmv_7a6();
    Init_IGA_Knk_Adapt();
    Set_ratio_tqi_bas_max_stnd_2_750();
    Calc_TPS_AD_MMV_IS();
    if (conf_lam != 0)
        Reset_ctr_cold_st_b96();
    Reset_cppwm_ad_mem_ee0();
    Reset_TQ_Dif_IS_Ad();
    if (TST(lv_conf_mis, 2))
        Calc_ER_Thd_Adapt();
    Reset_iga_er_ad_mem_142();
    Calc_Cam_Ref_Edges();
    return 0;
}

unsigned char _near Reset_Adapt_Group_2(void)
{
    if (!IDLE_SESSION)
        return 0x22;
    Tail_f0c400c_918();
    Set_maf_fac_alti_mmv_7a6();
    return 0;
}

unsigned char _near KWP_Reset_Adapt_MafGate(void)
{
    if (!CL_SESSION)
        return 0x22;
    Init_IGA_Knk_Adapt();
    Set_ratio_tqi_bas_max_stnd_2_750();
    return 0;
}

unsigned char _near KWP_Reset_TPS_AdMmv(void)
{
    if (!IDLE_SESSION)
        return 0x22;
    Calc_TPS_AD_MMV_IS();
    return 0;
}

unsigned char _near KWP_Reset_Adapt_LamGate(void)
{
    if (!CL_SESSION || conf_lam == 0)
        return 0x22;
    Reset_ctr_cold_st_b96();
    return 0;
}

unsigned char _near KWP_Reset_ER_Adapt(void)
{
    if (!TST(lv_conf_mis, 2))
        return 0x31;
    if (!IDLE_SESSION)
        return 0x22;
    Calc_ER_Thd_Adapt();
    return 0;
}

unsigned char _near KWP_Reset_IGA_ER_Mem(void)
{
    if (!IDLE_SESSION)
        return 0x22;
    Reset_iga_er_ad_mem_142();
    return 0;
}

unsigned char _near KWP_Reset_CPPWM_AdMem(void)
{
    if (!IDLE_SESSION)
        return 0x22;
    Reset_cppwm_ad_mem_ee0();
    return 0;
}

unsigned char _near KWP_Reset_Adapt_PlGate(void)
{
    /* idle, closed loop or part load (lv_pl bit 0), with the session */
    if (!((TST(CDN, 11) || TST(CDN, 14) || TST(lv_pl, 0)) && SESSION))
        return 0x22;
    Reset_TQ_Dif_IS_Ad();
    return 0;
}

unsigned char _near KWP_Reset_Cam_Edges(void)
{
    if (!IDLE_SESSION)
        return 0x22;
    Calc_Cam_Ref_Edges();
    return 0;
}

unsigned char _near return_error_code_0x31_out_of_range(void)
{
    return 0x31;
}

unsigned char KWP_io_adaptive_values_adjustment(unsigned char lid)
{
    switch (lid) {
    case 0x50: return Reset_Adapt_Group();
    case 0x51: return Reset_Adapt_Group_2();
    case 0x52: return KWP_Reset_Adapt_MafGate();
    case 0x53: return KWP_Reset_TPS_AdMmv();
    case 0x54: return KWP_Reset_Adapt_LamGate();
    case 0x55: return KWP_Reset_Adapt_PlGate();
    case 0x59: return KWP_Reset_IGA_ER_Mem();
    case 0x5A: return KWP_Reset_CPPWM_AdMem();
    case 0x5B: return KWP_Reset_ER_Adapt();
    case 0x5C: return KWP_Reset_Cam_Edges();
    default: return return_error_code_0x31_out_of_range();
    }
}
