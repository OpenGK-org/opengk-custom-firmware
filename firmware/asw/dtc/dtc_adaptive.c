/*
 * DTC table helpers: the adaptive reset (all fault memory and the DTCs'
 * own reset handlers), a status tick, the search by code and the
 * freeze-frame code. Replaces dtc_adaptive.a66.
 *
 * The DTC table is at 5230H in page 28H (through DPP1): 66h entries of 22
 * bytes, the codes at +0/+2/+4 (by status: 1 and 8, 2, other) and the
 * entry's reset handler as a far pointer at +14/+16 (called through
 * ___c166_icall, as Push_To_System_Stack did). Reset_Adaptive_LearnedValues
 * returns 0 in RL4 (callers read RH4 only by a false find: an AND whose
 * MOVBZ drops it); Count_DTC_By_Status_2 and Read_FreezeFrame_1 return
 * their result (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"

unsigned char Reset_Adaptive_LearnedValues(void) __asm__("RESET_ADAPTIVE_LEARNEDVALUES");
void DTC_Status_Tick(unsigned char *rec) __asm__("DTC_STATUS_TICK");
unsigned char Count_DTC_By_Status_2(unsigned code) __asm__("COUNT_DTC_BY_STATUS_2");
unsigned Read_FreezeFrame_1(unsigned i) __asm__("READ_FREEZEFRAME_1");

#define F(name, label) void name(void) __asm__(label);
F(Calc_LS_Down_OBD2_Mod6, "CALC_LS_DOWN_OBD2_MOD6")
F(ClrBits_state_rbm_cam_dif_ivvt_in_65e, "CLRBITS_STATE_RBM_CAM_DIF_IVVT_IN_65E")
F(ClrBits_state_rbm_cps_mecha_352, "CLRBITS_STATE_RBM_CPS_MECHA_352")
F(ClrBits_state_rbm_dtp_noise_2c8, "CLRBITS_STATE_RBM_DTP_NOISE_2C8")
F(ClrBits_state_rbm_leak_large_474, "CLRBITS_STATE_RBM_LEAK_LARGE_474")
F(ClrBits_state_rbm_leak_small_3d6, "CLRBITS_STATE_RBM_LEAK_SMALL_3D6")
F(ClrBits_state_rbm_ls_down_swt_efa, "CLRBITS_STATE_RBM_LS_DOWN_SWT_EFA")
F(ClrBits_state_rbm_lsh_down_obd2_0b6, "CLRBITS_STATE_RBM_LSH_DOWN_OBD2_0B6")
F(ClrBits_state_rbm_lsh_up_obd2_86e, "CLRBITS_STATE_RBM_LSH_UP_OBD2_86E")
F(ClrBits_state_rbm_maf_dif_ch_20a, "CLRBITS_STATE_RBM_MAF_DIF_CH_20A")
F(ClrBits_state_rbm_tco_plaus_874, "CLRBITS_STATE_RBM_TCO_PLAUS_874")
F(ClrBits_state_rbm_tco_stuck_054, "CLRBITS_STATE_RBM_TCO_STUCK_054")
F(ClrBits_state_rbm_tco_stuck_rng_0ec, "CLRBITS_STATE_RBM_TCO_STUCK_RNG_0EC")
F(ClrBits_state_rbm_th_det_750, "CLRBITS_STATE_RBM_TH_DET_750")
F(ClrBits_state_rbm_tia_plaus_178, "CLRBITS_STATE_RBM_TIA_PLAUS_178")
F(ClrBits_state_rbm_toil_stuck_37e, "CLRBITS_STATE_RBM_TOIL_STUCK_37E")
F(ClrBits_state_rbm_vls_down_plaus_f94, "CLRBITS_STATE_RBM_VLS_DOWN_PLAUS_F94")
F(ClrBits_state_rbm_vls_up_frq_5c6, "CLRBITS_STATE_RBM_VLS_UP_FRQ_5C6")
F(ClrBits_state_rbm_vls_up_plaus_5b2, "CLRBITS_STATE_RBM_VLS_UP_PLAUS_5B2")
F(Reset_OBD_Readiness_Group, "RESET_OBD_READINESS_GROUP")
F(Reset_OBD_Stat, "RESET_OBD_STAT")
F(Reset__ctr_km_mil_on_166, "RESET__CTR_KM_MIL_ON_166")
F(Set_RBM_Cat_Diag_State_2, "SET_RBM_CAT_DIAG_STATE_2")
#undef F

typedef void (*handler)(void);

#define DTC(k, off) (*(const unsigned *)(0x5230U + 22U * (k) + (off)))
#define FF_LIST ((unsigned char *)0xC3DBU)
#define FF_STATE ((unsigned char *)0xC441U)
#define FM_A ((unsigned char *)0xD0D0U)          /* 14-byte records */
#define FLAGS ((unsigned *)0xFD7AU)

