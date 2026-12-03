/*
 * The fault memory: the stored DTCs' ids in two lists (0C3DBH, and
 * 0C441H in another order), fmy_f_anz/fmy_s_f_anz entries, each DTC's
 * 14-byte entry at 0D0D0H + 14 id (+0AH its status, +3 the warm-up
 * cycles left); deleting an entry (Find_Fmy_Slot, the warm-up count), the
 * MIL configuration, the freeze frame's scaled signals, and the NVM copy
 * (block offset 210H: the count, the ids, the entries from 22FH, the
 * checksum at 3D8H). Find_Fmy_Slot deletes the slot the code is in, or,
 * when the code isn't stored, the slot in R8's low byte as its caller
 * arrives with it (compiler issue 41). Replaces fmy.a66. Callers read no
 * registers afterwards beyond R6-R9 (tools/callers.py; the RH1 after
 * DTC_Capture_FreezeFrame is BL_Set_ExecMagic_NVM's false find).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"

void Calc_Fmy_Count(void) __asm__("CALC_FMY_COUNT");
void Find_Fmy_Slot(unsigned code, unsigned char slot __attribute__((c166_regparam("R8"))))
    __asm__("FIND_FMY_SLOT");
void Set_Conf_MIL_FMY(void) __asm__("SET_CONF_MIL_FMY");
void NVM_Restore_s210(void) __asm__("NVM_RESTORE_S210");
void NVM_Save_s210(void) __asm__("NVM_SAVE_S210");
void DTC_Capture_FreezeFrame(void) __asm__("DTC_CAPTURE_FREEZEFRAME");

void Clear_Fault_Slot(unsigned id) __asm__("CLEAR_FAULT_SLOT");
void Delay_Loop_da664(unsigned char *buf, unsigned n, unsigned from) __asm__("DELAY_LOOP_DA664");
void OBD_Readiness_Grp4(void) __asm__("OBD_READINESS_GRP4");
unsigned Read_FreezeFrame_1(unsigned i) __asm__("READ_FREEZEFRAME_1");
unsigned Read_FreezeFrame_2(unsigned i) __asm__("READ_FREEZEFRAME_2");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define FF ((unsigned char *)0xC3DBU)
#define SFF ((unsigned char *)0xC441U)
#define ENTRY(id) ((unsigned char *)0xD0D0U + 14U * (id))
#define MAX_F 0x1E
#define CNT ZS_U8(tmp32_lo)

/* delete the entry e of list slot i: cleared, out of both lists */
static void delete_slot(unsigned char i, unsigned char *e)
{
    unsigned char k, j;

    for (k = 0; k < 14; k++)
        e[k] = 0;
    for (j = 0; ENTRY(SFF[j]) != e; j++)
        ;
    Delay_Loop_da664(FF, fmy_f_anz, i);
    fmy_f_anz--;
    Delay_Loop_da664(SFF, fmy_s_f_anz, j);
    fmy_s_f_anz--;
}

/* a warm-up cycle: the entries healed and counted down to 0 go */
void Calc_Fmy_Count(void)
{
    unsigned char i = 0;

    if (TST(lv_pl, 11) && fmy_f_anz > 0) {
        while (i < fmy_f_anz) {
            unsigned char *e = ENTRY(FF[i]);

            if (!(e[0] & 0x40) && (e[0x0A] & 0x20) && !(e[0x0A] & 0x10)
                && (!(e[0x0A] & 0x08) || ((const unsigned char *)0x522EU)[22U * FF[i]] == 0
                    || !TST(lv_conf_mis, 4))) {
                if (--e[3] == 0) {
                    Clear_Fault_Slot(FF[i]);
                    delete_slot(i, e);
                    continue;
                }
            }
            i++;
        }
    }
    OBD_Readiness_Grp4();
}

void Find_Fmy_Slot(unsigned code, unsigned char slot __attribute__((c166_regparam("R8"))))
{
    unsigned char i;

    for (i = 0; i < fmy_f_anz; i++) {
        if (FF[i] == (unsigned char)code) {
            slot = i;
            break;
        }
    }
    delete_slot(slot, ENTRY(FF[slot]));
}

void Set_Conf_MIL_FMY(void)
{
    _putbit(1, lv_conf_mis, 6);
    switch (c_conf_mil_fmy) {
    case 0:
        _putbit(0, lv_conf_mis, 6);
        ZS_U8(conf_mil_fmy_sam) = 0;
        break;
    case 2:
        _putbit(1, lv_conf_mis, 7);
        _putbit(1, lv_conf_mis, 4);
        ZS_U8(conf_mil_fmy_sam) = 2;
        break;
    case 3:
        _putbit(1, lv_conf_mis, 4);
        ZS_U8(conf_mil_fmy_sam) = 3;
        break;
    case 4:
        _putbit(1, lv_conf_mis, 4);
        _putbit(1, lv_conf_mis, 5);
        ZS_U8(conf_mil_fmy_sam) = 4;
        break;
    default:
        ZS_U8(conf_mil_fmy_sam) = 1;
        break;
    }
}

