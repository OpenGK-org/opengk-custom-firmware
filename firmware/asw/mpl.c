/*
 * The ignition dwell base times and the multi-pulse ignition enable.
 * Replaces mpl.a66. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_TD_Dwell_Base(void) __asm__("CALC_TD_DWELL_BASE");
void Calc_TD_Dwell_Base_2(void) __asm__("CALC_TD_DWELL_BASE_2");
void Lookup_Dc20c_Tco(void) __asm__("LOOKUP_DC20C_TCO");
void Calc_MPL_IGA_ACT(void) __asm__("CALC_MPL_IGA_ACT");

#define BIT(n) (1U << (n))
#define nr_mpl_is ZS_U8(lv_tco_c20c)
#define nr_mpl_st ZS_U8(lv_tco_c20b)

#define IP_TD_BAS  IP3D(0x450C)     /* over vb, n_32 */
#define IP_TD_MPL  IP2D(0x4518)     /* over vb */

/* a dwell time in timer ticks: t * 6000H >> 15, bits 0-15 (the assembly
   saturated above 15553H, which a word never is) */
static unsigned td(unsigned t)
{
    return (unsigned)((unsigned long)t * 0x6000 >> 15);
}

void Calc_TD_Dwell_Base(void)
{
    td_bas = td(c_td_ini);
    td_wdt_fac = c_td_wdt_fac_ini;
}

/* the dwell time for the battery voltage and speed plus the calibrated
   offset (saturated); the watchdog factor 1.0 above c_vb_wdt_max */
void Calc_TD_Dwell_Base_2(void)
{
    td_bas = td(Sat_Add_S16_v2(Get_IP_Word_3D_Table_DWord_XByte_YByte(IP_TD_BAS, vb, n_32), c_td_as));
    td_wdt_fac = vb > c_vb_wdt_max ? 0x8000 : c_td_wdt_fac_max;
}

/* the number of pulses at idle and at start for the coolant temperature */
void Lookup_Dc20c_Tco(void)
{
    Get_IP_Byte_Y_Axis(CAL_AT(ldpm_tco_8), tco);
    nr_mpl_is = Get_IP_Byte_2D_Table(CAL_AT(ip_nr_mpl_is__tco));
    nr_mpl_st = Get_IP_Byte_2D_Table(CAL_AT(ip_nr_mpl_st__tco));
}

/* Multi-pulse ignition with the engine cold (below c_tco_max_mpl): at start
   or during the diagnosis (lv_pl bit 4, lv_cdn bit 11) with a cold start
   and a low battery voltage, or at idle (lv_cdn bit 14) below
   c_n_max_ign_mpl; then the dwell times and the number of pulses */
void Calc_MPL_IGA_ACT(void)
{
    if (tco >= c_tco_max_mpl ||
        !((((lv_pl & BIT(4)) || (lv_cdn_diag_maf_dif_ch_int & BIT(11))) && tco_st < c_tco_max_mpl &&
           vb < c_vb_max_mpl) ||
          ((lv_cdn_diag_maf_dif_ch_int & BIT(14)) && n_32 < c_n_max_ign_mpl))) {
        mpl_iga_act = 0;
        return;
    }
    mpl_iga_act = 1;
    td_mpl_bas = td(Get_IP_Word_2D_Table_DWord_YByte(IP_TD_MPL, vb));
    td_mpl_dly_bas = td(c_td_t_mpl);
    ign_mpl_crk_max = c_ign_mpl_crk_max;
    ign_mpl_nr = (lv_cdn_diag_maf_dif_ch_int & BIT(14)) ? nr_mpl_is : nr_mpl_st;
}
