/*
 * The intake cam's measurement step c and the OCV hold PWM's base:
 * IVVT_MesStep_c (the master structure at p_ivvt_cam_m: its word at +36H
 * set while the slave is the intake's 0CBCAH, its byte at +68H cleared,
 * then the hold base for the intake structure 0CADAH) and
 * Calc_IVVT_HPWM_Base (the oil temperature's axis, then, unless the
 * intake's control is inhibited, the hold delay lv_ivvt_cbd8 from
 * ip_t_dly_add_ivvt_in).
 *
 * Both far; ivvt_cam_3.c calls them and reads nothing they leave. Split
 * from ivvt_pwm.a66 before its ESFR writes (EXTR) could be C (compiler
 * issue 45); the rest is in ivvt_pwm.c.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void IVVT_MesStep_c(void) __asm__("IVVT_MESSTEP_C");
void Calc_IVVT_HPWM_Base(void) __asm__("CALC_IVVT_HPWM_BASE");
void Get_IP_Byte_Y_Axis(unsigned off, unsigned pag, unsigned x) __asm__("GET_IP_BYTE_Y_AXIS");
unsigned char Get_IP_Byte_2D_Table(unsigned off, unsigned pag) __asm__("GET_IP_BYTE_2D_TABLE");

#define INTAKE 0xCADAU                                      /* ivvt_in_1_struct */

void IVVT_MesStep_c(void)
{
    unsigned char *m = (unsigned char *)ZS_U16(p_ivvt_cam_m);

    if (ZS_U16(p_ivvt_cam_s) == 0xCBCA)
        *(unsigned *)(m + 0x36) = 1;
    m[0x68] = 0;
    if ((unsigned)m == INTAKE)
        Calc_IVVT_HPWM_Base();
}

void Calc_IVVT_HPWM_Base(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_toil_1_ivvt), ZS_U8(toil));
    if (ZS_U8(ivvt_in_1_struct_ivvt_lv_inh_ivvt) == 0)
        ZS_U8(lv_ivvt_cbd8) = Get_IP_Byte_2D_Table(CAL_AT(ip_t_dly_add_ivvt_in));
}