void NVM_Restore_s210(void)
{
    unsigned k;

    if (TST(can_fd58, 2) || nvm_sum(0x210, 0x1C8) != NVM_U16(0x3D8)) {
        ZS_U16(kwp_d664) = trt_word;            /* none (or a bad) copy */
        return;
    }
    fmy_f_anz = NVM_U8(0x210) > MAX_F ? MAX_F : NVM_U8(0x210);
    fmy_s_f_anz = fmy_f_anz;
    ZS_U16(kwp_d664) = NVM_U16(0x3D4);
    for (k = 0; k < fmy_f_anz; k++) {
        unsigned char *e;
        unsigned char b;

        FF[k] = NVM_U8(0x211 + k);
        SFF[k] = NVM_U8(0x211 + k);
        e = ENTRY(FF[k]);
        for (b = 0; b < 14; b++)
            e[b] = NVM_U8(0x22F + 14 * k + b);
        if (e[0] & 0x40) {                      /* its error bit */
            unsigned char id = FF[k];

            ((volatile unsigned *)0xFD7AU)[id >> 4] |= 1U << (id & 15);
        }
    }
}

void NVM_Save_s210(void)
{
    unsigned char i;

    CNT = fmy_f_anz > MAX_F ? MAX_F : fmy_f_anz;
    nvm_write(0x210, tmp32_lo__addr, 1);
    nvm_write(0x211, 0xC3DB, CNT);
    nvm_write(0x3D4, kwp_d664__addr, 2);
    for (i = 0; i < CNT; i++)
        nvm_write(0x22F + 14U * i, (unsigned)ENTRY(FF[i]), 14);
    nvm_write(0x3D6, 0xF852, 2);
    ZS_U16(tmp32_lo) = nvm_sum(0x210, 0x1C8);
    nvm_write(0x3D8, tmp32_lo__addr, 2);
}

/* a word's top byte, FFh when it reaches 7FFFh (>> 7) */
static unsigned char sig7(unsigned x)
{
    return x > 0x7FFE ? 0xFF : (unsigned char)(x >> 7);
}

void DTC_Capture_FreezeFrame(void)
{
    unsigned char i;

    ZS_U8(amp_hb) = ZS_U8(diag_cc8b);
    ZS_U8(cp_vsdiag_hb) = ZS_U8(diag_f7c3);
    ZS_U8(teg_dyn_hb) = ZS_U16(teg_dyn) >> 7;
    ZS_U8(cppwm_hb) = ZS_U16(cppwm) >> 7;
    ZS_U8(tco_sub_dif_diag_hb) = ZS_U8(diag_f781);
    ZS_U8(isapwm_isa_hb) = ZS_U8(diag_cab1);
    ZS_U8(opg_av_isa_hb) = ZS_U8(diag_cab3);
    ZS_U8(ivvtpwm_in_1_hb) = ZS_U8(diag_cbaf);
    for (i = 0; i <= 3; i++) {                  /* the ignition durations */
        unsigned d = W(0xFA1AU + 2U * i);
        unsigned v = d > 0xBFFF ? 0xFFFF : (unsigned)((unsigned long)d * 0xAAAAU >> 15);

        B(0xF504U + i) = v >> 8;
    }
    ZS_U8(maf_kgh_diag_4) = sig7(ZS_U16(maf_kgh));
    ZS_U8(maf_kgh_mes_4) = sig7(ZS_U16(maf_kgh_mes));
    ZS_U8(v_dtp_mes_hb) = ZS_U16(v_dtp_mes) >> 2;
    ZS_U8(v_dtp_dif_diag_lb) = Sat_HiByte_ff(ZS_U16(v_dtp_dif_diag));
    ZS_U8(diagcp_mdl_estim_hb) = ZS_U16(diagcp_mdl_estim) >> 8;
    ZS_U8(dtp_mv_hb) = ZS_U16(dtp_mv) >> 8;
    ZS_U8(lam_mv_1_hb) = ZS_U16(lam_bank_1_lam_up_lam_mv) >> 8;
    ZS_U8(ti_lam_1_hb) = ZS_U16(lam_bank_1_lam_up_ti_lam) >> 8;
    ZS_U8(vls_mmv_min_1_hb) = ZS_U8(diag_c7c5);
    ZS_U8(r_up_ls_1_hb) = ZS_U8(diag_c813);
    ZS_U8(r_up_ls_1_lb) = ZS_U8(lam_bank_1_ls_cur_struct_r_up_ls);
    ZS_U8(r_down_ls_1_hb) = ZS_U8(diag_c835);
    ZS_U8(r_down_ls_1_lb) = ZS_U8(lam_bank_1_ls_cur_struct_r_down_ls);
    ZS_U8(t_sum_min_fsd_1_hb) = ZS_U8(diag_c90d);
    ZS_U8(t_sum_max_fsd_1_hb) = ZS_U8(diag_c90b);
    for (i = 0; i < 5; i++) {                   /* the stored faults' frames */
        if (i >= fmy_f_anz) {
            W(0xF884U + 2U * i) = 0;
            W(0xD668U + 2U * i) = 0;
        } else {
            W(0xF884U + 2U * i) = Read_FreezeFrame_1(i);
            if (B(0xD0DDU + 14U * FF[i]) & 0x0F)
                W(0xD668U + 2U * i) = Read_FreezeFrame_2(i);
            else
                W(0xD668U + 2U * i) = 0;
        }
    }
}
