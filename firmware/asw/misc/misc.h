/*
 * The functions of asw/misc/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_MISC_MISC_H
#define ASW_MISC_MISC_H

/* misc_div.a66 */
unsigned long Calc_CtrlModule_Voltage(unsigned long n __attribute__((c166_regparam("R4"))),
                                      unsigned long d __attribute__((c166_regparam("R10"))))
    __asm__("CALC_CTRLMODULE_VOLTAGE");
/* the 32-bit division: n in R4:R5, d in R10:R11, the quotient in R4 */
long Div_S32_Signed(long n __attribute__((c166_regparam("R4"))),
                    long d __attribute__((c166_regparam("R10")))) __asm__("DIV_S32_SIGNED");

#endif
