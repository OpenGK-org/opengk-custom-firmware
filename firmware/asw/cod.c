/*
 * Readiness and fault-status bitmaps (102 DTCs, one bit each: 0F854H
 * ready, 0D70AH ready this cycle, 0F862H/0F870H not failed) and the
 * coded per-test status bytes (carb_cod_*: Get_Diag_Status_Bits of each
 * test's DTC index). Replaces cod.a66. OBD_Build_DTC_List uses the
 * caller's R9 (a KWP buffer): this C leaves R9 alone. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Init_Fault_Table_1(void) __asm__("INIT_FAULT_TABLE_1");
void Calc_Ready_DC_Ctr(void) __asm__("CALC_READY_DC_CTR");
void Init_Fault_Table_2(void) __asm__("INIT_FAULT_TABLE_2");
void Diag_Coding_MAF_TPS_Plaus(void) __asm__("DIAG_CODING_MAF_TPS_PLAUS");
unsigned char Get_Diag_Status_Bits(unsigned i) __asm__("GET_DIAG_STATUS_BITS");
void OBD_Build_DTC_List(void) __asm__("OBD_BUILD_DTC_LIST");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define NR_DTC 0x66
#define READY ((unsigned *)0xF854U)
#define READY_DC ((unsigned *)0xD70AU)
#define OK_1 ((unsigned *)0xF862U)
#define OK_2 ((unsigned *)0xF870U)
#define STATUS(dst, i) (ZS_U8(dst) = Get_Diag_Status_Bits(i))

/* every DTC's bit set in the map */
static void set_all(unsigned *map)
{
    unsigned i;

    for (i = 0; i < NR_DTC; i++)
        map[i >> 4] |= 1U << (i & 15);
}

void Init_Fault_Table_1(void)
{
    unsigned i;

    if (!TST(lv_conf_mis, 0) || !TST(lv_conf_mis, 1))
        return;
    for (i = 0; i < NR_DTC; i++) {
        OK_1[i >> 4] |= 1U << (i & 15);
        OK_2[i >> 4] |= 1U << (i & 15);
    }
}

void Calc_Ready_DC_Ctr(void)
{
    if (TST(lv_conf_mis, 0) && TST(lv_conf_mis, 1)) {
        set_all(READY);
        ready_dc_ctr = 0;
    }
    if (TST(lv_pl, 15))
        ZS_U16(obd_rdy_cont) = 0xFFFF;
}

void Init_Fault_Table_2(void)
{
    if (TST(lv_conf_mis, 0) && TST(lv_conf_mis, 1))
        set_all(READY_DC);
}

void Diag_Coding_MAF_TPS_Plaus(void)
{
    unsigned i;

    if (ready_dc_ctr >= c_sum_dc_ready)
        for (i = 0; i < 7; i++)
            READY_DC[i] = READY[i];
    STATUS(carb_cod_knk_1, 0x38);
    STATUS(carb_cod_vs, 0x7);
    STATUS(carb_cod_tia, 0xA);
    STATUS(carb_cod_tco, 0xC);
    STATUS(carb_cod_vls_up_1, 0x13);
    STATUS(carb_cod_vls_up_1_puc, 0x15);
    STATUS(carb_cod_vls_up_1_stk, 0x16);
    STATUS(carb_cod_vls_up_1_plaus, 0x14);
    STATUS(lv_maf_c4b4, 0x20);
    STATUS(carb_cod_vls_frq_1, 0x21);
    STATUS(carb_cod_vls_down_1, 0x18);
    STATUS(carb_cod_vls_down_1_puc, 0x19);
    STATUS(carb_cod_lsh_down_1, 0x1C);
    STATUS(carb_cod_lsh_down_obd2_1, 0x1E);
    STATUS(carb_cod_vls_down_plaus_pue_1, 0x23);
    STATUS(carb_cod_vls_down_plaus_1, 0x1A);
    STATUS(carb_cod_ls_down_swt_1, 0x22);
    STATUS(carb_cod_maf_plaus, 0x3);
    STATUS(carb_cod_lam_lim_1, 0x17);
    STATUS(carb_cod_tps_plaus, 0x1);
    STATUS(carb_cod_dtp_con, 0x28);
    STATUS(carb_cod_dtp_noise, 0x29);
    STATUS(carb_cod_cps_mecha, 0x26);
    STATUS(carb_cod_tc, 0x2D);
    STATUS(carb_cod_leak_large, 0x2C);
    STATUS(carb_cod_leak_small_1mm, 0x2B);
    STATUS(carb_cod_leak_small_05mm, 0x2A);
    STATUS(carb_cod_isapwm_h, 0x40);
    STATUS(carb_cod_isapwm_l, 0x3F);
    STATUS(carb_cod_tco_plaus, 0x11);
    STATUS(carb_cod_lsh_up_1, 0x1B);
    STATUS(carb_cod_th, 0x12);
    STATUS(carb_cod_cat_diag_1, 0x1F);
    STATUS(carb_cod_lsh_up_obd2_1, 0x1D);
    STATUS(carb_cod_tco_stuck, 0xD);
    if (TST(lv_pl, 15))
        OBD_Build_DTC_List();
}
