/*
 * The functions of asw/cp/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_CP_CP_H
#define ASW_CP_CP_H

/* cp_crc16.c */
unsigned Calc_CRC16_Flash(unsigned long addr, unsigned len) __asm__("CALC_CRC16_FLASH");
/* (the OEM name; it finds the flash region of a download) */
unsigned CanPurge_SetAct_2(unsigned long addr, unsigned len, unsigned sel)
    __asm__("CANPURGE_SETACT_2");

/* cp_ctl.c */
void _near CanPurge_Control_SM(void) __asm__("CANPURGE_CONTROL_SM");

/* cp_deac.c */
void _near CanPurge_Lookup_State(void) __asm__("CANPURGE_LOOKUP_STATE");

/* cp_entry.c */
void CanPurge_Deac_State(void) __asm__("CANPURGE_DEAC_STATE");
void CanPurge_Reset_Gated(void) __asm__("CANPURGE_RESET_GATED");
void _near Reset_cp_norm_deac_state_d74(void) __asm__("RESET_CP_NORM_DEAC_STATE_D74");

/* cp_flow.c */
void _near Calc_MAF_Cyl_Delay(void) __asm__("CALC_MAF_CYL_DELAY");
void _near CanPurge_Calc_FuelFlow(void) __asm__("CANPURGE_CALC_FUELFLOW");

/* cp_hb.c */
void Calc_maf_sp_hb(void) __asm__("CALC_MAF_SP_HB");
void Diag_VS_Purge_Cond(void) __asm__("DIAG_VS_PURGE_COND");
void Nop_cb6c8(void) __asm__("NOP_CB6C8");
void Nop_cb6ca(void) __asm__("NOP_CB6CA");

/* cp_purge.c */
void _near CanPurge_Calc_Flow_2(void) __asm__("CANPURGE_CALC_FLOW_2");
void _near CanPurge_Calc_LamSum(void) __asm__("CANPURGE_CALC_LAMSUM");
void _near CanPurge_State_Upd(void) __asm__("CANPURGE_STATE_UPD");
void _near CanPurge_State_Upd_2(void) __asm__("CANPURGE_STATE_UPD_2");
void _near Set_cp_state_fe8(void) __asm__("SET_CP_STATE_FE8");

/* cp_purge_3.c */
void CanPurge_Set_TState(void) __asm__("CANPURGE_SET_TSTATE");
void CanPurge_SetAct(void) __asm__("CANPURGE_SETACT");
void CanPurge_SetAct_3(void) __asm__("CANPURGE_SETACT_3");
void Lookup_TI_AST_CP(void) __asm__("LOOKUP_TI_AST_CP");

#endif
