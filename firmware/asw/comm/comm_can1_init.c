/*
 * The after-start injection (Calc_TI_AS: the cylinders' after-start times,
 * the start of injection and their inhibit mask from the calibration
 * unless the traction control holds them (lv_asr_req bit 3); the canister
 * purge's after-start duty) and the powertrain CAN's initialisation
 * (CAN1_Init: CAN1 at 0EF00H stopped (C1CSR 0741H), its interrupt, bit
 * timing (3601H) and masks set, the 15 message objects loaded from the
 * template at 50B4H in page 28H, the controller started; the standard
 * torque and the received signals' defaults).
 *
 * Both far; callers read nothing these leave (tools/callers.py). Split
 * from comm_can1.a66, which keeps CAN1_Periodic_Task.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"

void Calc_TI_AS(void) __asm__("CALC_TI_AS");
void CAN1_Init(void) __asm__("CAN1_INIT");
void CAN1_SetDefault_TcuSignals(void) __asm__("CAN1_SETDEFAULT_TCUSIGNALS");
void CAN1_SetDefault_TcsSignals(void) __asm__("CAN1_SETDEFAULT_TCSSIGNALS");
void CAN1_SetDefault_WheelSpeeds(void) __asm__("CAN1_SETDEFAULT_WHEELSPEEDS");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define U8 ZS_U8
#define U16 ZS_U16
#define TEMPLATE ((const unsigned *)0x50B4U)                /* 0A10B4H (DPP1), 15 x 16 bytes */
#define OBJECTS ((volatile unsigned *)0xEF10U)              /* the message objects */
/* the controller's registers: volatile, their writes are its configuration sequence */
#define C1W(n) (*(volatile unsigned *)n##__addr)
#define C1B(n) (*(volatile unsigned char *)n##__addr)

void Calc_TI_AS(void)
{
    if (!TST(U16(lv_asr_req), 3)) {
        U8(ti_as_0_) = c_ti_as_0;
        U8(ti_as_1_) = c_ti_as_1;
        U8(ti_as_2_) = c_ti_as_2;
        U8(ti_as_3_) = c_ti_as_3;
        U8(soi_as) = c_soi_as;
        if (!TST(U16(lv_maf_trim), 9)) {
            U8(inh_iv_as) = c_inh_iv_as;
            U8(msk_inj_cyl_ok) = TST(lv_conf_mis, 2) ? U8(inh_iv_as) | U8(inh_iv_mis) | U8(imob_c286)
                                                     : c_inh_iv_as | U8(lv_iga_c2ea) | U8(imob_c286);
        }
    }
    if (!TST(U16(lv_iga_dif_max_er), 15))
        U16(cppwm_as) = c_cppwm_as;
}

void CAN1_Init(void)
{
    unsigned i;

    C1W(C1CSR) = 0x0741;
    C1W(C1IR) = 0x0100;
    C1W(C1BTR) = 0x3601;
    C1W(C1GMS) = 0xFFFF;
    C1W(C1UGML) = 0xFFFF;
    C1W(C1LGML) = 0xFFFF;
    C1W(C1UMLM) = 0xFFFF;
    C1W(C1LMLM) = 0xFFFF;
    for (i = 0; i < 0x78; i++)
        OBJECTS[i] = TEMPLATE[i];
    C1B(C1CSR) = 0;
    U8(tq_stnd) = c_tq_stnd;
    CAN1_SetDefault_TcuSignals();
    CAN1_SetDefault_TcsSignals();
    CAN1_SetDefault_WheelSpeeds();
}
