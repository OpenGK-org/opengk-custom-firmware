/*
 * The OBD freeze frame and the DTC fault slots: the readiness reset (the
 * drive-cycle counter, the fault tables, the freeze frame, the grouped
 * DTCs' 8-byte entries in the lists at 0D69AH/0D6BAH/0D6DAH (groups 0-3)
 * and 0D6FAH (groups 4-5), each record's first three bytes at 0D0DAH +
 * 14 id); a fault slot's clear; the freeze frame's clear (group 1, 36
 * bytes at 0D676H, obd_sf bits 4/6) and its capture (group 2: once per
 * stored fault, the TCU's frame for id 58H); the drive cycle's start
 * (group 3); a DTC's group from the table at 5AF2H (0FFH when the
 * descriptor at 522EH + 22 id has neither bit 5 nor 6, or none matches).
 *
 * All far. Callers read nothing afterwards beyond R6-R9; the C callers of
 * Get_DTC_StatusBits declare an unsigned char result (tools/callers.py).
 * Replaces comm_readiness.a66.
 */
#include "tables.h"
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "asw/asw.h"
#include "asw/comm/comm.h"
#include "bits.h"

void OBD_Readiness_Grp1(void) __asm__("OBD_READINESS_GRP1");

#define DESC0(id) (((const unsigned char *)dtc_desc__near)[22U * (unsigned char)(id)])
#define GROUP ((const unsigned char *)obd_grp_dtc_ids__near)
#define REC(id) ((unsigned char *)dtc_table__addr + 14U * (id))
#define LIST_A ((unsigned char *)obd_grp_list_0__addr)
#define LIST_B ((unsigned char *)obd_grp_list_1__addr)
#define LIST_C ((unsigned char *)obd_grp_list_2__addr)
#define LIST_D ((unsigned char *)obd_grp_list_3__addr)
#define FF ((unsigned char *)obd_ff_rpm__addr)          /* 36 bytes */

static void zero(unsigned char *p, unsigned n)
{
    while (n--)
        *p++ = 0;
}

void Reset_OBD_Readiness_Group(void)
{
    unsigned i;

    Calc_Ready_DC_Ctr();
    Init_Fault_Table_2();
    Init_Fault_Table_1();
    OBD_Readiness_Grp1();
    zero(LIST_A, 0x20);
    zero(LIST_B, 0x20);
    zero(LIST_C, 0x20);
    zero(LIST_D, 0x10);
    for (i = 0; i < 0x66; i++)
        zero(REC(i), 3);
}

void Clear_Rdy_Entry(unsigned char *e)
{
    e[0] = 0;
    e[1] = 0;
    e[2] = 0;
    e[3] = 0;
    e[4] = 0;
    e[6] = 0;
}

void Clear_Fault_Slot(unsigned id)
{
    unsigned char k;

    id = (unsigned char)id;
    REC(id)[0] &= 0x73;
    REC(id)[2] = 0;
    if (id == ZS_U8(obd_ff_mon_id))
        OBD_Readiness_Grp1();
    if (!(DESC0(id) & 0x60))
        return;
    k = Get_DTC_StatusBits(id);
    if (k < 4) {
        Clear_Rdy_Entry(LIST_A + 8U * k);
        Clear_Rdy_Entry(LIST_B + 8U * k);
        Clear_Rdy_Entry(LIST_C + 8U * k);
    } else if ((unsigned char)(k - 4) < 2) {
        Clear_Rdy_Entry(LIST_D + 8U * (unsigned char)(k - 4));
    }
}

void OBD_Readiness_Grp1(void)
{
    zero(FF, 0x24);
    _putbit(0, obd_sf, 4);
    _putbit(0, obd_sf, 6);
}

unsigned char Get_DTC_StatusBits(unsigned id)
{
    unsigned char i;

    if (!(DESC0(id) & 0x60))
        return 0xFF;
    for (i = 0; i != 0xFF; i++)
        if (GROUP[i] == (unsigned char)id)
            break;
    return i;
}

/* the upstream sensor's state for the frame: inhibited, or cold, or its
   voltage outside the diagnosis' band */
