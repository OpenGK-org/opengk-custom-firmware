/*
 * The functions of asw/dtc/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_DTC_DTC_H
#define ASW_DTC_DTC_H

#include "tables.h"

/* dtc_activation.c */
void DTC_Calc_Activation_MIL(unsigned mask) __asm__("DTC_CALC_ACTIVATION_MIL");
void DTC_Update_Immediate(unsigned rec, unsigned desc) __asm__("DTC_UPDATE_IMMEDIATE");

/* dtc_adaptive.c */
unsigned char Count_DTC_By_Status_2(unsigned code) __asm__("COUNT_DTC_BY_STATUS_2");
unsigned Read_FreezeFrame_1(unsigned i) __asm__("READ_FREEZEFRAME_1");
unsigned char DTC_Clear_FaultMemory(void) __asm__("DTC_CLEAR_FAULTMEMORY");

/* dtc_debounced.c */
void DTC_Update_Debounced(unsigned rec, unsigned desc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED");
void DTC_Update_Debounced_OBD(unsigned rec, unsigned desc, unsigned inc, unsigned max)
    __asm__("DTC_UPDATE_DEBOUNCED_OBD");
void DTC_Update_Imm_V2(unsigned rec, unsigned desc) __asm__("DTC_UPDATE_IMM_V2");
void DTC_Update_Status_MIL(unsigned rec, unsigned desc) __asm__("DTC_UPDATE_STATUS_MIL");

/* dtc_fsd.c */
void Diag_Cat_Eff_SetDTC(void) __asm__("DIAG_CAT_EFF_SETDTC");
void Diag_CP_FSD_SetDTC(void) __asm__("DIAG_CP_FSD_SETDTC");
void Diag_DTC_TCO_Lam(void) __asm__("DIAG_DTC_TCO_LAM");
void Diag_DTC_O2H_0(void) __asm__("DIAG_DTC_O2H_0");
void Diag_DTC_O2H_1(void) __asm__("DIAG_DTC_O2H_1");
void Diag_DTC_Cat_Eff(void) __asm__("DIAG_DTC_CAT_EFF");
void Diag_DTC_P1134(void) __asm__("DIAG_DTC_P1134");
void Diag_DTC_O2_0(void) __asm__("DIAG_DTC_O2_0");
void Diag_DTC_FSD(void) __asm__("DIAG_DTC_FSD");


/* the DTC descriptors (22 bytes each in dtc_desc, page 28H) by their index; a DTC's
   record is dtc_rec_<name> (zone_syms.h). See docs/firmware/dtc-manager.md. */
#define DTC_DESC(id) (dtc_desc__near + 22U * (id))
#define DTC_ID_P0123                      0
#define DTC_ID_P0121                      1
#define DTC_ID_MAF                        2
#define DTC_ID_P0101                      3
#define DTC_ID_MAF_DIF_CH                 4
#define DTC_ID_CRK                        5
#define DTC_ID_CAM                        6
#define DTC_ID_VS_PLAUS                   7
#define DTC_ID_MWSS                       8
#define DTC_ID_VS                         9
#define DTC_ID_TIA                       10
#define DTC_ID_TIA_PLAUS_DIAG            11
#define DTC_ID_TCO                       12
#define DTC_ID_TCO_SUB                   13
#define DTC_ID_TIA_TCO                   14
#define DTC_ID_TCO_RAT                   15
#define DTC_ID_TCO_GRD                   16
#define DTC_ID_TCO_LAM                   17
#define DTC_ID_P0128                     18
#define DTC_ID_P0140                     26
#define DTC_ID_O2_2                      35
#define DTC_ID_FSD                       36
#define DTC_ID_DTP_SENS                  39
#define DTC_ID_DTP_CON                   40
#define DTC_ID_DTP_NOISE                 41
#define DTC_ID_SOV_MECHA                 47
#define DTC_ID_NL_KNK                    56
#define DTC_ID_ISAPWM_L                  63
#define DTC_ID_ISAPWM_H                  64
#define DTC_ID_P0605                     67
#define DTC_ID_VIN                       68
#define DTC_ID_T_SEG                     69
#define DTC_ID_MIS                       70
#define DTC_ID_P1696                     80
#define DTC_ID_P0560                     84
#define DTC_ID_CAN_BUS_OFF               85
#define DTC_ID_TIMEOUT_TCU1              86
#define DTC_ID_TIMEOUT_TCS1              87
#define DTC_ID_P0700                     88
#define DTC_ID_TOIL                      89
#define DTC_ID_TOIL_STUCK                90
#define DTC_ID_TOIL_PLAUS_H              91
#define DTC_ID_TOIL_PLAUS_L              92
#define DTC_ID_TOIL_RAT                  93
#define DTC_ID_AD_MEC_REF_IVVT           94
#define DTC_ID_TOOTH_OFF_IVVT            95
#define DTC_ID_P0016                     96
#define DTC_ID_CAM_DIF_IVVT              97
#define DTC_ID_SLV_IVVT                  98
#define DTC_ID_VB_LOW                    99
#define DTC_ID_VB_HIGH                  100
#define DTC_ID_ACP                      101

#define DTC_ID_VLS_UP                    19
#define DTC_ID_VLS_UP_B                  20
#define DTC_ID_VLS_UP_PUC                21
#define DTC_ID_VLS_UP_STK                22
#define DTC_ID_VLS_UP_C                  23
#define DTC_ID_VLS_DOWN                  24
#define DTC_ID_VLS_DOWN_PUC              25
#define DTC_ID_P0032                     27
#define DTC_ID_P0038                     28
#define DTC_ID_O2H_0                     29
#define DTC_ID_O2H_1                     30
#define DTC_ID_CAT_EFF                   31
#define DTC_ID_P1134                     32
#define DTC_ID_O2_0                      33
#define DTC_ID_O2_1                      34
#define DTC_ID_P0445                     37
#define DTC_ID_CP_4                      38
#define DTC_ID_CP_0                      42
#define DTC_ID_P0448                     46
#define DTC_ID_P0262                     48
#define DTC_ID_P0351                     52
#define DTC_ID_ISA_1                     61
#define DTC_ID_ISA_2                     62
#define DTC_ID_P1545                     65
#define DTC_ID_P0230                     66
#define DTC_ID_P0301                     71
#define DTC_ID_P0650                     75
#define DTC_ID_IMOB_A                    76
#define DTC_ID_IMOB_B                    77
#define DTC_ID_IMOB_C                    78
#define DTC_ID_IMOB_D                    79
#define DTC_ID_P0648                     81
#define DTC_ID_P1624                     82
#define DTC_ID_P1625                     83
#endif
