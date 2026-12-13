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
#include "asw/asw.h"
#include "asw/dtc/dtc.h"
#include "asw/fuel/fuel.h"
#include "asw/sys/sys.h"
#include "asw/vls/vls.h"
#include "bits.h"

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
    if (FLAG(lv_ecu_err)) {
        ZS_U8(dtc_ecu_flags) |= 0x20;
        DTC_Update_Status_MIL(dtc_rec_p0605__addr, DTC_DESC(DTC_ID_0x43_P0605_ECU_ROM));
    }
}

void Set_FuelPump_Latch_2(void)
{
    ZS_U16(tmr_efp) = 0;
    latch();
    ecu_dtc();
    Diag_DTC_P0140();
}

void Calc_Crank_Err_LIH(void)
{
    ZS_U16(tmr_max_ecu) = 0;
    _putbit(0, lv_iga_dif_max_er, 6);
    if (!(ZS_U8(lv_sched_diag_inh) & 1)) {
        ZS_U16(tmr_efp) = c_t_efp_igk;
        latch();
        ZS_U16(tmr_trt) = 0x168;
        if (TST(lv_cdn_diag_maf_dif_ch_int, 12)) {
            unsigned char t = (unsigned char)(c_abc_max_crk >> 1);

            crk_err_lih_req = 0;
            if (t < ZS_U8(abc_crk))
                ZS_U8(abc_crk) = t;
        }
        ecu_dtc();
        _putbit(0, lv_cdn_diag_maf_dif_ch_int, 12);
    }
    Init_CC5_Output();
}

void Set_Out_FuelReq_4(void)
{
    Diag_DTC_Crk();
    if (first_vld_tooth == 0)
        return;
    ZS_U16(tmr_efp) = 0;
    latch();
}

void Call_Diag_DTC_Crk(void)
{
    Diag_DTC_Crk();
}

void Nop_e5d32(void)
{
}

void Nop_e5d34(void)
{
}
