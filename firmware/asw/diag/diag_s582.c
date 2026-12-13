/*
 * The intake cam adaptation save (NVM block 582H..5A7H, sum at 5A8H): when
 * the adapted reference has moved outside c_cam_hys_ref_ivvt of the
 * initial one, or moved at all with an adaptation pending and a tooth
 * offset tolerance (lv_cam_ad_avl_nvmy_ivvt bit 3), the stored copies
 * (cam_ad_avl_nvm_z, cam_ref_nvm, ...) are written back; otherwise the
 * current values. Replaces diag_s582.a66. The assembly's Calc_Cam_Hys_Ref
 * took its fifth argument on the user stack and had no other caller: it is
 * a static function here (no longer exported). The sum is written from a
 * word on the user stack, which the flash write only records
 * (flash_src); where the C keeps it may differ from the assembly.
 * Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "bits.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"
#include "asw/diag/diag.h"

#define EDGES_A 0xF6B0U         /* the 16 edge words (as cam_nvmy.c) */
#define EDGES_B 0xCABAU

/* the reference's high byte against the initial one's +/- hysteresis;
   inside, it still counts as moved when an adaptation is pending, the
   other byte differs and there is a tolerance */
static int moved(unsigned char ref, unsigned char other, unsigned char tol, unsigned char ini,
                 unsigned char pending)
{
    if (ref < (unsigned char)Sat_Sub_U8(ini, c_cam_hys_ref_ivvt) ||
        ref > (unsigned char)Sat_Add_U8(ini, c_cam_hys_ref_ivvt))
        return 1;
    return pending != 0 && other != ref && tol != 0;
}

void NVM_Save_s582_CamAd(void)
{
    volatile unsigned sum;
    int m = moved(ZS_U8(cam_ref_ivvt_in_1_byte_1_), ZS_U8(cam_ref_ivvt_in_lst_1_byte_1_), c_tol_tooth_off_cam_in, c_cam_ini_in, lv_cam_ad_save_in_1);

    PUTFLAG(m, lv_cam_ad_pwl_not_save_in_1);
    if (!m) {
        nvm_write(0x5A7, cam_ad_avl_nvm__addr, 1);
        nvm_write(0x582, cam_ref_ivvt_in_1__addr, 2);
        nvm_write(0x584, cam_ad_ivvt_in_1__addr, 2);
        nvm_write(0x586, EDGES_A, 0x20);
        nvm_write(0x5A6, lv_cam_ad_save_in_1__addr, 1);
    } else {
        nvm_write(0x5A7, cam_ad_avl_nvm_z__addr, 1);
        nvm_write(0x582, cam_ref_nvm__addr, 2);
        nvm_write(0x584, cam_ad_nvm__addr, 2);
        nvm_write(0x586, EDGES_B, 0x20);
        nvm_write(0x5A6, cam_ad_save_nvm__addr, 1);
    }
    sum = nvm_sum(0x582, 0x26);
    nvm_write(0x5A8, (unsigned)&sum, 2);
}
