/*
 * Ambient temperature model tam (from the intake air when the car moves
 * long enough, never above the intake or coolant temperature at start,
 * 11h-B8h), its NVM byte at 643H, the exhaust temperature correction
 * reset and the full-load injection add. Replaces tam.a66.
 * Calc_TAM_Min_DiagCP_9958 is a pointer-table target; callers read no
 * registers afterwards (RH4 only by the AND/MOVBZ false find,
 * tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"

void Set_tam_874(void) __asm__("SET_TAM_874");
void Acq_TAM(void) __asm__("ACQ_TAM");
void Acq_TAM_2(void) __asm__("ACQ_TAM_2");
void Calc_TAM_Min_DiagCP_9958(void) __asm__("CALC_TAM_MIN_DIAGCP_9958");
void Restore_TAM_NVM(void) __asm__("RESTORE_TAM_NVM");
void NVM_Save_s643(void) __asm__("NVM_SAVE_S643");
void Calc_tam_min_diagcp(void) __asm__("CALC_TAM_MIN_DIAGCP");
void Calc_TEG_Cor(void) __asm__("CALC_TEG_COR");
void Calc_TI_FL(void) __asm__("CALC_TI_FL");

#define TST(w, n) (((w) & (1U << (n))) != 0)

void Set_tam_874(void)
{
    tam = 0x5B;
}

void Acq_TAM(void)
{
    t_tam1 = 0;
    t_tam2 = 0;
    if (tia < tam)
        tam = tia;
    if (tco < tam)
        tam = tco;
}

/* t_tam1 counts driving calls, t_tam2 standing ones; after c_t_tam1 of
   driving (not interrupted by c_t_tam2 standing) tam takes the intake
   temperature less c_tam_ofs */
void Acq_TAM_2(void)
{
    if (!TST(can_fd58, 9))
        return;
    if (tam >= tia) {
        tam = tia;
        t_tam1 = 0;
        t_tam2 = 0;
    } else if (TST(lv_cdn_diag_maf_dif_ch_int, 11) || TST(lv_pl, 4)) {
        t_tam1 = 0;
        t_tam2 = 0;
    } else if (vs > c_vs_tam_min) {
        if (t_tam1 < c_t_tam1)
            t_tam1++;
        if (t_tam2 >= c_t_tam2) {
            t_tam1 = 0;
        } else if (t_tam1 >= c_t_tam1) {
            tam = (unsigned char)sub_r12_13_ret_r4(tia, c_tam_ofs);
            t_tam1 = 0;
        }
        t_tam2 = 0;
    } else if (t_tam2 < c_t_tam2) {
        t_tam2++;
    }
    if (tam < 0x11)
        tam = 0x11;
    else if (tam > 0xB8)
        tam = 0xB8;
}

void Calc_TAM_Min_DiagCP_9958(void)
{
    ZS_U8(diag_c265) = tam;
    Acq_TAM_2();
    if (TST(lv_err_pres_mwss, 10)) {
        if (tam < tam_min_diagcp)
            tam_min_diagcp = tam;
    } else if (tam != ZS_U8(diag_c265)) {
        _putbit(1, lv_err_pres_mwss, 11);
    }
}

void Restore_TAM_NVM(void)
{
    if (TST(lv_pl, 12) || TST(can_fd58, 2))
        Set_tam_874();
    else
        tam = NVM_U8(0x643);
}

void NVM_Save_s643(void)
{
    nvm_write(0x643, 0xF384, 1);
}

void Calc_tam_min_diagcp(void)
{
    Acq_TAM();
    tam_min_diagcp = 0;
}

void Calc_TEG_Cor(void)
{
    if (TST(lv_cdn_diag_maf_dif_ch_int, 11) || TST(lv_pl, 4))
        return;
    add_teg_cor = 0;
    fac_teg_min_cor = 0x10;
    fac_teg_cat_down_min_cor = 0x10;
    nr_pat_scc_teg_1 = nr_pat;
    eff_iga_av_cbk_1 = eff_iga_av;
    teg_inci_1_bf_lv_teg_min_thd = (teg_inci_1_bf_lv_teg_min_thd & 0xFFFE) | TST(lv_maf_puls, 13);
    teg_inci_1_bf_lv_teg_min_thd = (teg_inci_1_bf_lv_teg_min_thd & 0xFFFD) | TST(lv_maf_puls, 14) << 1;
}

void Calc_TI_FL(void)
{
    if (!TST(lv_err_tps_det, 2)) {
        ti_fl = 0;
        return;
    }
    Get_IP_Word_Y_Axis(CAL_AT(sstm_n_2_3), n_C93C);
    Get_IP_Word_X_Axis(CAL_AT(ldp_amp_ip_ti_fl), amp);
    ti_fl = (unsigned)Get_IP_Byte_3D_Table(CAL_AT(ip_ti_fl__n__amp)) << 4;
}
