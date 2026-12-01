/*
 * Idle air actuator opening at start. Replaces opg.a66. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include "zone_syms.h"
#include "rt.h"

void Set_opg_sp_st_isa_7dc(void) __asm__("SET_OPG_SP_ST_ISA_7DC");
void Calc_ISA_Opening_Start(void) __asm__("CALC_ISA_OPENING_START");

#define BIT(n) (1U << (n))

/* the maps and curves (descriptors in page 28H) */
#define IP_OPG_ST_ABS   IP3D(0x4804)    /* over n_C93C, tco: with abs_def bit 4 */
#define IP_OPG_ST       IP3D(0x4810)    /* the same without */
#define IP_FAC_AMP      IP3D(0x482C)    /* over n_C93C, amp */
#define IP_FAC_TIA      IP2D(0x4824)    /* over tia */
#define IP_OPG_PV       IP2D(0x481C)    /* over pv_av */
#define IP_OPG_SP_ST    IP3D(0x4838)    /* over n_C93C, opg_rel_st */

void Set_opg_sp_st_isa_7dc(void)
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
                                               n_C93C, tco);
    f_amp = Get_IP_Byte_3D_Table_DWord_XWord_YWord(IP_FAC_AMP, n_C93C, amp);
    f_tia = Get_IP_Byte_2D_Table_DWord_YByte(IP_FAC_TIA, tia);
    o = Add_r12_r13_Return_r4(o, Get_IP_Word_2D_Table_DWord_YByte(IP_OPG_PV, pv_av));
    opg_rel_st = Mul_Frac_Sat_x2(Mul_Frac_Sat_x2(o, f_tia), f_amp);
    opg_sp_st_isa = Get_IP_Word_3D_Table_DWord_XWord_YWord(IP_OPG_SP_ST, n_C93C, opg_rel_st);
}
