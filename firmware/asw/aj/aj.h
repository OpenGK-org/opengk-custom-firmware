/*
 * The functions of asw/aj/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_AJ_AJ_H
#define ASW_AJ_AJ_H

/* aj_anti.c */
void Calc_Act_AJ(void) __asm__("CALC_ACT_AJ");
void Calc_AntiJerk_Filt(void) __asm__("CALC_ANTIJERK_FILT");

/* aj_cyl.c */
void CylCalc_Group_1(void) __asm__("CYLCALC_GROUP_1");
void CylCalc_Group_2(void) __asm__("CYLCALC_GROUP_2");
void CylCalc_Group_3(void) __asm__("CYLCALC_GROUP_3");
void Set_lv_act_aj(void) __asm__("SET_LV_ACT_AJ");

#endif
