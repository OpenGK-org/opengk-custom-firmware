/*
 * The vehicle speed / canister purge diagnosis reset, and the MAF set point
 * byte. Replaces cp_hb.a66. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include "zone_syms.h"

void Diag_VS_Purge_Cond(void) __asm__("DIAG_VS_PURGE_COND");
void Calc_maf_sp_hb(void) __asm__("CALC_MAF_SP_HB");
void Nop_cb6c0(void) __asm__("NOP_CB6C0");
void Nop_cb6c2(void) __asm__("NOP_CB6C2");
void Nop_cb6c4(void) __asm__("NOP_CB6C4");
void Nop_cb6c8(void) __asm__("NOP_CB6C8");
void Nop_cb6ca(void) __asm__("NOP_CB6CA");

#define BIT(n) (1U << (n))
#define W ZS_U16

/* the diagnosis state, its models and accumulators to their start values
   (the integrators 6000H * 0 >> 15: 0) */
void Diag_VS_Purge_Cond(void)
{
    W(cp_vsdiag_lim) = 0xFFFF;
    lv_cdn_diag_vs_plaus &= ~BIT(4);
    lv_cdn_diag_vs_plaus |= BIT(5);
    lv_cdn_diag_vs_plaus |= BIT(6);
    lv_cdn_diag_vs_plaus &= ~BIT(7);
    lv_cdn_diag_vs_plaus &= ~BIT(8);
    lv_cdn_diag_vs_plaus &= ~BIT(13);
    lv_cdn_diag_vs_plaus &= ~BIT(14);
    lv_cdn_diag_vs_plaus &= ~BIT(15);
    lv_cdn_diag_vs_plaus |= BIT(9);
    lv_cdn_diag_vs_plaus |= BIT(10);
    lv_cdn_diag_vs_plaus &= ~BIT(11);
    lv_cdn_diag_vs_plaus &= ~BIT(12);
    ZS_U8(cp_vsmdl_2) = 0;
    W(cp_vsmdl_1) = 0x4000;
    W(cp_vsmdl_0) = 0;
    W(cp_vsmdl_3) = 0x7FFF;
    W(cp_vsmdl_4) = 0x400;
    W(cp_vsmdl_5) = 0x400;
    W(cp_vsmdl_6) = 0x400;
    W(cp_vsdiag_max) = 0x7FFF;
    W(cp_vsdiag_acc0) = 0;
    W(cp_vsdiag_acc1) = 0;
    W(cp_vsdiag_acc2) = 0;
    W(cp_vsdiag_acc3) = 0;
    W(cp_vsdiag_acc4) = 0;
    W(cp_vsdiag_acc5) = 0;
    W(cp_vsdiag_acc6) = 0;
    W(cp_vsdiag_acc7) = 0;
    lv_cp_act |= BIT(1);
    W(cp_vsmdl_7) = 0;
    W(cp_vsmdl_8) = 0;
    W(lamb_sp_cp) = 0x400;
    W(lv_cp_diag_stat) |= 1;
    W(cp_sp_lim) = 0x400;
    W(cp_flowmdl_p0) = 0x8000;
    W(cp_flowmdl_p1) = 0x8000;
    W(cp_flowmdl_p2) = 0x8000;
    W(cp_flowmdl_i0) = 0;
    W(cp_flowmdl_i1) = 0;
    W(cp_flowmdl_i2) = 0;
    W(cp_flowmdl_p3) = 0x8000;
    W(cp_flowmdl_i3) = 0;
}

/* the MAF set point, and its high byte */
void Calc_maf_sp_hb(void)
{
    W(lv_maf_f7c4) = maf_sp;
    maf_sp_hb = ZS_U8(lv_maf_f7c5);
}

static void nop(void)
{
}
void Nop_cb6c0(void) __attribute__((alias("nop")));
void Nop_cb6c2(void) __attribute__((alias("nop")));
void Nop_cb6c4(void) __attribute__((alias("nop")));
void Nop_cb6c8(void) __attribute__((alias("nop")));
void Nop_cb6ca(void) __attribute__((alias("nop")));
