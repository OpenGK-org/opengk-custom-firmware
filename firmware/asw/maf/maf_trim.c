/*
 * The MAF trim and the output test: the trim's NVM record (block 632H:
 * the learned flag, the state, the trim voltage, the factor, their CRC at
 * 638H), the end-of-line trim (the voltage written at 3F2AH in page 0 with
 * its complement at 3F2CH, its factor against the calibrated limits), and
 * the output test's state machine (Calc_MAF_Trim_State: each output the
 * tester requests in state_out_req toggled or driven every call: the main
 * relay on P6.6, the diagnosis lamps, the canister purge and fan
 * diagnosis, the ignition stages, the idle actuator's PWM1 (and PWM0), the
 * OCV's hold PWM (PWM3, or its compare values while the driver isn't
 * holding), the canister purge, MAF and immobilizer PWMs; then the
 * scheduler's diagnosis inhibit).
 *
 * The PWM duties are the high word of a 16x16 product (`MULU`, MDH), as
 * the assembly computed them. All far; callers read nothing these leave
 * (tools/callers.py). Split from maf_s632.a66, which keeps
 * BL_Exit_ProgSession (an entry of the bootloader's table at 0A0440H,
 * Phase 4).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"

void NVM_Restore_s632(void) __asm__("NVM_RESTORE_S632");
void NVM_Save_s632(void) __asm__("NVM_SAVE_S632");
void Calc_MAF_Trim_EOL(void) __asm__("CALC_MAF_TRIM_EOL");
void Calc_MAF_Trim_State(void) __asm__("CALC_MAF_TRIM_STATE");

void Ctl_Ign_Output_CC6(unsigned char stage, unsigned dwell) __asm__("CTL_IGN_OUTPUT_CC6");
void Set_Ign_Output_CC6(unsigned char stage) __asm__("SET_IGN_OUTPUT_CC6");
/* misc_div.a66's 32-bit division: n in R4:R5, d in R10:R11, the quotient in R4 */
unsigned long Div_S32_Signed(long n __attribute__((c166_regparam("R4"))),
                             long d __attribute__((c166_regparam("R10"))))
    __asm__("DIV_S32_SIGNED");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define U8 ZS_U8
#define U16 ZS_U16
#define LMT U16(lv_maf_trim)
#define REQ U16(state_out_req)
#define ACT U16(state_out_act)
#define DIAG U16(state_out_diag)
#define FAULT U16(state_out_fault)
#define P6 ZS_SFR16(P6_FFCC)
#define PP0 ZS_SFR16(PP0_F038)                               /* PWM periods (ESFRs) */
#define PP1 ZS_SFR16(PP1_F03A)
#define PW0 ZS_SFR16(PW0_FE30)
#define PW1 ZS_SFR16(PW1_FE32)
#define PW3 ZS_SFR16(PW3_FE36)
#define PAGE0(a) (*(const unsigned char _far *)_mkfp((a), 0))
#define TOGGLE(w, n) _putbit(!TST(w, n), w, n)

/* MULU: the product's high word */
static unsigned mulhi(unsigned a, unsigned b)
{
    return (unsigned)((unsigned long)a * b >> 16);
}

static void nominal(void)
{
    U16(v_maf_trim) = c_v_maf_trim_nom;
    U8(fac_maf_trim) = 0x80;
}

void NVM_Restore_s632(void)
{
    if (TST(can_fd58, 2) || NVM_U16(0x638) != nvm_sum(0x632, 6)) {
        _putbit(0, LMT, 7);
        nominal();
        U8(state_maf_trim) = 0xFF;
        return;
    }
    _putbit(NVM_U8(0x632) != 0, LMT, 7);
    U16(v_maf_trim) = NVM_U16(0x634);
    U8(fac_maf_trim) = NVM_U8(0x636);
    U8(state_maf_trim) = NVM_U8(0x633);
}

void NVM_Save_s632(void)
{
    unsigned learned = TST(LMT, 7), sum;

    nvm_write(0x632, (unsigned)&learned, 1);
    nvm_write(0x634, v_maf_trim__addr, 2);
    nvm_write(0x636, fac_maf_trim__addr, 1);
    nvm_write(0x633, state_maf_trim__addr, 1);
    sum = nvm_sum(0x632, 6);
    nvm_write(0x638, (unsigned)&sum, 2);
}

