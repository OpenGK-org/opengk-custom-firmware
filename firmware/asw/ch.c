/*
 * Catalyst heating: coordination, heating state and the MAF integral during
 * heating. Replaces ch.a66. Callers read no registers afterwards
 * (tools/callers.py); Log_Event_f96a is called from the event table
 * (evlog.h).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "evlog.h"

void Reset_lv_ch_294(void) __asm__("RESET_LV_CH_294");
void CatHeat_Coord(void) __asm__("CATHEAT_COORD");
void Log_Event_f96a(void) __asm__("LOG_EVENT_F96A");
void Calc_CatHeat_State_2(void) __asm__("CALC_CATHEAT_STATE_2");
void Calc_MAF_Int_CH(void) __asm__("CALC_MAF_INT_CH");

#define BIT(n) (1U << (n))
#define t_ti   ZS_U16(lv_cat_f6fc)     /* heating time left, injection */
#define t_iga  ZS_U16(lv_cat_f6fe)     /* heating time left, ignition */
#define active ZS_U16(lv_cat_f96a)

void Reset_lv_ch_294(void)
{
    lv_ch &= ~BIT(3);
    lv_ch &= ~BIT(4);
    t_ti = 0;
    t_iga = 0;
    maf_int_ch = 0;
}

/* At start with the ambient pressure and air temperature above their
   minimums: the heating times from the coolant temperature at start;
   heating on (lv_lam_fd2c bit 15, lv_ch bit 3, bit 4 with an injection
   time) for a nonzero ignition time, else off */
void CatHeat_Coord(void)
{
    maf_int_ch = 0;
    if (amp_ad <= c_amp_ad_min_ch || tia_st <= c_tia_st_min_ch)
        return;
    Get_Byte_Y_Axis(CAL_AT(ldpm_tco_7), tco_st);
    t_ti = Read_Word_Far(CAL_AT(id_t_cat_ti__tco_st));
    Get_Byte_Y_Axis(CAL_AT(ldpm_tco_7), tco_st);
    t_iga = Read_Word_Far(CAL_AT(id_t_cat_iga__tco_st));
    /* the flags with _putbit (BSET/BCLR): as |= and &= in the two branches,
       the word is read before the branch and written in each (compiler
       issue 33) */
    if (!t_iga) {
        _putbit(0, lv_lam_fd2c, 15);
        _putbit(0, lv_ch, 4);
        _putbit(0, lv_ch, 3);
        return;
    }
    _putbit(1, lv_lam_fd2c, 15);
    _putbit(1, lv_ch, 3);
    if (t_ti)
        _putbit(1, lv_ch, 4);
    active = 1;
}

void Log_Event_f96a(void)
{
    active = 1;
    evlog(0x2D);
}

/* The times count down; heating (lv_ch bit 3) ends with the ignition time,
   the MAF integral reached (bit 5), the vehicle moving, the engine warm
   while driving or with the A/C on, or a sensor error; bit 4 ends with the
   injection time or with heating */
void Calc_CatHeat_State_2(void)
{
    if (t_iga)
        t_iga = t_iga - 1;
    if (!t_iga || (lv_ch & BIT(5)) || vs > c_iga_vs_max_ch ||
        ((abs_def & BIT(2)) && tco > c_tco_dri_min_ch) ||
        ((lv_im_acin & BIT(4)) && tco > c_tco_acin_min_ch) ||
        (lv_cam_err & (BIT(2) | BIT(3) | BIT(5))) || (lv_dur_igc_0_err & (BIT(13) | BIT(14))))
        lv_ch &= ~BIT(3);
    if (t_ti)
        t_ti = t_ti - 1;
    if (!t_ti || !(lv_ch & BIT(3)))
        lv_ch &= ~BIT(4);
    if (!(lv_ch & BIT(3)))
        active = 0;
}

/* the MAF integral (maf_kgh / 10H a call, saturated) while heating, bit 5
   once it passes c_maf_int_ch_max */
void Calc_MAF_Int_CH(void)
{
    if ((lv_ch & BIT(5)) || (lv_cdn_diag_maf_dif_ch_int & BIT(11)) || (lv_pl & BIT(4)))
        return;
    maf_int_ch = Add_r12_r13_Return_r4(maf_int_ch, maf_kgh >> 4);
    if (maf_int_ch > c_maf_int_ch_max)
        lv_ch |= BIT(5);
}
