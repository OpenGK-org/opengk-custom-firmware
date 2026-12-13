/*
 * The functions of asw/dtc/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_DTC_DTC_H
#define ASW_DTC_DTC_H

#include "tables.h"
#include "dtc_ids.h"          /* DTC_ID_0x.., from inc/dtc_ids.inc */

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

#endif
