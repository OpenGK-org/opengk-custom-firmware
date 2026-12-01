/*
 * IVVT per-bank RAM structure pointers. Replaces ivvt_ptrs.a66.
 *
 * p_ivvt_cam_m points at the current bank's structure in RAM (0CADAH is
 * the one ivvt_cam_3.a66 sets up); words at offsets 8, 0AH, 10H and 22H of
 * it point at that bank's variables. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include "zone_syms.h"

void Reset_sVar1_874(void) __asm__("RESET_SVAR1_874");
void IVVT_Set_RamPtrs(unsigned char *const *src) __asm__("IVVT_SET_RAMPTRS");

#define BIT(n) (1U << (n))
#define cam_m ZS_U16(p_ivvt_cam_m)

void Reset_sVar1_874(void)
{
    unsigned char *m = (unsigned char *)cam_m;

    m[0x1E] = 0;
    lv_cam_ad_di_ivvt &= ~BIT(2);
    ZS_U16(t_ref_req_ivvt) = 0;
    lv_cam_ad_di_ivvt &= ~BIT(0);
    lv_dc_rbm &= ~BIT(15);
    lv_cam_ad_avl_nvmy_ivvt &= ~BIT(2);
    m[0x1F] = 0;
    idx_cam_ad_ivvt = 0x40;
    m[0x1D] = 0;
}

/* For the structure at 0CADAH, its pointers are set to the bank's
   variables first. Then the byte **src goes to byte 1 of the variable at
   pointer 8, and the word at pointer 10H is cleared. */
void IVVT_Set_RamPtrs(unsigned char *const *src)
{
    unsigned *m = (unsigned *)cam_m;
    unsigned char b;

    if ((unsigned)m == 0xCADAU) {
        m[0x08 / 2] = 0xF6D0;
        m[0x0A / 2] = 0xF6D2;
        m[0x10 / 2] = 0xF6D4;
        m[0x22 / 2] = 0xC23A;
    }
    b = **src;
    ((unsigned char *)m[0x08 / 2])[1] = b;
    *(unsigned *)m[0x10 / 2] = 0;
}
