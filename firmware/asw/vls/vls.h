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
void Diag_DTC_dd23c(void) __asm__("DIAG_DTC_DD23C");
void Diag_FSD_CP_VlsDown(void) __asm__("DIAG_FSD_CP_VLSDOWN");

/* vls_struct.c */
void Check_CatStruct_Stub(void) __asm__("CHECK_CATSTRUCT_STUB");
void Check_fd66_Stub(void) __asm__("CHECK_FD66_STUB");
void Diag_DTC_dd1da(void) __asm__("DIAG_DTC_DD1DA");
void Diag_DTC_dd1dab(void) __asm__("DIAG_DTC_DD1DAB");
void Diag_DTC_dd1f6(void) __asm__("DIAG_DTC_DD1F6");
void Diag_DTC_dd204(void) __asm__("DIAG_DTC_DD204");
void Diag_DTC_dd212(void) __asm__("DIAG_DTC_DD212");
void Diag_DTC_dd220(void) __asm__("DIAG_DTC_DD220");
void Diag_DTC_dd22e(void) __asm__("DIAG_DTC_DD22E");
void Set_lv_cps_err(void) __asm__("SET_LV_CPS_ERR");

#endif