unsigned char Reset_Adaptive_LearnedValues(void)
{
    unsigned char *p;
    unsigned i;

    for (p = (unsigned char *)0xD0CEU; p < (unsigned char *)0xD668U; p++)
        *p = 0;
    for (i = 0x65; i != 0; i--) {
        ((handler)((unsigned long)DTC(i, 16) << 16 | DTC(i, 14)))();
        FF_LIST[i] = 0;
        FF_STATE[i] = 0;
    }
    for (i = 0; i < 7; i++)
        FLAGS[i] = 0;
    ZS_U16(kwp_d664) = trt_word;
    Reset_OBD_Readiness_Group();
    Calc_LS_Down_OBD2_Mod6();
    Reset_OBD_Stat();
    Set_RBM_Cat_Diag_State_2();
    ClrBits_state_rbm_dtp_noise_2c8();
    ClrBits_state_rbm_cps_mecha_352();
    ClrBits_state_rbm_leak_small_3d6();
    ClrBits_state_rbm_leak_large_474();
    ClrBits_state_rbm_lsh_up_obd2_86e();
    ClrBits_state_rbm_lsh_down_obd2_0b6();
    ClrBits_state_rbm_cam_dif_ivvt_in_65e();
    ClrBits_state_rbm_tco_stuck_054();
    ClrBits_state_rbm_tco_stuck_rng_0ec();
    ClrBits_state_rbm_tco_plaus_874();
    ClrBits_state_rbm_th_det_750();
    ClrBits_state_rbm_vls_up_plaus_5b2();
    ClrBits_state_rbm_vls_up_frq_5c6();
    ClrBits_state_rbm_ls_down_swt_efa();
    ClrBits_state_rbm_vls_down_plaus_f94();
    ClrBits_state_rbm_toil_stuck_37e();
    ClrBits_state_rbm_maf_dif_ch_20a();
    ClrBits_state_rbm_tia_plaus_178();
    Reset__ctr_km_mil_on_166();
    ZS_U16(dtc_act_shadow) = 0;
    ZS_U16(dtc_act) = 0;
    return 0;
}

/* a reported fault (status bit 5) is acknowledged: bit 7 set, bit 6 and
   the record's byte 1 cleared */
void DTC_Status_Tick(unsigned char *rec)
{
    dtc_status_work = rec[0];
    if (dtc_status_work & (1U << 5)) {
        rec[1] = 0;
        _putbit(1, dtc_status_work, 7);
        _putbit(0, dtc_status_work, 6);
        rec[0] = (unsigned char)dtc_status_work;
    }
}

/* the first entry 0-65h with the code at +2, +0 or +4; FFh if none */
unsigned char Count_DTC_By_Status_2(unsigned code)
{
    unsigned k;

    for (k = 0; k <= 0x65; k++)
        if (DTC(k, 2) == code || DTC(k, 0) == code || DTC(k, 4) == code)
            return (unsigned char)k;
    return 0xFF;
}

unsigned Read_FreezeFrame_1(unsigned i)
{
    unsigned k = FF_LIST[(unsigned char)i];
    unsigned char st = FM_A[k * 14] & 0x0F;

    if (st == 1 || st == 8)
        return DTC(k, 0);
    if (st == 2)
        return DTC(k, 2);
    return DTC(k, 4);
}
