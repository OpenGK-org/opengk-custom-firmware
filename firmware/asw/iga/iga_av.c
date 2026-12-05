/*
 * The ignition angle per cylinder and its efficiencies. Each cylinder's
 * angle (iga_av_0..3, their complements at 0F5A8H..0F5ABH, the mean
 * iga_av_mv) is iga_bas_cor plus the cylinder's offsets (c_iga_as_n +
 * c_iga_as, the knock retard at 0F487H..0F48AH; the sum before the knock
 * retard as iga_0..3), held between iga_min and iga_sp_max_1 where the
 * offset is 0; the manual angle (lc_iga_man_act) or, during the start
 * (lv_ch bit 15), the start angle and its ramp (lv_iga_c2d1) instead.
 * Calc_EFF_IGA runs the angle chain and turns the angle differences into
 * efficiencies through the table at 498AH. Replaces iga_av.a66; L_C0028 is
 * Calc_IGA_Av's tail (the two table words that once named it, at 0A0CE2H
 * and 0A28FCH, are data: page 28H and a count). Callers read no registers
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_IGA_Av(void) __asm__("CALC_IGA_AV");
void L_C0028(void) __asm__("L_C0028");
void Reset_Dc2d1_03a(void) __asm__("RESET_DC2D1_03A");
void ClrBits_lv_ch_060(void) __asm__("CLRBITS_LV_CH_060");
void Calc_IGA_AV_CYL(void) __asm__("CALC_IGA_AV_CYL");
void Calc_IGA_Av_Gen(void) __asm__("CALC_IGA_AV_GEN");
void Calc_EFF_IGA(void) __asm__("CALC_EFF_IGA");

void Calc_EFF_IGA_SP(void) __asm__("CALC_EFF_IGA_SP");
void Calc_IGA_Bas(void) __asm__("CALC_IGA_BAS");
void Calc_IGA_Bas_Cor(void) __asm__("CALC_IGA_BAS_COR");
void Calc_IGA_Dif_Min_Ext_Lim(void) __asm__("CALC_IGA_DIF_MIN_EXT_LIM");
void Calc_IGA_Min(void) __asm__("CALC_IGA_MIN");
void Calc_IGA_Min_TEG(void) __asm__("CALC_IGA_MIN_TEG");
void Calc_IGA_Ref(void) __asm__("CALC_IGA_REF");
void Calc_IGA_Ref_Cor(void) __asm__("CALC_IGA_REF_COR");
void Calc_IGA_Temp_Cor(void) __asm__("CALC_IGA_TEMP_COR");
void Calc_MPL_IGA_ACT(void) __asm__("CALC_MPL_IGA_ACT");
void Calc_TD_Dwell_Base_2(void) __asm__("CALC_TD_DWELL_BASE_2");
void Calc_VO_Sp(void) __asm__("CALC_VO_SP");
void Calc_iga_bas_amp_cor(void) __asm__("CALC_IGA_BAS_AMP_COR");
void Nop_cb6c8(void) __asm__("NOP_CB6C8");
void Nop_cb6ca(void) __asm__("NOP_CB6CA");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define AV ((unsigned char *)iga_av_0__addr)            /* iga_av_0..3 */
#define INV ((unsigned char *)iga_er_seg__addr)         /* their complements */
#define RAW ((unsigned char *)iga_0__addr)              /* iga_0..3 */
#define KNK ((signed char *)lv_iga_f487__addr)          /* knock retard */
#define AS ((const signed char *)&c_iga_as_0)
#define c2d1 ZS_U8(lv_iga_c2d1)
#define c2d7 ZS_U8(lv_iga_c2d7)
#define EFF(d) Get_IP_Word_2D_Table_DWord_YByte(IP2D(0x498A), (unsigned char)(d))

/* every cylinder at v */
static void all(unsigned char v)
{
    unsigned i;

    AV[2] = v;
    AV[1] = v;
    AV[0] = v;
    AV[3] = v;
    iga_av_mv = v;
    for (i = 0; i < 4; i++)
        INV[i] = ~v;
}

void Calc_IGA_Av(void)
{
    unsigned i;

    AV[2] = c_iga_ini;
    AV[1] = c_iga_ini;
    AV[0] = c_iga_ini;
    AV[3] = c_iga_ini;
    for (i = 0; i < 4; i++)
        INV[i] = ~c_iga_ini;
    L_C0028();
}

void L_C0028(void)
{
    eff_iga_av = 0x8000;
    _putbit(lc_iga_st_ena != 0, lv_iga_tra_knk, 0);
}

void Reset_Dc2d1_03a(void)
{
    c2d1 = iga_st;
    ZS_U16(lv_iga_caa6) = Mul_U16_Sat16(iga_st, 10);
    ZS_U8(lv_iga_c2d2) = Get_IP_Byte_2D_Table_DWord_YByte(IP2D(0x4992), tco);
}

void ClrBits_lv_ch_060(void)
{
    _putbit(0, lv_ch, 15);
}

/* cylinder i's angle: base plus offsets (iga_0..3), between iga_min and
   iga_sp_max_1 unless the cylinder has an offset */
