/*
 * The evaporative leak diagnosis' in-use counters (14 bytes at 0C3A2H,
 * ctr_evap_t_is .. ctr_evap_intr_14, each counting to FFh): counted per
 * idle phase by what stopped or allowed the diagnosis, kept in the NVM
 * block at 200H..20DH (sum at 20EH) across drives. Replaces evap_s200.a66.
 * The save writes its sum from a word on the user stack, which the
 * elevated write only records (bl_exec_src_ptr); where the C keeps it may
 * differ (compiler issue 36). Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"

void Restore_Evap_Ctrs(void) __asm__("RESTORE_EVAP_CTRS");
void NVM_Save_s200(void) __asm__("NVM_SAVE_S200");
void DiagCP_Evap_Counters(void) __asm__("DIAGCP_EVAP_COUNTERS");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define nok lv_diagcp_cdn_nok
#define NCTR 14
#define CTR ((unsigned char *)ctr_evap_t_is__addr)
enum { T_IS, T_DLY_3, DTP_DIAG, DIAGCP_START, INTR_DIAGCP, TCO, T_AST, T_PL, INTR_6, INTR_7, INTR_8,
       INTR_10, INTR_11, INTR_14 };

static void count(unsigned i)
{
    if (CTR[i] < 0xFF)
        CTR[i]++;
}

void Restore_Evap_Ctrs(void)
{
    unsigned i;

    if (!TST(can_fd58, 2) && nvm_sum(0x200, NCTR) == NVM_U16(0x20E) && lc_ctr_evap_rst == 0) {
        for (i = 0; i < NCTR; i++)
            CTR[i] = NVM_U8(0x200 + i);
    } else {
        for (i = NCTR; i-- != 0;)
            CTR[i] = 0;
    }
}

void NVM_Save_s200(void)
{
    volatile unsigned sum;
    unsigned i;

    for (i = 0; i < NCTR; i++)
        nvm_write(0x200 + i, (unsigned)&CTR[i], 1);
    sum = nvm_sum(0x200, NCTR);
    nvm_write(0x20E, (unsigned)&sum, 2);
}

void DiagCP_Evap_Counters(void)
{
    if (!TST(obd_sf, 13))
        goto done;
    if (t_is < ZS_U16(lv_cp_d030))
        _putbit(state_diagcp == 0x0B, nok, 11);
    if (state_diagcp == 0x0D || t_is <= c_t_is_rbm || tam <= c_tam_min_evap_rbm || tam >= c_tam_max_evap_rbm) {
        _putbit(0, nok, 12);
        goto done;
    }
    if (TST(nok, 12))
        goto done;

    /* once per idle phase: what the diagnosis did with it */
    _putbit(1, nok, 12);
    count(T_IS);
    if (TST(nok, 11)) {
        count(T_DLY_3);
    } else if (state_diagcp == 9 || state_diagcp == 0x0A) {
        count(DTP_DIAG);
    } else if (state_diagcp == 0) {
        count(DIAGCP_START);
        if (tco < c_ti_tco_ad_min)
            count(TCO);
        if (t_ast < c_t_min_diagcp)
            count(T_AST);
        if (t_pl_diagcp != 0)
            count(T_PL);
    } else if (state_diagcp == 0x0B || state_diagcp == 0x0C) {
        count(INTR_DIAGCP);
        if (intr_state_diagcp & 0x0040)
            count(INTR_6);
        if (intr_state_diagcp & 0x0080)
            count(INTR_7);
        if (intr_state_diagcp & 0x0100)
            count(INTR_8);
        if (intr_state_diagcp & 0x0400)
            count(INTR_10);
        if (intr_state_diagcp & 0x0800)
            count(INTR_11);
        if (intr_state_diagcp & 0x4000)
            count(INTR_14);
    }
done:
    ZS_U16(lv_cp_d030) = t_is;
}
