/*
 * IVVT: the cam measurement's inhibit bit and the master record's pointer
 * to the bank's cam position (0F6D6H, set only for the bank's own record
 * at 0CADAH).
 *
 * Split from ivvt_cam.a66, which keeps Calc_IVVT_CamAd_Pos and its `JMPI`
 * arms (they read its R8 and end in the tail that pops its R6-R9).
 * Callers read nothing afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"

void SetBits_lv_cam_ad_di_ivvt_066(void) __asm__("SETBITS_LV_CAM_AD_DI_IVVT_066");
void IVVT_Set_RamPtr_3(void) __asm__("IVVT_SET_RAMPTR_3");

void SetBits_lv_cam_ad_di_ivvt_066(void)
{
    _putbit(1, lv_cam_ad_di_ivvt, 0);
}

void IVVT_Set_RamPtr_3(void)
{
    unsigned m = ZS_U16(p_ivvt_cam_m);

    if (m == 0xCADA)
        *(unsigned *)(m + 0xDE) = 0xF6D6;
}