void Calc_MAF_Trim_EOL(void)
{
    _Bool ok = 0;

    if (!TST(LMT, 7)) {
        if (PAGE0(0x3F28) == 0 && PAGE0(0x3F29) == 0xFF) {
            U8(state_maf_trim) = 0;
            if ((PAGE0(0x3F2A) ^ PAGE0(0x3F2C)) == 0xFF && (PAGE0(0x3F2B) ^ PAGE0(0x3F2D)) == 0xFF) {
                unsigned v = PAGE0(0x3F2B) + ((unsigned)PAGE0(0x3F2A) << 8);

                if (v <= 0x3FF) {
                    ok = 1;
                    U16(v_maf_trim) = v;
                }
            }
        } else {
            U8(state_maf_trim) = 0xFF;
        }
        if (U8(state_maf_trim) == 0 && ok) {
            unsigned t = Mul_U16_Hi(0x9FE, Div_Frac_U16_Q16(U16(v_maf_trim), c_v_maf_trim_nom << 1));
            unsigned char f;

            if (t < 0x47F)
                t = 0x47F;
            else if (t > 0x57E)
                t = 0x57E;
            f = (unsigned char)Sat_Sub_U16(t, 0x47F);
            U8(fac_maf_trim) = f;
            if (f > c_fac_maf_trim_max || f < c_fac_maf_trim_min)
                _putbit(1, LMT, 7);
            else
                nominal();
        } else {
            nominal();
        }
    }
    if (lc_rst_maf_trim != 0)
        nominal();
}

/* the requests that stop the test */
static void stop(void)
{
    REQ = 0;
    U8(inh_iv_as) = 0;
    LMT &= ~0x7E00U;                                    /* bits 9-14 */
}

/* a lamp: toggled while requested, else as the fault has it (macros: the
   bit number of _putbit is a constant) */
#define LAMP(req, n)                                    \
    do {                                                \
        if (req) {                                      \
            _putbit(1, LMT, 8);                         \
            TOGGLE(DIAG, n);                            \
        } else {                                        \
            _putbit(TST(FAULT, n), DIAG, n);            \
        }                                               \
    } while (0)

/* a diagnosis output toggled every fifth call while requested */
#define SLOW(req, n, div)                               \
    do {                                                \
        if (req) {                                      \
            _putbit(1, LMT, 8);                         \
            if ((div) == 0) {                           \
                TOGGLE(DIAG, n);                        \
                (div) = 4;                              \
            } else {                                    \
                (div)--;                                \
            }                                           \
        } else {                                        \
            _putbit(TST(FAULT, n), DIAG, n);            \
            (div) = 0;                                  \
        }                                               \
    } while (0)

/* the OCV hold PWM: a new frequency (5 Hz or more) sets its period and the
   hold value; else the compare value for the duty goes to the hold value
   while it's ready, to PWM3 while the driver holds, else to its compare */
static void ocv(unsigned duty)
{
    unsigned f = U16(ivvthpwm_frq), v;

    if (f != U16(ivvt_hpwm_frq_z)) {
        if (f < 5)
            return;
        U16(ivvt_hpwm_frq_z) = f;
        U8(ivvt_hpwm_rdy) = 0;
        if (f >= 0x16E) {
            U16(ivvt_hpwm_div) = (unsigned)Div_S32_Signed(0x016E3600L, f) - 1;
            U8(ivvt_hpwm_rng) = 0;
        } else {
            U16(ivvt_hpwm_div) = (unsigned)Div_S32_Signed(0x0005B8D8L, f) - 1;
            U8(ivvt_hpwm_rng) = 1;
        }
        U16(ivvt_hpwm_cmp_hold) = mulhi(U16(ivvt_hpwm_div) + 1, duty);
        U8(ivvt_hpwm_rdy) = 1;
        return;
    }
    v = mulhi(U16(ivvt_hpwm_div) + 1, duty);
    if (U8(ivvt_hpwm_rdy) != 0)
        U16(ivvt_hpwm_cmp_hold) = v;
    else if (U8(hld_adj_ivvt_in_1) != 0)
        PW3 = v;
    else
        U16(ivvt_hpwm_cmp) = v;
}

