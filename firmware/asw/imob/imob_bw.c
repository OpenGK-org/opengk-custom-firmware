/*
 * Immobilizer init: the learnt keys from the NVM block's three copies
 * (102H, 138H, 16EH: each byte by two of three, into the key table at
 * 0CA08H through the far pointer Read_DPP_Reg gives), the status word and
 * counters from their NVM copy when its checksum holds (else the
 * defaults), or a full reset when the NVM is empty or the session bit is
 * clear; then the keys to their working copies and the state's status
 * update.
 *
 * The assembly ended with a dispatch on the RAM state through the table
 * at 48F8H into arms (the security speed check, the status word updates)
 * that ended in its tail, which dropped its frame and popped R6-R9; that
 * kept imob_bw in assembly. Here the arms are near functions each ending
 * with the DTC update, called from a switch; the table still holds their
 * offsets (nothing jumps through it now), so this module stays where
 * imob_bw.a66 was in the layout. Callers read nothing afterwards
 * (tools/callers.py). Replaces imob_bw.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "nvm.h"

void Imob_Init(void) __asm__("IMOB_INIT");
void _near Imob_SecuritySpeedCheck(void) __asm__("IMOB_SECURITYSPEEDCHECK");
void _near Imob_BW_Update(void) __asm__("IMOB_BW_UPDATE");
void _near Imob_SetFmy(void) __asm__("IMOB_SETFMY");
void _near Imob_BW_Update_2(void) __asm__("IMOB_BW_UPDATE_2");
void Imob_DTC_update_comms(void) __asm__("IMOB_DTC_UPDATE_COMMS");
void SMARTRA_disable(void) __asm__("SMARTRA_DISABLE");
unsigned long Read_DPP_Reg(unsigned a __attribute__((c166_regparam("R4")))) __asm__("READ_DPP_REG");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define U8(n)  ZS_U8(n)
#define U16(n) ZS_U16(n)
#define FMY lv_fmy_imob
#define BW  imob_bw
#define SIG U8(imob_eeprom_block_sig)

void _near Imob_SecuritySpeedCheck(void)
{
    if (imob_data_ctl_vs_imob > c_vs_secu_1_imob && !TST(BW, 0) && imob_data_ctl_n_32_imob > c_n_secu_1_imob &&
        TST(BW, 1))
        _putbit(1, FMY, 12);
    else
        _putbit(0, FMY, 12);
    Imob_DTC_update_comms();
}

void _near Imob_BW_Update(void)
{
    _putbit(1, BW, 8);
    Imob_DTC_update_comms();
}

void _near Imob_SetFmy(void)
{
    _putbit(1, FMY, 14);
    Imob_DTC_update_comms();
}

void _near Imob_BW_Update_2(void)
{
    _putbit(0, BW, 8);
    U8(imob_ca2a) = 0;
    Imob_DTC_update_comms();
}

/* the immobilizer data back to its unlearnt state */
static void reset(void)
{
    _putbit(0, FMY, 4);
    imob_data_ram_state_imob = 2;
    SIG = 0x39;
    imob_data_ram_ctr_key_fast_imob = 0;
    SMARTRA_disable();
    _putbit(0, BW, 9);
    imob_data_ram_ctr_sdr_1_imob = 0;
    U16(imob_data_ram_ctr_sdr_2_imob) = 0;
    U16(imob_data_ram_ctr_sdr_3_imob) = 0;
    U16(imob_data_ram_ctr_sdr_4_imob) = 0;
    U8(q_imob_seed_material) = 0;
    U8(imob_sdr_b0) = 0;
    U8(imob_sdr_b1) = 0;
    U8(imob_sdr_b2) = 0;
    U8(imob_sdr_b3) = 0;
    U8(imob_sdr_b4) = 0;
    U8(q_imob_resp_key) = 0;
    U8(imob_ca25) = 0;
    U8(imob_ca26) = 0;
    U16(imob_sdr_b5) = 0;
    U8(imob_sdr_ctr) = 5;
    U8(imob_ca2a) = 0;
    imob_data_ram_ctr_lih_imob = 0;
    U8(ctr_dflt_imob_1) = 0;
    U8(ctr_imob_nvm_1) = 0;
    U8(key_nr_learn_dflt_imob) = 0;
    imob_data_ctl_key_nr_learn_imob = 0;
    U8(ctr_dflt_imob_2) = 0;
    U8(ctr_imob_nvm_2) = 0;
    U8(imob_auth_state) = 0;
    U16(smartra_lcg_seed) = 0xA69A;
    U16(smartra_lcg_const) = 0xC359;
    _putbit(0, BW, 0);
    _putbit(0, BW, 1);
    _putbit(0, BW, 2);
    _putbit(0, BW, 3);
    _putbit(0, BW, 4);
    _putbit(0, FMY, 9);
    U8(diag_ca3c) = 0;
    _putbit(0, BW, 11);
}

/* the NVM copy of the status word and counters (checksum over 8 bytes at
   0E7E2H, page 3), or the defaults */
