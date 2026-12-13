/*
 * Ambient temperature model tam (from the intake air when the car moves
 * long enough, never above the intake or coolant temperature at start,
 * 11h-B8h), its NVM byte at 643H, the exhaust temperature correction
 * reset and the full-load injection add. Replaces tam.a66.
 * TAM_Update_Task is a pointer-table target; callers read no
 * registers afterwards (RH4 only by the AND/MOVBZ false find,
 * tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"
#include "asw/asw.h"
#include "bits.h"

void Set_tam(void) __asm__("SET_TAM");
void Acq_TAM(void) __asm__("ACQ_TAM");
void Acq_TAM_2(void) __asm__("ACQ_TAM_2");
void TAM_Update_Task(void) __asm__("TAM_UPDATE_TASK");

void Set_tam(void)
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
    if (!FLAG(lv_igk))
        return;
    if (tam >= tia) {
        tam = tia;
        t_tam1 = 0;
        t_tam2 = 0;
    } else if (FLAG(lv_es) || FLAG(lv_st)) {
        t_tam1 = 0;
        t_tam2 = 0;
    } else if (vs > c_vs_tam_min) {
        if (t_tam1 < c_t_tam1)
            t_tam1++;
        if (t_tam2 >= c_t_tam2) {
            t_tam1 = 0;
        } else if (t_tam1 >= c_t_tam1) {
            tam = (unsigned char)Sat_Sub_U8(tia, c_tam_ofs);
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

void TAM_Update_Task(void)
{
    ZS_U8(tam_prev) = tam;
    Acq_TAM_2();
    if (TST(lv_err_pres_mwss, 10)) {
        if (tam < tam_min_diagcp)
            tam_min_diagcp = tam;
    } else if (tam != ZS_U8(tam_prev)) {
        _putbit(1, lv_err_pres_mwss, 11);
    }
}

void Restore_TAM_NVM(void)
{
    if (FLAG(lv_vb_off_act) || TST(lv_ecu_stat, 2))
        Set_tam();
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
    if (FLAG(lv_es) || FLAG(lv_st))
        return;
    add_teg_cor = 0;
    fac_teg_min_cor = 0x10;
    fac_teg_cat_down_min_cor = 0x10;
    nr_pat_scc_teg_1 = nr_pat;
    eff_iga_av_cbk_1 = eff_iga_av;
    teg_inci_1_bf_lv_teg_min_thd = (teg_inci_1_bf_lv_teg_min_thd & 0xFFFE) | FLAG(lv_teg_min_thd);
    teg_inci_1_bf_lv_teg_min_thd = (teg_inci_1_bf_lv_teg_min_thd & 0xFFFD) | FLAG(lv_teg_cat_down_min_thd) << 1;
}

void Calc_TI_FL(void)
{
    if (!FLAG(lv_fl)) {
        ti_fl = 0;
        return;
    }
    Get_IP_Word_Y_Axis(CAL_AT(sstm_n_2_3), n_eng);
    Get_IP_Word_X_Axis(CAL_AT(ldp_amp_ip_ti_fl), amp);
    ti_fl = (unsigned)Get_IP_Byte_3D_Table(CAL_AT(ip_ti_fl__n__amp)) << 4;
}
