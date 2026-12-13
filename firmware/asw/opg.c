/*
 * Idle air actuator opening at start. Replaces opg.a66. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include "zone_syms.h"
#include "tables.h"
#include "rt.h"
#include "asw/asw.h"
#include "bits.h"

/* the maps and curves (descriptors in page 28H) */
#define IP_OPG_ST_ABS   IP3D(ip3d_opg_rel_st_isa_at__near)    /* over n_eng, tco: with abs_def bit 4 */
#define IP_OPG_ST       IP3D(ip3d_opg_rel_st_isa_mt__near)    /* the same without */
#define IP_FAC_AMP      IP3D(ip3d_fac_amp_opg_st_isa__near)    /* over n_eng, amp */
#define IP_FAC_TIA      IP2D(ip2d_fac_tia_opg_st_isa__near)    /* over tia */
#define IP_OPG_PV       IP2D(ip2d_opg_rel_st_isa_pv__near)    /* over pv_av */
#define IP_OPG_SP_ST    IP3D(ip3d_opg_sp_st_isa__near)    /* over n_eng, opg_rel_st */

void Set_opg_sp_st_isa(void)
{
    opg_sp_st_isa = 0;
}

/* At start (lv_pl bit 4): the opening for the speed and coolant
   temperature plus the one for the pedal, times the factors for the
   ambient pressure and the intake air temperature (each x2, saturated);
   the setpoint from that */
void Calc_ISA_Opening_Start(void)
{
    unsigned o, f_amp, f_tia;

    if (!(lv_pl & BIT(4)))
        return;
    o = Get_IP_Word_3D_Table_DWord_XByte_YWord((abs_def & BIT(4)) ? IP_OPG_ST_ABS : IP_OPG_ST,
                                               n_eng, tco);
    f_amp = Get_IP_Byte_3D_Table_DWord_XWord_YWord(IP_FAC_AMP, n_eng, amp);
    f_tia = Get_IP_Byte_2D_Table_DWord_YByte(IP_FAC_TIA, tia);
    o = Sat_Add_U16_FFFF(o, Get_IP_Word_2D_Table_DWord_YByte(IP_OPG_PV, pv_av));
    opg_rel_st = Mul_Frac_Sat_x2(Mul_Frac_Sat_x2(o, f_tia), f_amp);
    opg_sp_st_isa = Get_IP_Word_3D_Table_DWord_XWord_YWord(IP_OPG_SP_ST, n_eng, opg_rel_st);
}
