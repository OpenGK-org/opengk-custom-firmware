/*
 * The functions of asw/cam/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_CAM_CAM_H
#define ASW_CAM_CAM_H

/* cam_dif.c */
void Calc_RBM_CamDif_IVVT(void) __asm__("CALC_RBM_CAMDIF_IVVT");
void ClrBits_state_rbm_cam_dif_ivvt_in_65e(void) __asm__("CLRBITS_STATE_RBM_CAM_DIF_IVVT_IN_65E");
void Nop_c1650(void) __asm__("NOP_C1650");
void Nop_c1652(void) __asm__("NOP_C1652");
void Reset_state_rbm_cam_dif_ivvt_in_654(void) __asm__("RESET_STATE_RBM_CAM_DIF_IVVT_IN_654");

/* cam_edge.c */
void _near Calc_Crank_Tooth_Pattern(void) __asm__("CALC_CRANK_TOOTH_PATTERN");
void _near Diag_DTC_dd124(void) __asm__("DIAG_DTC_DD124");
void _near Snapshot_Cam_Edge_Ctr(void) __asm__("SNAPSHOT_CAM_EDGE_CTR");

/* cam_nvmy.c */
void Calc_Cam_Dif(void) __asm__("CALC_CAM_DIF");
void Calc_Cam_Ref_Edges(void) __asm__("CALC_CAM_REF_EDGES");
void Restore_Cam_Ad_NVM(void) __asm__("RESTORE_CAM_AD_NVM");
void Set_lv_cam_ad_avl_nvmy_ivvt(void) __asm__("SET_LV_CAM_AD_AVL_NVMY_IVVT");

#endif
