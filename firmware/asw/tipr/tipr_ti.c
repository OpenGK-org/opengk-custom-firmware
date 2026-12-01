/*
 * The catalyst heating injection correction and the per-cylinder injection
 * phase. Replaces tipr_ti.a66. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Reset_ti_ch_9f0(void) __asm__("RESET_TI_CH_9F0");
void Reset_TI_CH(void) __asm__("RESET_TI_CH");
void Calc_TI_CatHeat(void) __asm__("CALC_TI_CATHEAT");
void Calc_Cyl_InjPhase(void) __asm__("CALC_CYL_INJPHASE");

#define BIT(n) (1U << (n))

void Reset_ti_ch_9f0(void)
{
    ti_ch = 0x8000;
    lv_act_cle_slv_ivvt &= ~BIT(8);
}

void Reset_TI_CH(void)
{
    ti_ch = 0x8000;
}

/* While heating (lv_ch bit 4): the heating lambda from its map (the idle
   one during the diagnosis), times the factor for the coolant temperature
   and the time after start; 1.0 (400H) with a throttle or ignition error
   (lv_act_cle_slv_ivvt bit 8 says so). The injection correction is 200H /
   that lambda (1.0, 8000H, for lambda 1.0, and when not heating). */
void Calc_TI_CatHeat(void)
{
    unsigned l;

    if (!(lv_ch & BIT(4))) {
        ti_ch = 0x8000;
        _putbit(0, lv_act_cle_slv_ivvt, 8);
        return;
    }
    if ((lv_err_tps_det & BIT(2)) || (lv_iga_dif_max_er & BIT(11))) {
        _putbit(1, lv_act_cle_slv_ivvt, 8);
        lamb_ch_av = 0x400;
    } else {
        _putbit(0, lv_act_cle_slv_ivvt, 8);
        if (lv_cdn_diag_maf_dif_ch_int & BIT(14)) {
            Get_IP_Word_Y_Axis(CAL_AT(ldp_maf_ip_lamb_ch_is), maf_word);
            Get_IP_Byte_X_Axis(CAL_AT(ldp_n_32_ip_lamb_ch_is), n_32);
            l = Get_IP_Word_3D_Table(CAL_AT(ip_lamb_ch_is__maf__n_32));
        } else {
            Get_IP_Word_Y_Axis(CAL_AT(ldp_maf_ip_lamb_ch), maf_word);
            Get_IP_Byte_X_Axis(CAL_AT(ldp_n_32_ip_lamb_ch), n_32);
            l = Get_IP_Word_3D_Table(CAL_AT(ip_lamb_ch__maf__n_32));
        }
        Get_IP_Byte_Y_Axis(CAL_AT(ldp_tco_ip_lamb_ch_fac), tco);
        Get_IP_Word_X_Axis(CAL_AT(ldp_t_ast_ip_lamb_ch_fac), t_ast);
        lamb_ch_av = Mul_U16_Hi(l, Get_IP_Word_3D_Table(CAL_AT(ip_lamb_ch_fac__tco__t_ast)));
    }
    ti_ch = lamb_ch_av == 0x400 ? 0x8000 : Div_Frac_U16_Q16(0x200, lamb_ch_av);
}

/* the first cylinder of a cam phase from its calibration (a bit 0-3, FFh
   otherwise), and the following one: 4 less the number of bits above it */
static void cyl_phase(unsigned char c, unsigned char *first, unsigned char *fol)
{
    unsigned n = 0, m = 8;

    if ((c >> 4) || !c) {
        *first = 0;
        *fol = 0xFF;
        return;
    }
    *first = c;
    while (!(c & m)) {
        n++;
        m >>= 1;
    }
    *fol = n ? (unsigned char)(4 - n) : 0;
}

/* the teeth and cylinders of the injection phase from the calibration */
void Calc_Cyl_InjPhase(void)
{
    tooth_nr_tipr_fol = (unsigned char)Sat_Add_U8(c_tooth_nr_tipr_fol_ofs, c_tooth_nr_tipr_first);
    tooth_nr_tipr_first = c_tooth_nr_tipr_first;
    cyl_phase(c_cyl_tipr_first_cam_high, &cyl_tipr_first_cam_high, &cyl_tipr_fol_cam_high);
    cyl_phase(c_cyl_tipr_first_cam_low, &cyl_tipr_first_cam_low, &cyl_tipr_fol_cam_low);
}
