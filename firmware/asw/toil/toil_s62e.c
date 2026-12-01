/*
 * Oil temperature: acquisition (v_toil over the sensor map) and the stop
 * temperature toil_stop kept in the NVM block at 62EH with its
 * xor_routine sum at 630H. Replaces toil_s62e.a66. Callers read no
 * registers afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"

void NVM_Restore_s62e(void) __asm__("NVM_RESTORE_S62E");
void NVM_Save_s62e(void) __asm__("NVM_SAVE_S62E");
void Acq_TOIL(void) __asm__("ACQ_TOIL");
void Set_TOIL_Stop(void) __asm__("SET_TOIL_STOP");

#define TST(w, n) (((w) & (1U << (n))) != 0)

void NVM_Restore_s62e(void)
{
    if ((TST(lv_pl, 12) && conf_ad_rst != 0) || TST(can_fd58, 2) ||
        NVM_U16(0x630) != nvm_sum(0x62E, 2)) {
        toil_stop = 0;
        return;
    }
    toil_stop = NVM_U8(0x62E);
}

void NVM_Save_s62e(void)
{
    nvm_write(0x62E, 0xC26E, 1);
}

void Acq_TOIL(void)
{
    unsigned char t;

    ZS_U16(g_c97c) = ZS_U16(g_fa76) & 0x03FF;
    v_toil = (unsigned char)(ZS_U16(g_c97c) >> 2);
    Get_IP_Word_Y_Axis(CAL_AT(ldp_v_toil__ip_toil), ZS_U16(g_c97c));
    t = Get_IP_Byte_2D_Table(CAL_AT(ip_toil__v_toil));
    toil_mes = t;
    toil = t;
    toil_max = t;
    ZS_U8(g_c26f) = 0;
}

void Set_TOIL_Stop(void)
{
    toil_stop = toil;
}
