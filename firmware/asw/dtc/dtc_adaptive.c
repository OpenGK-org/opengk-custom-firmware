/*
 * DTC table helpers: the fault memory's clear (DTC_Clear_FaultMemory: all fault memory and the DTCs'
 * own reset handlers), a status tick, the search by code and the
 * freeze-frame code. Replaces dtc_adaptive.a66.
 *
 * The DTC table is at 5230H in page 28H (through DPP1): 66h entries of 22
 * bytes, the codes at +0/+2/+4 (by status: 1 and 8, 2, other) and the
 * entry's reset handler as a far pointer at +14/+16 (called through
 * ___c166_icall, as App_CallFar_R5R4 did). DTC_Clear_FaultMemory
 * returns 0 in RL4 (callers read RH4 only by a false find: an AND whose
 * MOVBZ drops it); Count_DTC_By_Status_2 and Read_FreezeFrame_1 return
 * their result (tools/callers.py).
 */
#include "tables.h"
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/cam/cam.h"
#include "asw/cat/cat.h"
#include "asw/comm/comm.h"
#include "asw/diag/diag.h"
#include "asw/dtc/dtc.h"
#include "asw/maf/maf.h"
#include "asw/plaus/plaus.h"
#include "asw/rbm/rbm.h"
#include "asw/stuck/stuck.h"
#include "asw/th/th.h"

void DTC_Status_Tick(unsigned char *rec) __asm__("DTC_STATUS_TICK");

typedef void (*handler)(void);

#define DTC(k, off) (*(const unsigned *)((dtc_desc__near + 0x2U) + 22U * (k) + (off)))
#define FF_LIST ((unsigned char *)fmy_f_list__addr)
#define FF_STATE ((unsigned char *)fmy_s_f_list__addr)
#define FM_A ((unsigned char *)fmy_rec__addr)          /* 14-byte records */
#define FLAGS ((unsigned *)lv_cam_err__addr)

unsigned char DTC_Clear_FaultMemory(void)
{
    unsigned char *p;
    unsigned i;

    for (p = (unsigned char *)fmy_f_anz__addr; p < (unsigned char *)dtc_fmy_cfm_0___addr; p++)
        *p = 0;
    for (i = 0x65; i != 0; i--) {
        ((handler)((unsigned long)DTC(i, 16) << 16 | DTC(i, 14)))();
        FF_LIST[i] = 0;
        FF_STATE[i] = 0;
    }
    for (i = 0; i < 7; i++)
        FLAGS[i] = 0;
    ZS_U16(trt_word_dtc_clr) = trt_word;
    Reset_OBD_Readiness_Group();
    Calc_LS_Down_OBD2_Mod6();
    Reset_OBD_Stat();
    Set_RBM_Cat_Diag_State_2();
    ClrBits_state_rbm_dtp_noise();
    ClrBits_state_rbm_cps_mecha();
    ClrBits_state_rbm_leak_small();
    ClrBits_state_rbm_leak_large();
    ClrBits_state_rbm_lsh_up_obd2();
    ClrBits_state_rbm_lsh_down_obd2();
    ClrBits_state_rbm_cam_dif_ivvt_in();
    ClrBits_state_rbm_tco_stuck();
    ClrBits_state_rbm_tco_stuck_rng();
    ClrBits_state_rbm_tco_plaus();
    ClrBits_state_rbm_th_det();
    ClrBits_state_rbm_vls_up_plaus();
    ClrBits_state_rbm_vls_up_frq();
    ClrBits_state_rbm_ls_down_swt();
    ClrBits_state_rbm_vls_down_plaus();
    ClrBits_state_rbm_toil_stuck();
    ClrBits_state_rbm_maf_dif_ch();
    ClrBits_state_rbm_tia_plaus();
    Reset_Dist_MIL_On();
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