static void restore(void)
{
    if (xor_routine(0x27E2, 3, 8) == U16(cks_imob_nvm) && U16(cks_imob_nvm) != 0) {
        imob_bw = U16(bw_imob_nvm);
        if (U8(key_nr_learn_dflt_imob) > imob_data_ctl_key_nr_learn_imob)
            imob_data_ctl_key_nr_learn_imob = U8(key_nr_learn_dflt_imob);
        if (U8(ctr_dflt_imob_1) > U8(ctr_imob_nvm_1))
            U8(ctr_imob_nvm_1) = U8(ctr_dflt_imob_1);
        if (U8(ctr_dflt_imob_2) > U8(ctr_imob_nvm_2))
            U8(ctr_imob_nvm_2) = U8(ctr_dflt_imob_2);
        if (!TST(BW, 1) && !TST(BW, 2))
            _putbit(1, BW, 9);
    } else {
        imob_bw = U16(bw_imob_dflt);
        _putbit(0, BW, 0);
        _putbit(0, BW, 1);
        _putbit(0, BW, 2);
        _putbit(0, BW, 4);
        _putbit(0, FMY, 9);
        _putbit(0, BW, 3);
        _putbit(0, BW, 8);
        imob_data_ctl_n_32_imob = 0;
        imob_data_ctl_vs_imob = 0;
        imob_data_ctl_key_nr_learn_imob = U8(key_nr_learn_dflt_imob);
        U8(ctr_imob_nvm_1) = U8(ctr_dflt_imob_1);
        U8(ctr_imob_nvm_2) = U8(ctr_dflt_imob_2);
    }
    if (SIG == 0xAC) {
        _putbit(1, lv_conf_mis, 8);
        _putbit(1, bl_mode_status_flags, 4);
    }
}

void Imob_Init(void)
{
    unsigned long tab;
    unsigned char i, any = 0, bad = 0;

    _putbit(0, FMY, 2);
    _putbit(0, FMY, 1);
    U8(diag_c283) = 0;
    U8(imob_new_key0) = 0;
    U8(imob_new_key1) = 0;
    U8(imob_new_key2) = 0;
    U8(imob_new_key3) = 0;
    _putbit(0, FMY, 0);
    U8(t_ign_dly_imob) = c_ign_dly_imob;
    _putbit(0, FMY, 14);
    if (!TST(state_out_req, 10))
        U16(imob_f9de) = 0;         /* imob_pwm_base * 0, high word */
    _putbit(0, FMY, 8);
    key_state_imob = 0;
    U8(smartra_proto_step) = 1;
    U16(lv_imob_init_done) = 1;
    tab = Read_DPP_Reg(0xCA08);
    /* anything learnt in the first two copies */
    for (i = 0; i < 0x35; i++)
        if (NVM_U8(0x102 + i) != 0xFF)
            any = 1;
    for (i = 0; i < 0x35; i++)
        if (NVM_U8(0x138 + i) != 0xFF)
            any = 1;
    if (any != 1 || !TST(can_fd58, 0)) {
        reset();
    } else {
        /* each byte by two of the three copies, until three disagree */
        for (i = 0; i < 0x35; i++) {
            unsigned char a, b, c;
            unsigned char _far *t = (unsigned char _far *)_mkfp((unsigned)tab + i, (unsigned)(tab >> 16));

            if (bad >= 3)
                continue;
            bad = 0;
            a = NVM_U8(0x102 + i);
            b = NVM_U8(0x138 + i);
            c = NVM_U8(0x16E + i);
            if (a == b) {
                *t = a;
            } else {
                bad = 1;
                _putbit(1, FMY, 4);
            }
            if (b == c) {
                *t = b;
            } else {
                bad++;
                _putbit(1, FMY, 4);
            }
            if (c == a) {
                *t = a;
            } else {
                bad++;
                _putbit(1, FMY, 4);
            }
        }
        if (bad == 3 || (SIG != 0x39 && SIG != 0xAC)) {
            imob_data_ram_state_imob = 0;
            _putbit(1, BW, 8);
            _putbit(1, lv_conf_mis, 8);
            _putbit(1, bl_mode_status_flags, 4);
            _putbit(1, FMY, 4);
        } else {
            restore();
        }
    }
    if (!TST(lv_conf_mis, 8)) {
        Imob_BW_Update_2();
        return;
    }
    /* the learnt keys to their working copies */
    U16(key_imob_1) = U16(imob_key_table);
    U16(imob_ca50) = U16(imob_key_tab_c);
    U16(key_imob_2) = U16(imob_ca10);
    U16(imob_ca54) = U16(imob_ca12);
    U16(key_imob_3) = U16(imob_ca14);
    U16(imob_ca58) = U16(imob_ca16);
    U16(key_imob_4) = U16(imob_ca18);
    U16(imob_ca5c) = U16(imob_ca1a);
    U16(req_imob_a) = 1;
    U16(req_imob_b) = 1;
    U16(req_imob_c) = 1;
    switch (imob_data_ram_state_imob) {
    case 1: Imob_SecuritySpeedCheck(); break;
    case 0: case 2: case 3: case 4: Imob_BW_Update(); break;
    default: Imob_SetFmy(); break;
    }
}
