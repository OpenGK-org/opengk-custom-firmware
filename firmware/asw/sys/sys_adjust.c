/*
 * The outputs' start-up and shut-down: IVVT_Hold_Adjust (the PWM module's
 * four channels on P7.0-P7.3: periods 5DBH, 5DBH, 0EA5H, 4E1H, duties 0
 * but channel 3's, from PW3; the IVVT hold PWM's frequency 12CH and
 * divider; CAPCOM outputs on P8.0/P8.1 (CC19, CCM4), P2.11 (CC11, the
 * canister purge's period 249FH), P8.5 (CC21 at T8, the MAF's 493EH) and
 * P2.4 (CC4, the immobilizer's 493EH), each compare at its timer's count
 * plus the period less a duty of 0, and their interrupts),
 * IVVT_Hold_Adjust_2 (all of that switched off, the ports left at their
 * idle levels), Stop_All_Outputs (waits up to 0BBH T1 counts for the
 * secondary air's output diagnosis to finish, twice around its reset,
 * then with interrupts off the ports' initialisation and every output
 * stopped), Resume_After_Flash (CC26 re-armed, interrupts on, the ADC
 * restarted: the hook page 0's table at 0A0476H gives the bootloader for
 * after a flash write, Reset_ADCIC its 0A046AH before) and Reset_MIL_Req (the MIL
 * request cleared, CC28 re-armed: 63H).
 *
 * Where the assembly wrote an extended SFR with EXTR from its 16-bit
 * address (`MOV SFR_FE38, PP0_F038` under EXTR is PP0 = PP0) the same
 * self-copies are kept. The duties are (period + 1) x duty / 10000H as
 * the assembly computed them (MULU, MDH).
 *
 * All far; callers read nothing they leave (tools/callers.py; the fuel
 * pump's initialisation ends in the bootloader, assumed to read R12-R15,
 * which these don't change). The unlabeled, unreachable MULU/ATOMIC
 * words after IVVT_Hold_Adjust_2 are gone. Replaces sys_adjust.a66.
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"
#include "asw/diag/diag.h"
#include "asw/sys/sys.h"
#include "asw/tq/tq.h"
#include "bits.h"

void Resume_After_Flash(void) __asm__("RESUME_AFTER_FLASH");
void Stop_All_Outputs(void) __asm__("STOP_ALL_OUTPUTS");
void IVVT_Hold_Adjust(void) __asm__("IVVT_HOLD_ADJUST");
void IVVT_Hold_Adjust_2(void) __asm__("IVVT_HOLD_ADJUST_2");
void Reset_MIL_Req(void) __asm__("RESET_MIL_REQ");

#define U8 ZS_U8
#define U16 ZS_U16
/* (period + 1) x duty / 10000H */
#define DUTY(p, d) ((unsigned)(((unsigned long)(unsigned)((p) + 1) * (d)) >> 16))
#define SCALE(p, d) ((unsigned)(((unsigned long)(p) * (d)) >> 16))

void Resume_After_Flash(void)
{
    Reset_CC26IC_f1a();
    _putbit(1, PSW, 11);
    Init_ADC();
}

/* the secondary air's output diagnosis running, at most 0BBH T1 counts */
static void wait_diag(void)
{
    unsigned t0 = T1;

    while ((TST(ssc_req, 14) || TST(ssc_req, 13)) && (unsigned)(T1 - t0) < 0xBB)
        ;
}

void Stop_All_Outputs(void)
{
    wait_diag();
    U16(state_out_diag) = 0;
    Reset_Relay_Diag();
    Diag_Output_SecAir();
    wait_diag();
    _putbit(0, PSW, 11);
    Init_ECU_Ports();
    EngInj_DisableOutputs();
    EngIgn_DisableOutputs();
    EngCrank_StopTimingCapture();
    IVVT_Hold_Adjust_2();
    Output_CC5_P2_5_Enable();
    Output_CC12_P2_12_Disable();
    Reset_CC28IC_e22();
    Stop_SSC_Outputs();
    Reset_CC29IC();
    Reset_ADCIC();
    Reset_CC26IC_f38();
}

