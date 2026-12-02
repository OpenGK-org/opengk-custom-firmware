/*
 * Transmission coding flags in the NVM block: 5AAH (40h: TCU present,
 * lv_conf_mis bit 3) and 5AEH (10h: automatic, lv_conf_mis bit 10 and
 * abs_def bit 4), each with its xor_routine sum in the next word; the CAN
 * ASR/ABS reset. Replaces tcu_s5aa.a66. The saves write the flag byte and
 * the sum from words on the user stack, which the elevated write only
 * records (bl_exec_src_ptr); where the C keeps them may differ (compiler
 * issue 36). Reset_CAN_AsrAbs is a pointer-table target; callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"
#include "nvm.h"

void NVM_Restore_s5aa(void) __asm__("NVM_RESTORE_S5AA");
void NVM_Save_s5aa(void) __asm__("NVM_SAVE_S5AA");
void Reset_lv_conf_mis_59c(void) __asm__("RESET_LV_CONF_MIS_59C");
void NVM_Restore_s5ae(void) __asm__("NVM_RESTORE_S5AE");
void NVM_Save_s5ae(void) __asm__("NVM_SAVE_S5AE");
void Reset_lv_conf_mis_69a(void) __asm__("RESET_LV_CONF_MIS_69A");
void Reset_CAN_AsrAbs(void) __asm__("RESET_CAN_ASRABS");

#define TST(w, n) (((w) & (1U << (n))) != 0)

/* the flag byte at k (sum at k + 2) equals v */
static int stored(unsigned k, unsigned char v)
{
    return !TST(can_fd58, 2) && NVM_U16(k + 2) == nvm_sum(k, 2) && NVM_U8(k) == v;
}

/* the flag byte and its sum, from the stack as the assembly did */
static void save(unsigned k, unsigned char v)
{
    volatile unsigned char flag;
    volatile unsigned sum;

    flag = v;
    nvm_write(k, (unsigned)&flag, 1);
    sum = nvm_sum(k, 2);
    nvm_write(k + 2, (unsigned)&sum, 2);
}

void NVM_Restore_s5aa(void)
{
    _putbit(stored(0x5AA, 0x40), lv_conf_mis, 3);
}

void NVM_Save_s5aa(void)
{
    save(0x5AA, TST(lv_conf_mis, 3) ? 0x40 : 0x02);
}

void Reset_lv_conf_mis_59c(void)
{
    _putbit(0, lv_conf_mis, 3);
    _putbit(1, abs_def, 14);
    _putbit(0, abs_def, 15);
}

void NVM_Restore_s5ae(void)
{
    if (stored(0x5AE, 0x10)) {
        _putbit(1, lv_conf_mis, 10);
        _putbit(1, abs_def, 4);
    } else {
        _putbit(0, lv_conf_mis, 10);
        _putbit(0, abs_def, 4);
    }
}

void NVM_Save_s5ae(void)
{
    save(0x5AE, TST(abs_def, 4) ? 0x10 : 0x08);
}

void Reset_lv_conf_mis_69a(void)
{
    _putbit(0, lv_conf_mis, 10);
    _putbit(0, abs_def, 4);
    _putbit(1, abs_def, 14);
    _putbit(0, abs_def, 15);
}

void Reset_CAN_AsrAbs(void)
{
    _putbit(0, abs_def, 0);
    _putbit(0, lv_asr_req, 11);
    _putbit(0, lv_asr_req, 10);
    ZS_U8(ctr_can_busoff) = 0;
    ZS_U8(ctr_can_tcu_to) = 0;
}
