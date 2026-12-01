/*
 * IVVT oil-control solenoid cleaning: a PWM sequence run a calibrated
 * number of cycles when the diagnosis asks for it. Replaces cle.a66.
 *
 * lv_ivvt_c215: cleaning requested; lv_act_cle_slv_ivvt bit 1: the start
 * time is taken, bit 0: the PWM runs. The flag bits are written with
 * _putbit (BSET/BCLR), as in the assembly: compiler issue 33. L_AFFFE is
 * an empty function that sys_spin.a66's pointer table calls. Callers read
 * no registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Set_ctr_cyc_cle_slv_ivvt_f22(void) __asm__("SET_CTR_CYC_CLE_SLV_IVVT_F22");
void IVVT_OCV_CleanSlv(void) __asm__("IVVT_OCV_CLEANSLV");
void L_AFFFE(void) __asm__("L_AFFFE");

#define BIT(n) (1U << (n))
#define TST(w, n) (((w) & BIT(n)) != 0)
#define cle_req ZS_U8(lv_ivvt_c215)
#define IP_PWM_CLE IP2D(0x45A8)     /* over ctr_step_cle_slv_ivvt */

void Set_ctr_cyc_cle_slv_ivvt_f22(void)
{
    ctr_cyc_cle_slv_ivvt = 1;
}

/* the request: condition bit 11, cycles left and the trip bit 14 */
static int cle_cdn(void)
{
    return TST(lv_cdn_diag_maf_dif_ch_int, 11) &&
           ctr_cyc_cle_slv_ivvt <= c_ctr_cyc_cle_slv_ivvt &&
           TST(lv_diag_trip_avl_ivvt, 14);
}

/* Once requested, the PWM starts after a delay from the request (the
   start delay with can_fd58 bit 9, the other one without) and steps
   through its map; after twice c_ctr_step_cle_slv_ivvt steps a cycle is
   counted and the steps start again. */
void IVVT_OCV_CleanSlv(void)
{
    unsigned d;

    if (cle_req == 0) {
        if (cle_cdn()) {
            cle_req = 1;
            _putbit(0, lv_act_cle_slv_ivvt, 1);
            ctr_step_cle_slv_ivvt = 1;
        }
    } else if (!cle_cdn()) {
        _putbit(0, lv_act_cle_slv_ivvt, 0);
        cle_req = 0;
    }
    if (cle_req == 0)
        return;
    if (!TST(lv_act_cle_slv_ivvt, 1)) {
        _putbit(1, lv_act_cle_slv_ivvt, 1);
        t_st_cle_slv_ivvt = t_dly_mes_ivvt;
    } else if (!TST(lv_act_cle_slv_ivvt, 0)) {
        d = t_dly_mes_ivvt - t_st_cle_slv_ivvt;
        if (TST(can_fd58, 9) ? d >= c_t_dly_st_cle_slv_ivvt : d >= c_t_dly_pwl_cle_slv_ivvt)
            _putbit(1, lv_act_cle_slv_ivvt, 0);
    }
    if (!TST(lv_act_cle_slv_ivvt, 0))
        return;
    ivvtpwm_cle_slv = (unsigned char)Mul_S16_Q7_Sat(
        (unsigned char)Get_Byte_2D_Table_DWord_YByte(IP_PWM_CLE, ctr_step_cle_slv_ivvt),
        fac_cor_ivvtpwm);
    if (ctr_step_cle_slv_ivvt < 0xFF)
        ctr_step_cle_slv_ivvt++;
    if (ctr_step_cle_slv_ivvt > 2U * c_ctr_step_cle_slv_ivvt) {
        ctr_step_cle_slv_ivvt = 1;
        if (ctr_cyc_cle_slv_ivvt < 0xFF)
            ctr_cyc_cle_slv_ivvt++;
    }
}

void L_AFFFE(void)
{
}
