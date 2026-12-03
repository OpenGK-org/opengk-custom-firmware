/*
 * Knock adaptation: the after-start switch (lv_cam_ad_avl_nvmy_ivvt bit
 * 14), the four ignition adaptation maps (240 bytes at 0F395H) and the
 * global retard iga_ad2_knk restored from the NVM block at 00EH..0FEH
 * (sum at 100H) and stored there, each byte limited to 80h, and the
 * environment snapshot of the knock adjustments. Replaces knk_iga_2.a66.
 * The restore reads the maps through the linear address the assembly
 * built ((offset + 0EH) | page << 14, page >> 2, counted up with carry).
 * The sum is written from a word on the user stack, which the elevated
 * write only records (bl_exec_src_ptr); where the C keeps it may differ
 * (compiler issue 36). Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"

void Calc_Knk_Ad_Ast(void) __asm__("CALC_KNK_AD_AST");
void Calc_IGA_Ad2_Knk(void) __asm__("CALC_IGA_AD2_KNK");
void Store_IGA_Knk_Ad_NVM(void) __asm__("STORE_IGA_KNK_AD_NVM");
void Env_IGA_Adj_Knk(void) __asm__("ENV_IGA_ADJ_KNK");
void Clamp_IGA_Knk_Maps(void) __asm__("CLAMP_IGA_KNK_MAPS");
void Init_IGA_Knk_Adapt(void) __asm__("INIT_IGA_KNK_ADAPT");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define MAPS 0xF395U            /* iga_ad_0..3: 4 x 60 bytes */
#define MAPS_LEN 0xF0U

void Calc_Knk_Ad_Ast(void)
{
    int on;

    if (c_swi_ad_knk != 0)
        on = 0;
    else if (c_t_knk_ad_ast <= t_ast)
        on = 1;
    else
        on = !TST(lv_cdn_diag_maf_dif_ch_int, 14) && !TST(lv_pl, 1) && !TST(lv_pl, 2);
    _putbit(on, lv_cam_ad_avl_nvmy_ivvt, 14);
}

static unsigned char lim80(unsigned char v)
{
    return v > 0x80 ? 0x80 : v;
}

void Calc_IGA_Ad2_Knk(void)
{
    unsigned long lin;
    unsigned i;

    if ((TST(lv_pl, 12) && conf_ad_rst != 0) || TST(can_fd58, 2) ||
        nvm_sum(0x0E, 0xF2) != NVM_U16(0x100)) {
        Init_IGA_Knk_Adapt();
        return;
    }
    lin = (unsigned long)(NVM_PAG >> 2) << 16 | ((NVM_OFF + 0x0E) | NVM_PAG << 14);
    for (i = 0; i < MAPS_LEN; i++, lin++)
        ((unsigned char *)MAPS)[i] =
            lim80(*(const unsigned char _far *)_mkfp((unsigned)lin & 0x3FFF, (unsigned)(lin >> 14)));
    iga_ad2_knk = lim80(NVM_U8(0xFE));
}

void Store_IGA_Knk_Ad_NVM(void)
{
    volatile unsigned sum;

    Clamp_IGA_Knk_Maps();
    nvm_write(0x0E, MAPS, MAPS_LEN);
    nvm_write(0xFE, iga_ad2_knk__addr, 1);
    sum = nvm_sum(0x0E, 0xF2);
    nvm_write(0x100, (unsigned)&sum, 2);
}

void Env_IGA_Adj_Knk(void)
{
    ZS_U8(lv_iga_f487) = iga_adj_knk_0_ - 0x80;
    ZS_U8(lv_iga_f488) = iga_adj_knk_1_ - 0x80;
    ZS_U8(lv_iga_f489) = iga_adj_knk_2_ - 0x80;
    ZS_U8(lv_iga_f48a) = iga_adj_knk_3_ - 0x80;
    ZS_U8(lv_knk_f486) = iga_mv_adj_knk - 0x80;
}
