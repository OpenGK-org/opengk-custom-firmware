/*
 * Intake cam: the phase differences between successive measurements
 * (limited to A0h) and the request for an extra adaptation when the cam
 * has settled after moving (lv_cam_ad_avl_nvmy_ivvt bit 0), the NVM
 * adaptation availability (bit 1), and the cam reference and edge
 * averages: restored from the NVM block at 582H..5A7H (sum at 5A8H) or set
 * to their defaults. Replaces cam_nvmy.a66. The restore copies the 16
 * edge words at 586H through the linear address the assembly built
 * ((offset + 586H) | page << 14, page >> 2, counted up with carry), as in
 * knk_iga_2.c. Callers read no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"

void Calc_Cam_Dif(void) __asm__("CALC_CAM_DIF");
void Set_lv_cam_ad_avl_nvmy_ivvt(void) __asm__("SET_LV_CAM_AD_AVL_NVMY_IVVT");
void Restore_Cam_Ad_NVM(void) __asm__("RESTORE_CAM_AD_NVM");
void Calc_Cam_Ref_Edges(void) __asm__("CALC_CAM_REF_EDGES");
void IVVT_Save_CamDif(void) __asm__("IVVT_SAVE_CAMDIF");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define avl lv_cam_ad_avl_nvmy_ivvt
#define last ZS_U8(lv_ivvt_c2f5)        /* the previous measurement */
#define last2 ZS_U8(lv_ivvt_c2f6)       /* the one before */
#define EDGES_A ((unsigned *)0xF6B0U)   /* 16 edge words, twice */
#define EDGES_B ((unsigned *)0xCABAU)

static unsigned char dif(unsigned char a, unsigned char b)
{
    unsigned char d = subtract_r12_r13_negate_if_not_rets_r4(a, b);

    return d >= 0xA0 ? 0xA0 : d;
}

void Calc_Cam_Dif(void)
{
    const unsigned char *cam = (const unsigned char *)(ZS_U16(p_ivvt_cam_m) + 0x14);

    if (cam_1_level == 0)
        cam_in_1_dif = dif(*cam, last2);
    else
        cam_in_2_dif = dif(*cam, last2);
    cam_in_1_2_dif = dif(*cam, last);
    if (cam_in_1_dif < c_cam_hys_req_ad_ext && cam_in_2_dif < c_cam_hys_req_ad_ext &&
        cam_in_1_2_dif > c_cam_dif_min_req_ad_ext) {
        _putbit(1, avl, 0);
        ctr_cam_req_ad_ext = c_ctr_cam_req_ad_ext;
    } else if (ctr_cam_req_ad_ext != 0) {
        ctr_cam_req_ad_ext--;
    } else {
        _putbit(0, avl, 0);
        ctr_cam_req_ad_ext = 0;
    }
    last2 = last;
    last = *cam;
}

void Set_lv_cam_ad_avl_nvmy_ivvt(void)
{
    if (!TST(avl, 2) && TST(lv_dc_rbm, 15))
        _putbit(1, avl, 1);
    ZS_U8(cam_ad_avl_nvm) = TST(avl, 1);
    _putbit(TST(lv_dc_rbm, 15), avl, 2);
}

/* an edge average from a position: 0 below the reference correction,
   else (x + 8000h) >> 4 */
static unsigned char edge(unsigned pos)
{
    int x = Sat_Sub_S16(pos, c_cam_ref_cor_ivvt_in_1 + 0x7FFFU);

    return x < 0 ? 0 : (unsigned)(x + 0x8000U) >> 4;
}

void Restore_Cam_Ad_NVM(void)
{
    unsigned long lin;
    unsigned i;

    if ((TST(lv_pl, 12) && conf_ad_rst != 0) || TST(can_fd58, 2) ||
        nvm_sum(0x582, 0x26) != NVM_U16(0x5A8)) {
        Calc_Cam_Ref_Edges();
        return;
    }
    ZS_U8(cam_ad_avl_nvm) = NVM_U8(0x5A7);
    ZS_U8(cam_ad_avl_nvm_z) = NVM_U8(0x5A7);
    _putbit(NVM_U8(0x5A7) != 0, avl, 1);
    cam_ref_ivvt_in_1 = NVM_U16(0x582);
    cam_ref_ivvt_in_lst_1 = NVM_U16(0x582);
    ZS_U16(cam_ref_nvm) = NVM_U16(0x582);
    cam_ad_ivvt_in_1 = NVM_U16(0x584);
    ZS_U16(cam_ad_nvm) = NVM_U16(0x584);
    lin = (unsigned long)(NVM_PAG >> 2) << 16 | ((NVM_OFF + 0x586) | NVM_PAG << 14);
    for (i = 0; i < 16; i++, lin += 2) {
        unsigned v = *(const unsigned _far *)_mkfp((unsigned)lin & 0x3FFF, (unsigned)(lin >> 14));

        EDGES_A[i] = v;
        EDGES_B[i] = v;
    }
    lv_cam_ad_save_in_1 = NVM_U8(0x5A6);
    ZS_U8(cam_ad_save_nvm) = NVM_U8(0x5A6);
    cam_rise_av = edge(Sat_Add_U16_FFFF(ZS_U8(g_f6d1), 0xA0 - (int)ZS_S8(g_f6d5)));
    cam_fall_av = edge(Sat_Add_U16_FFFF(ZS_U8(g_f6d1), 0x460));
    ZS_U8(cam_fall_av_z) = cam_fall_av;
    ZS_U8(cam_rise_av_z) = cam_rise_av;
}

void Calc_Cam_Ref_Edges(void)
{
    unsigned char i;

    cam_fall_av = 0x72;
    cam_rise_av = 0x36;
    _putbit(0, avl, 1);
    ZS_U8(cam_ad_avl_nvm) = 0;
    ZS_U8(cam_ad_avl_nvm_z) = 0;
    lv_cam_ad_save_in_1 = 0;
    ZS_U8(cam_ad_save_nvm) = 0;
    cam_ref_ivvt_in_1 = c_cam_ini_in << 8;
    cam_ref_ivvt_in_lst_1 = c_cam_ini_in << 8;
    ZS_U16(cam_ref_nvm) = c_cam_ini_in << 8;
    cam_ad_ivvt_in_1 = 0;
    ZS_U16(cam_ad_nvm) = 0;
    for (i = 0; i < 16; i++) {
        EDGES_A[i] = 0x8000;
        EDGES_B[i] = 0x8000;
    }
    IVVT_Save_CamDif();
}