void IVVT_Hold_Adjust(void)
{
    PWMIC = 0x64;
    _putbit(0, ODP7, 0);
    _putbit(0, P7, 0);
    _putbit(1, DP7, 0);
    PT0 = 0;
    PP0 = 0x05DB;
    _putbit(1, PWMCON0, 4);
    PP0 = PP0;
    PW0 = DUTY(PP0, 0);
    PW0 = PW0;
    PWMCON0 |= 0x0001;
    PWMCON1 |= 0x0001;
    PWMCON1 |= 0x1000;

    _putbit(0, ODP7, 1);
    _putbit(1, P7, 1);
    _putbit(1, DP7, 1);
    PT1 = 0;
    PP1 = 0x05DB;
    _putbit(1, PWMCON0, 5);
    PP1 = PP1;
    PW1 = DUTY(PP1, 0);
    PW1 = PW1;
    PWMCON0 |= 0x0002;
    PWMCON1 |= 0x0002;

    _putbit(0, ODP7, 2);
    _putbit(0, P7, 2);
    _putbit(1, DP7, 2);
    PT2 = 0;
    PP2 = 0x0EA5;
    _putbit(1, PWMCON0, 6);
    PP2 = PP2;
    PW2 = DUTY(PP2, 0);
    PW2 = PW2;
    PWMCON0 |= 0x0004;
    PWMCON1 |= 0x0004;
    U8(hld_adj_ivvt_in_1) = 1;

    _putbit(0, ODP7, 3);
    _putbit(0, P7, 3);
    _putbit(1, DP7, 3);
    PT3 = 0;
    PP3 = 0x04E1;
    _putbit(1, PWMCON0, 7);
    PW3 = DUTY(PP3, PW3);
    U16(ivvt_hpwm_frq_z) = 0x012C;
    U16(ivvt_hpwm_div) = PP3;
    PW3 = PW3;
    U8(ivvt_hpwm_rdy) = 0;
    PWMCON0 |= 0x0808;
    PWMCON1 |= 0x0008;

    _putbit(1, P8, 0);
    _putbit(0, ODP8, 0);
    _putbit(1, DP8, 0);
    _putbit(1, P8, 1);
    _putbit(0, ODP8, 1);
    _putbit(1, DP8, 1);
    CC19IC = 0x4C;
    _bfld(CCM4, 0xF000, 0xD000);
    _bfld(CC11IC, 0xFF, 0);

    _putbit(0, ODP2, 11);
    _putbit(1, P2, 11);
    _putbit(1, DP2, 11);
    U16(cps_pwm_base) = 0x249F;
    U16(cps_pwm_cmp) = SCALE(U16(cps_pwm_base), 0);
    CC11 = U16(cps_pwm_base) - U16(cps_pwm_cmp) + T1;
    _bfld(CCM2, 0xF000, 0xD000);
    _bfld(CC11IC, 0xFF, 0x51);

    _bfld(CC21IC, 0xFF, 0);
    _putbit(0, ODP8, 5);
    _putbit(1, P8, 5);
    _putbit(1, DP8, 5);
    U16(maf_pwm_base) = 0x493E;
    U16(maf_pwm_cmp) = SCALE(U16(maf_pwm_base), 0);
    CC21 = U16(maf_pwm_base) - U16(maf_pwm_cmp) + T8;
    _bfld(CCM5, 0xF0, 0xD0);
    _bfld(CC21IC, 0xFF, 0x4F);
    _bfld(CC4IC, 0xFF, 0);

    _putbit(0, ODP2, 4);
    _putbit(1, P2, 4);
    _putbit(1, DP2, 4);
    U16(imob_pwm_base) = 0x493E;
    U16(imob_pwm_cmp) = SCALE(U16(imob_pwm_base), 0);
    CC4 = U16(imob_pwm_base) - U16(imob_pwm_cmp) + T1;
    _bfld(CCM1, 0x0F, 0x0D);
    _bfld(CC4IC, 0xFF, 0x4B);
}

void IVVT_Hold_Adjust_2(void)
{
    PWMIC = 0;
    PWMCON0 &= 0xEEEE;
    PWMCON1 &= 0xFFEE;
    _putbit(1, P7, 0);
    PWMCON0 &= 0xDDDD;
    PWMCON1 &= 0xFFDD;
    _putbit(0, P7, 1);
    PWMCON0 &= 0xBBBB;
    PWMCON1 &= 0xFFBB;
    _putbit(1, P7, 2);
    _bfld(CCM4, 0x0F, 0);
    _bfld(CC16IC, 0xFF, 0);
    U8(hld_adj_ivvt_in_1) = 1;
    PWMCON0 &= 0x7777;
    PWMCON1 &= 0xFF77;
    _putbit(1, P7, 3);
    _bfld(CCM4, 0xF000, 0);
    _putbit(0, CC19IC, 6);
    _putbit(1, P8, 0);
    _putbit(1, P8, 1);
    _bfld(CC11IC, 0xFF, 0);
    _bfld(CCM2, 0xF000, 0);
    _putbit(1, P2, 11);
    _bfld(CC21IC, 0xFF, 0);
    _bfld(CCM5, 0xF0, 0);
    _putbit(1, P8, 5);
    _bfld(CC4IC, 0xFF, 0);
    _bfld(CCM1, 0x0F, 0);
    _putbit(1, P2, 4);
}

void Reset_MIL_Req(void)
{
    U16(dtc_mil_req) = 0;
    _putbit(0, sched_flags2, 3);
    _bfld(CC28IC, 0xFF, 0);
    _bfld(CCM7, 0x0F, 0);
    _bfld(CC28IC, 0xFF, 0x63);
}