static unsigned char angle(unsigned i)
{
    unsigned char as = Sat_Add_S8(AS[i], c_iga_as);
    unsigned char a = Add_Clamp_U8(iga_bas_cor, (signed char)Sat_Add_S8(KNK[i], (signed char)as));
    unsigned char m;

    RAW[i] = a;
    if (as != 0)
        return a;
    m = iga_min > a ? iga_min : a;
    return m < iga_sp_max_1 ? m : iga_sp_max_1;
}

static void set_sp_max(void)
{
    iga_sp_max_1 = iga_sp > iga_min ? iga_sp : iga_min;
}

void Calc_IGA_AV_CYL(void)
{
    unsigned i, sum = 0;

    if (!TST(lv_ast, 6) || !TST(lv_iga_tra_knk, 0))
        return;
    if (TST(lv_pl, 4)) {                        /* the start angle */
        all(iga_st);
        _putbit(1, lv_ch, 15);
        return;
    }
    if (!TST(lv_ch, 15))
        return;
    /* after the start: no less than its angle, ramped down */
    set_sp_max();
    ZS_U16(lv_iga_caa6) = Sat_Sub_U16(ZS_U16(lv_iga_caa6), ZS_U8(lv_iga_c2d2));
    c2d1 = Div_U32_U16_Round(ZS_U16(lv_iga_caa6), 10);
    if (lc_iga_man_act != 0) {
        if (c_iga_man > c2d1) {
            _putbit(0, lv_ch, 15);
            all(c_iga_man);
        } else {
            all(c2d1);
        }
        return;
    }
    for (i = 0; i < 4; i++) {
        unsigned char v = angle(i);

        if (v > c2d1) {
            _putbit(0, lv_ch, 15);
            AV[i] = v;
        } else {
            AV[i] = c2d1;
        }
        sum += AV[i];
        INV[i] = ~AV[i];
    }
    iga_av_mv = sum >> 2;
}

void Calc_IGA_Av_Gen(void)
{
    unsigned i, sum = 0;

    if (!TST(lv_ast, 6) || TST(lv_ch, 15))
        return;
    set_sp_max();
    if (lc_iga_man_act != 0) {
        all(c_iga_man);
        return;
    }
    for (i = 0; i < 4; i++) {
        AV[i] = angle(i);
        sum += AV[i];
        INV[i] = ~AV[i];
    }
    iga_av_mv = sum >> 2;
}

void Calc_EFF_IGA(void)
{
    unsigned char c;
    int k;

    Calc_IGA_Ref();
    Calc_IGA_Bas();
    Nop_cb6c8();
    Calc_VO_Sp();
    Calc_iga_bas_amp_cor();
    c = c2d7;
    if (c == 0 || c == 2 || c == 4 || c == 6 || c == 8)
        Calc_IGA_Temp_Cor();
    Calc_IGA_Bas_Cor();
    Calc_IGA_Ref_Cor();
    Nop_cb6ca();
    if (TST(lv_ast, 6)) {
        if (TST(lv_pl, 4) && TST(lv_iga_tra_knk, 0)) {
            eff_iga_min = 0x8000;
            eff_iga_bas_cor = 0x8000;
        } else {
            iga_bas_cor_knk_add = Add_Clamp_U8(iga_bas_cor, ZS_S8(lv_knk_f486));
            iga_dif_bas = sub_r12_13_ret_r4(iga_ref_cor, iga_bas_cor_knk_add);
            eff_iga_bas_cor = EFF(iga_dif_bas);
            eff_iga_min = EFF(iga_dif_min);
        }
    }
    if (c2d7 == 0)
        Calc_IGA_Min_TEG();
    Calc_EFF_IGA_SP();
    Calc_IGA_Dif_Min_Ext_Lim();
    Calc_IGA_Min();
    Calc_IGA_Av_Gen();          /* n_32 is never above FFh */
    if (TST(lv_ast, 6)) {
        if (TST(lv_pl, 4) && TST(lv_iga_tra_knk, 0)) {
            eff_iga_bas_cor_knk_fil = 0x8000;
            eff_iga_av = 0x8000;
        } else {
            iga_dif_av = sub_r12_13_ret_r4(iga_ref_cor, iga_av_mv);
            eff_iga_av = EFF(iga_dif_av);
            /* the knock retard's filter, by c_crlc_iga_knk */
            k = Sat_Sub_S16((int)((unsigned)ZS_S8(lv_knk_f486) << 8), (int)((unsigned)iga_mv_knk_fil << 8)) >> 8;
            iga_mv_knk_fil = Sat_Add_S8(iga_mv_knk_fil, (signed char)SignByBit7_fe0f((signed char)k, c_crlc_iga_knk));
            iga_bas_cor_knk_fil = Add_Clamp_U8(iga_bas_cor, iga_mv_knk_fil);
            iga_dif_bas_knk_fil = sub_r12_13_ret_r4(iga_ref_cor, iga_bas_cor_knk_fil);
            eff_iga_bas_cor_knk_fil = EFF(iga_dif_bas_knk_fil);
        }
    }
    Calc_MPL_IGA_ACT();
    Calc_TD_Dwell_Base_2();
    if (++c2d7 >= 10)
        c2d7 = 0;
}
