/*
 * The functions of asw/lo/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_LO_LO_H
#define ASW_LO_LO_H

/* lo_lsh_up_pwm.c */
void _near Set_LSH_Up_PWM(void) __asm__("SET_LSH_UP_PWM");

/* lo_lsh.c */
void Calc_LSH_Down_Ctl(void) __asm__("CALC_LSH_DOWN_CTL");
void Calc_LSH_Down_PWM(void) __asm__("CALC_LSH_DOWN_PWM");
void LSH_Down_Heater_Start(void) __asm__("LSH_DOWN_HEATER_START");

/* lo_lsh_2.c */
void Calc_LSH_Up_Init(void) __asm__("CALC_LSH_UP_INIT");
void Calc_LSH_Up_PWM(void) __asm__("CALC_LSH_UP_PWM");
void Calc_LSH_Up_State(void) __asm__("CALC_LSH_UP_STATE");

#endif