static unsigned char lam_ready(void)
{
    if (TST(lv_inh_int_puc_1, 1))
        return 1;
    if (TST(lv_lam_lim_1_err, 11) && teg_dyn < c_temp_min_ls_up)
        return 1;
    if (TST(lv_lam_lim_1_err, 6) &&
        (lam_bank_1_ls_up_vls_up < c_vls_afr_min_diag || lam_bank_1_ls_up_vls_up >= c_vls_afl_max_diag))
        return 1;
    return 0;
}

void OBD_Readiness_Grp2(unsigned id)
{
    unsigned char ctl, sat_lo, sat_hi;
    unsigned long q;

    id = (unsigned char)id;
    if (TST(obd_sf, 6))
        return;
    if (!(DESC0(id) & 0x60) && TST(obd_sf, 4))
        return;
    if (id == 0x58) {
        ZS_U8(obd_ff_src) = ZS_U8(can_tcu_obd_status);
        _putbit((ZS_U8(can_tcu_obd_status) & 0x10) != 0, obd_sf, 6);
    } else {
        ZS_U8(obd_ff_src) = 1;
        _putbit((DESC0(id) & 0x60) != 0, obd_sf, 6);
    }
    ZS_U8(obd_ff_lam_ready) = lam_ready();
    ZS_U16(obd_ff_rpm) = n_eng;
    ZS_U8(obd_ff_misc) = 0;
    ctl = ZS_U8(obd_ff_ctl);
    sat_lo = (ctl & 0x40) && (ctl & 6);                  /* the frame's maf at 0 */
    sat_hi = !sat_lo && (ctl & 0x40) && (ctl & 1);       /* at its maximum */
    if (sat_lo)
        ZS_U8(obd_ff_load) = 0;
    else if (sat_hi)
        ZS_U8(obd_ff_load) = 0xFF;
    else
        ZS_U8(obd_ff_load) = Div_Ratio_U8_Sat(maf_mes, (unsigned)c_maf_max << 8);
    if (sat_lo) {
        ZS_U16(obd_ff_maf_ratio) = 0;
    } else if (sat_hi) {
        ZS_U16(obd_ff_maf_ratio) = 0xFFFF;
    } else {
        q = Div_U32_U16_Round32((unsigned long)maf_word << 8, maf_max_cor);
        ZS_U16(obd_ff_maf_ratio) = Sel_Ovf_U16((unsigned)q, (unsigned)(q >> 16));
    }
    ZS_U16(obd_ff_maf) = maf_kgh_mes;
    ZS_U16(obd_ff_tast) = t_ast_obd;
    ZS_U8(obd_ff_purge_vol) = diagcp_vol;
    ZS_U16(obd_ff_amp) = amp;
    ZS_U8(obd_ff_vbat) = vb;
    ZS_U16(obd_ff_tps) = tps_av;
    ZS_U8(obd_ff_tam) = tam;
    ZS_U16(obd_ff_lamb_sp) = lamb_sp;
    ZS_U8(obd_ff_tco) = tco_mes;
    ZS_S16(obd_ff_ti_lam) = lam_bank_1_lam_up_ti_lam;
    ZS_U8(obd_ff_vs) = vs;
    ZS_U16(obd_ff_lam_carrier) = lam_bank_1_lam_up_lam_up_carrier;
    ZS_S16(obd_ff_lam_ad) = lam_bank_1_lam_up_ti_ad_fac_mmv;
    ZS_U8(obd_ff_iga) = ZS_U8(iga_av_1_inv);
    ZS_U8(obd_ff_tia) = tia_mes;
    ZS_U8(obd_ff_tps_raw) = tps_mes;
    ZS_U8(obd_ff_mon_id) = id;
    _putbit(1, obd_sf, 4);
}

void OBD_Readiness_Grp3(void)
{
    if (TST(obd_sf, 13))
        return;
    _putbit(1, obd_sf, 13);
    if (ready_dc_ctr != 0xFF)
        ready_dc_ctr++;
    obd_sf &= 0xFFFC;
    ZS_U8(obd_win_n_32_unt) = 0;
    ZS_U8(obd_win_lm_unt) = 0;
    ZS_U8(obd_win_n_32_ob) = 0;
    ZS_U8(obd_win_lm_ob) = 0;
}
