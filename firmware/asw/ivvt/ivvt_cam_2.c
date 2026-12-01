/*
 * IVVT additive cam set point. Replaces ivvt_cam_2.a66. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_Cam_Sp_Add(void) __asm__("CALC_CAM_SP_ADD");
void Calc_IVVT_CamSp_Add(void) __asm__("CALC_IVVT_CAMSP_ADD");
void Calc_Cam_Sp_Add_2(void) __asm__("CALC_CAM_SP_ADD_2");

#define BIT(n) (1U << (n))
#define inh     ivvt_in_1_struct_ivvt_lv_inh_ivvt      /* IVVT inhibited */
#define sp_add  ivvt_in_struct_sp_add_ivvt_cam_sp_add_ivvt
#define add_is  ZS_U16(lv_ivvt_cbe4)    /* the additive at idle */
#define add_pl  ZS_U16(lv_ivvt_cbe6)    /* the additive at part load */
#define state   ZS_U16(state_ivvt)      /* (read as a word, as the assembly does) */

#define IP_PV_MIN    IP2D(0x47B6)       /* over n_C93C, not interpolated */
#define IP_FAC_PL    IP3D(0x47AA)       /* over n_C93C, maf_ivvt */

void Calc_Cam_Sp_Add(void)
{
    if (inh)
        return;
    ivvt_in_struct_sp_add_ivvt_lv_cam_sp_add_ivvt = 1;
    sp_add = 0;
    ivvt_in_struct_sp_add_ivvt_cam_sp_value_ivvt = 0;
}

/* the additives for idle and part load from the coolant temperature at
   start, offset by A0h */
void Calc_IVVT_CamSp_Add(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tco_st_1_ivvt), tco_st);
    if (inh)
        return;
    add_is = Get_IP_Word_2D_Table(CAL_AT(ip_cam_sp_add_ch_is_ivvt_in)) - 0xA0;
    add_pl = Get_IP_Word_2D_Table(CAL_AT(ip_cam_sp_add_ch_pl_ivvt_in)) - 0xA0;
}

/* In state 2, or 4 with lv_dc_rbm bit 15: the additive is A0h at full load
   (lv_pl bits 1, 2), 0 before the warm-up time, the idle additive during
   the diagnosis (lv_cdn_diag_maf_dif_ch_int bit 14), else the part load
   additive scaled by its map once pv_av reaches the speed's minimum. Not
   written while IVVT is inhibited. */
void Calc_Cam_Sp_Add_2(void)
{
    unsigned char f;
    int v;

    if (!((state == 4 && (lv_dc_rbm & BIT(15))) || state == 2))
        return;
    if (lv_pl & (BIT(1) | BIT(2))) {
        v = 0xA0;
    } else if (!(lv_ch & BIT(4)) || t_ast <= c_t_ast_ivvt) {
        v = 0;
    } else if (lv_cdn_diag_maf_dif_ch_int & BIT(14)) {
        v = (int)add_is;
    } else if ((unsigned char)Get_Byte_2D_Table_DWord_YWord(IP_PV_MIN, n_C93C) < pv_av) {
        v = 0;
    } else {
        f = Get_IP_Byte_3D_Table_DWord_XWord_YWord(IP_FAC_PL, n_C93C, maf_ivvt);
        if (inh)
            return;
        v = Read_MD_Signed((int)add_pl, f);
    }
    if (!inh)
        sp_add = v;
}
