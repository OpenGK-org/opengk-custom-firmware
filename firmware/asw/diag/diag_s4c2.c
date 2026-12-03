/*
 * The OBD freeze frames and readiness in NVM (block 4C2H..567H, sum at
 * 568H; the DTC list at 210H/211H). Per stored DTC (its flags at 522EH +
 * 22 x id, page 28H) the frames by its status: three 8-byte frames
 * (0D69AH, 0D6BAH, 0D6DAH + 8 x status, block 4D2H, 4F2H, 512H) for
 * status 0-3 of a DTC with flag 20H, one (0D6FAH, block 532H) for status
 * 4-5 of one with flag 40H; a frame is kept (restored, or saved as it is)
 * only when its byte 4 has bit 6 set, else saved as zeros. The 36-byte
 * OBD freeze frame (0D676H, block 542H) with its DTC (obd_ff_mon_id, 58H
 * for misfire) and obd_sf bits 4/6 (566H); obd_rdy_cont, ready_dc_ctr.
 * And NVM_Save_s5dc: 19 word pairs through the pointer table at 46C0H
 * (page 28H) and two counters (block 5DCH..62BH, sum at 62CH). The sums go
 * through tmp32_lo. Replaces diag_s4c2.a66. Callers read no registers
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"

void NVM_Restore_s4c2(void) __asm__("NVM_RESTORE_S4C2");
void NVM_Save_s210b(void) __asm__("NVM_SAVE_S210B");
void NVM_Save_s5dc(void) __asm__("NVM_SAVE_S5DC");

void Calc_Ready_DC_Ctr(void) __asm__("CALC_READY_DC_CTR");
unsigned char Get_DTC_StatusBits(unsigned id) __asm__("GET_DTC_STATUSBITS");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define RDY ((unsigned *)0xF854)                        /* the readiness words, 4C2H.. */
#define FF_LIST ((unsigned char *)0xC3DB)               /* the freeze-frame DTC ids */
#define OBD_FF ((unsigned char *)obd_ff_rpm__addr)      /* 36 bytes */
#define DTC_FLAGS(id) (((const unsigned char *)0x522E)[22 * (id)])
#define FF_PTR ((const unsigned *)0x46C0)               /* 19 pointers, 4 bytes apart */
#define TMP ZS_U16(tmp32_lo)

/* frame f (0-3): in RAM at 0D69AH + 20H f, in the block at 4D2H + 20H f */
#define FRAME_RAM(f) (0xD69A + 0x20 * (f))
#define FRAME_NVM(f) (0x4D2 + 0x20 * (f))

/* frame f of status st, from the block when stored valid (byte 4 bit 6) */
static void restore_frame(unsigned f, unsigned st)
{
    unsigned char *dst = (unsigned char *)(FRAME_RAM(f) + 8 * st);
    unsigned k = FRAME_NVM(f) + 8 * st, i;

    if (!(NVM_U8(k + 4) & 0x40))
        return;
    for (i = 0; i < 8; i++)
        dst[i] = NVM_U8(k + i);
}

/* frame f of status st to the block, zeroed first unless valid */
static void save_frame(unsigned f, unsigned st)
{
    unsigned char *src = (unsigned char *)(FRAME_RAM(f) + 8 * st);
    unsigned i;

    if (!(src[4] & 0x40))
        for (i = 0; i < 8; i++)
            src[i] = 0;
    nvm_write(FRAME_NVM(f) + 8 * st, (unsigned)src, 8);
}

void NVM_Restore_s4c2(void)
{
    unsigned i;
    unsigned char st;
    int found;

    if (TST(lv_pl, 12) || nvm_sum(0x4C2, 0xA6) != NVM_U16(0x568) || TST(can_fd58, 2)) {
        Calc_Ready_DC_Ctr();
        return;
    }
    for (i = 0; i < 7; i++)
        RDY[i] = NVM_U16(0x4C2 + 2 * i);
    for (i = 0; i < fmy_f_anz; i++) {
        st = Get_DTC_StatusBits(FF_LIST[i]);
        if (DTC_FLAGS(FF_LIST[i]) & 0x20) {
            if (st < 4) {
                restore_frame(0, st);
                restore_frame(1, st);
                restore_frame(2, st);
            }
        } else if (DTC_FLAGS(FF_LIST[i]) & 0x40) {
            st -= 4;
            if (st < 2)
                restore_frame(3, st);
        }
    }
    if (NVM_U8(0x566) & 0x10) {                 /* the OBD freeze frame, when its DTC is still stored */
        found = NVM_U8(0x564) == 0x58;
        if (!found)
            for (i = 0; i < fmy_f_anz; i++)
                if (NVM_U8(0x564) == FF_LIST[i])
                    found = 1;
        if (found) {
            for (i = 0; i < 0x24; i++)
                OBD_FF[i] = NVM_U8(0x542 + i);
            obd_sf |= NVM_U8(0x566) & 0x50;
        }
    }
    obd_rdy_cont = NVM_U16(0x4D0);
    ready_dc_ctr = NVM_U8(0x567);
}

void NVM_Save_s210b(void)
{
    unsigned char i, st;
    int found = 0;

    nvm_write(0x4C2, (unsigned)RDY, 14);
    for (i = 0; i < NVM_U8(0x210); i++) {
        st = Get_DTC_StatusBits(NVM_U8(0x211 + i));
        if (DTC_FLAGS(NVM_U8(0x211 + i)) & 0x20) {
            if (st < 4) {
                save_frame(0, st);
                save_frame(1, st);
                save_frame(2, st);
            }
        } else if (DTC_FLAGS(NVM_U8(0x211 + i)) & 0x40) {
            st -= 4;
            if (st < 2)
                save_frame(3, st);
        }
    }
    if (TST(obd_sf, 4)) {
        if (ZS_U8(obd_ff_mon_id) == 0x58)
            found = 1;
        else
            for (i = 0; i < NVM_U8(0x210); i++)
                if (NVM_U8(0x211 + i) == ZS_U8(obd_ff_mon_id))
                    found = 1;
    }
    if (found) {
        ZS_U8(tmp32_lo) = obd_sf & 0x50;
    } else {
        for (i = 0; i < 0x24; i++)
            OBD_FF[i] = 0;
        ZS_U8(tmp32_lo) = 0;
    }
    nvm_write(0x542, (unsigned)OBD_FF, 0x24);
    nvm_write(0x566, tmp32_lo__addr, 1);
    nvm_write(0x567, ready_dc_ctr__addr, 1);
    nvm_write(0x4D0, obd_rdy_cont__addr, 2);
    TMP = nvm_sum(0x4C2, 0xA6);
    nvm_write(0x568, tmp32_lo__addr, 2);
}

void NVM_Save_s5dc(void)
{
    unsigned i, p;

    for (i = 0; i < 0x13; i++) {
        p = FF_PTR[2 * i];
        nvm_write(0x5DC + 2 * i, p, 2);
        nvm_write(0x602 + 2 * i, p + 2, 2);
    }
    nvm_write(0x628, ctr_igk_cyc_rbm__addr, 2);
    nvm_write(0x62A, ctr_cdn_obd_rbm__addr, 2);
    TMP = nvm_sum(0x5DC, 0x50);
    nvm_write(0x62C, tmp32_lo__addr, 2);
}
