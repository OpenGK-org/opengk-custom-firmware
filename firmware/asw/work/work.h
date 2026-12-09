/*
 * The functions of asw/work/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_WORK_WORK_H
#define ASW_WORK_WORK_H

/* work_proc.c */
_Bool Calc_Mis_Rate_FromFault(unsigned id) __asm__("CALC_MIS_RATE_FROMFAULT");
void DTC_Status_Proc_1(unsigned id) __asm__("DTC_STATUS_PROC_1");
void DTC_Status_Proc_2(unsigned id) __asm__("DTC_STATUS_PROC_2");
void DTC_Status_Proc_3(unsigned id) __asm__("DTC_STATUS_PROC_3");
void Eval_DTC_Status(unsigned id) __asm__("EVAL_DTC_STATUS");

/* work_readiness.c */
void OBD_Readiness_DTC(void) __asm__("OBD_READINESS_DTC");
void OBD_Readiness_Grp4(void) __asm__("OBD_READINESS_GRP4");

#endif
