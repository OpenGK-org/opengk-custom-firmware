/*
 * The functions of asw/vls/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_VLS_VLS_H
#define ASW_VLS_VLS_H

/* vls_down.c */
void Calc_LS_Down_Sig(void) __asm__("CALC_LS_DOWN_SIG");
void Init_LS_Down(void) __asm__("INIT_LS_DOWN");
void Nop_b60cc(void) __asm__("NOP_B60CC");
void Reset_Dfd68_050(void) __asm__("RESET_DFD68_050");

/* vls_down_2.c */
void Calc_LS_Down_OBD2_PUC(void) __asm__("CALC_LS_DOWN_OBD2_PUC");
void Diag_Cat_Eff_VlsDown(void) __asm__("DIAG_CAT_EFF_VLSDOWN");
void Diag_DTC_P0140(void) __asm__("DIAG_DTC_P0140");
void Diag_FSD_CP_VlsDown(void) __asm__("DIAG_FSD_CP_VLSDOWN");

/* vls_struct.c */
void Check_CatStruct_Stub(void) __asm__("CHECK_CATSTRUCT_STUB");
void Check_fd66_Stub(void) __asm__("CHECK_FD66_STUB");
void Diag_DTC_VLS_Up(void) __asm__("DIAG_DTC_VLS_UP");
void Diag_DTC_VLS_Up_Circuit(void) __asm__("DIAG_DTC_VLS_UP_CIRCUIT");
void Diag_DTC_VLS_Up_PUC(void) __asm__("DIAG_DTC_VLS_UP_PUC");
void Diag_DTC_VLS_Up_Stk(void) __asm__("DIAG_DTC_VLS_UP_STK");
void Diag_DTC_VLS_Up_C(void) __asm__("DIAG_DTC_VLS_UP_C");
void Diag_DTC_VLS_Down(void) __asm__("DIAG_DTC_VLS_DOWN");
void Diag_DTC_VLS_Down_PUC(void) __asm__("DIAG_DTC_VLS_DOWN_PUC");
void Set_lv_cps_err(void) __asm__("SET_LV_CPS_ERR");

#endif