void Calc_MAF_Trim_State(void)
{
    unsigned cam = U16(p_ivvt_cam_m), m;

    if (!TST(LMT, 8))
        return;
    if (!TST(can_fd58, 9))
        stop();
    _putbit(0, LMT, 8);
    if (TST(REQ, 0)) {                                  /* the main relay */
        _putbit(1, LMT, 8);
        if (TST(ACT, 7)) {
            TOGGLE(P6, 6);
        } else {
            stop();
            _putbit(1, REQ, 0);
        }
    } else {
        _putbit(!TST(can_fd9e, 6), P6, 6);
    }
    _putbit(TST(REQ, 0), ACT, 7);
    LAMP(TST(REQ, 6), 12);
    if (TST(LMT, 13)) {
        _putbit(1, LMT, 8);
        _putbit(1, DIAG, 13);
    } else {
        LAMP(TST(LMT, 14), 13);
    }
    LAMP(TST(REQ, 2), 14);
    SLOW(TST(REQ, 3), 9, U8(div_out_cps_diag));
    SLOW(TST(REQ, 1), 10, U8(div_out_fan_diag));
    if (TST(LMT, 9)) {
        if (TST(U16(lv_cdn_diag_maf_dif_ch_int), 14)) {
            _putbit(1, LMT, 8);
        } else {
            _putbit(0, LMT, 9);
            U8(inh_iv_as) = 0;
        }
    }
    U8(msk_inj_cyl_ok) = U8(inh_iv_as) | (TST(lv_conf_mis, 2) ? U8(inh_iv_mis) : U8(lv_iga_c2ea)) |
                         U8(imob_c286);

    /* the ignition stages */
    if (TST(LMT, 10)) {
        _putbit(1, LMT, 8);
        Ctl_Ign_Output_CC6(0, U16(td_bas));
    } else if (TST(ACT, 1)) {
        Set_Ign_Output_CC6(0);
    }
    _putbit(TST(LMT, 10), ACT, 1);
    if (TST(LMT, 11)) {
        _putbit(1, LMT, 8);
        Ctl_Ign_Output_CC6(1, U16(td_bas));
    } else if (TST(ACT, 2)) {
        Set_Ign_Output_CC6(1);
    }
    _putbit(TST(LMT, 11), ACT, 2);

    /* the idle actuator */
    if (TST(REQ, 7)) {
        _putbit(1, LMT, 8);
        PW1 = mulhi(PP1 + 1, (unsigned)(TST(ACT, 3) ? c_min_pwm_isa : c_max_pwm_isa) << 8);
        TOGGLE(ACT, 3);
    } else if (TST(ACT, 4)) {
        PW1 = mulhi(PP1 + 1, U16(isapwm_isa));
        PW0 = mulhi(PP0 + 1, 0);
        _putbit(0, ACT, 3);
    }
    _putbit(TST(REQ, 7), ACT, 4);

    /* the OCV */
    if (TST(REQ, 11)) {
        _putbit(1, LMT, 8);
        ocv((unsigned)(TST(ACT, 5) ? c_min_pwm_ocv : c_max_pwm_ocv) << 8);
        TOGGLE(ACT, 5);
    } else if (TST(ACT, 6)) {
        if (cam == 0xCADA)
            ocv(U16(ivvt_in_1_struct_hpwm_ivvt_ivvtpwm));
        _putbit(0, ACT, 5);
    }
    _putbit(TST(REQ, 11), ACT, 6);

    /* the canister purge */
    if (TST(REQ, 8)) {
        _putbit(1, LMT, 8);
        U16(cps_pwm_cmp) = mulhi(U16(cps_pwm_base), (unsigned)(TST(LMT, 15) ? c_min_pwm_cps : c_max_pwm_cps) << 8);
        TOGGLE(LMT, 15);
    } else if (TST(ACT, 0)) {
        U16(cps_pwm_cmp) = mulhi(U16(cps_pwm_base), U16(cppwm_cps) << 1);
        _putbit(0, LMT, 15);
    }
    _putbit(TST(REQ, 8), ACT, 0);

    /* the MAF sensor's PWM */
    if (TST(LMT, 12) || TST(REQ, 9)) {
        _putbit(1, LMT, 8);
        if (TST(LMT, 12)) {
            m = 0xFDF3;
        } else {
            m = TST(ACT, 8) ? 0x020C : 0xFDF3;
            TOGGLE(ACT, 8);
        }
        U16(lv_maf_f9da) = mulhi(U16(maf_pwm_base), m);
    } else {
        if (TST(U16(lv_err_maf_tps_ratio_2), 5))
            U16(lv_maf_f9da) = mulhi(U16(maf_pwm_base), 0xFDF3);
        else
            U16(lv_maf_f9da) = mulhi(U16(maf_pwm_base), 0x020C);
        _putbit(0, ACT, 8);
    }

    /* the immobilizer's PWM */
    if (TST(REQ, 10)) {
        _putbit(1, LMT, 8);
        U16(imob_f9de) = mulhi(U16(imob_pwm_base), TST(ACT, 9) ? 0 : 0xFF5C);
        TOGGLE(ACT, 9);
    } else if (TST(ACT, 10)) {
        U16(imob_f9de) = mulhi(U16(imob_pwm_base), TST(U16(lv_fmy_imob), 8) ? 0xFF5C : 0);
        _putbit(0, ACT, 9);
    }
    _putbit(TST(REQ, 10), ACT, 10);

    if (TST(LMT, 8) && !TST(LMT, 9))
        U8(lv_sched_diag_inh) |= 4;
    else
        U8(lv_sched_diag_inh) &= 0xFB;
}
