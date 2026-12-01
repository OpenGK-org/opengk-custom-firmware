/*
 * Fuel pump request latch variants and the crank-error load request.
 * Replaces fuel_lih.a66. Set_Out_FuelReq_4 left first_vld_tooth != 0 in
 * USR0; its caller doesn't read it. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Set_FuelPump_Latch_2(void) __asm__("SET_FUELPUMP_LATCH_2");
void Calc_Crank_Err_LIH(void) __asm__("CALC_CRANK_ERR_LIH");
void Set_Out_FuelReq_4(void) __asm__("SET_OUT_FUELREQ_4");
void Tail_f0c7b8c_d2c(void) __asm__("TAIL_F0C7B8C_D2C");
void Nop_e5d32(void) __asm__("NOP_E5D32");
void Nop_e5d34(void) __asm__("NOP_E5D34");
void DTC_Update_Status_MIL(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_STATUS_MIL");
void Diag_DTC_dd116(void) __asm__("DIAG_DTC_DD116");
void Diag_DTC_dd23c(void) __asm__("DIAG_DTC_DD23C");
void Init_CC5_Output(void) __asm__("INIT_CC5_OUTPUT");

#define TST(w, n) (((w) & (1U << (n))) != 0)

/* the request byte's bit 0 off; the output bits 13 by whether any is left */
static void latch(void)
{
    ZS_U8(state_fuel_req) &= 0xFE;
    if (ZS_U8(state_fuel_req) == 0) {
        _putbit(1, state_out_fault, 13);
        if (!TST(state_out_req, 4))
            _putbit(1, state_out_diag, 13);
    } else {
        _putbit(0, state_out_fault, 13);
        if (!TST(state_out_req, 4))
            _putbit(0, state_out_diag, 13);
    }
}

/* the ECU DTC (record 0D47AH) when lv_ecu_err bit 3 */
static void ecu_dtc(void)
{
    if (TST(lv_ecu_err, 3)) {
        ZS_U8(dtc_ecu_flags) |= 0x20;
        DTC_Update_Status_MIL(0xD47A, 0x57F0);
    }
}

void Set_FuelPump_Latch_2(void)
{
    ZS_U16(sw_timer_b) = 0;
    latch();
    ecu_dtc();
    Diag_DTC_dd23c();
}

void Calc_Crank_Err_LIH(void)
{
    ZS_U16(sw_timer_c) = 0;
    _putbit(0, lv_iga_dif_max_er, 6);
    if (!(ZS_U8(lv_sched_diag_inh) & 1)) {
        ZS_U16(sw_timer_b) = c_t_efp_igk;
        latch();
        ZS_U16(crank_tim_13) = 0x168;
        if (TST(lv_cdn_diag_maf_dif_ch_int, 12)) {
            unsigned char t = (unsigned char)(c_abc_max_crk >> 1);

            crk_err_lih_req = 0;
            if (t < ZS_U8(crank_tim_0))
                ZS_U8(crank_tim_0) = t;
        }
        ecu_dtc();
        _putbit(0, lv_cdn_diag_maf_dif_ch_int, 12);
    }
    Init_CC5_Output();
}

void Set_Out_FuelReq_4(void)
{
    Diag_DTC_dd116();
    if (first_vld_tooth == 0)
        return;
    ZS_U16(sw_timer_b) = 0;
    latch();
}

void Tail_f0c7b8c_d2c(void)
{
    Diag_DTC_dd116();
}

void Nop_e5d32(void)
{
}

void Nop_e5d34(void)
{
}
