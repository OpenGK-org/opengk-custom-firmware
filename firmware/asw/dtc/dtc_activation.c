/*
 * The DTC records' immediate (non-debounced) update and the ECU's own MIL
 * record. A record (14 bytes): status, the debounce byte, the occurrence
 * counter, a scratch byte (28h), the four environment bytes (copied
 * through the pointers at desc+8..+0Eh), the temperature bytes, flags
 * (bit 5 the readiness), +0Ch the activation, +0Dh the first result. The
 * descriptor is 22 bytes in the table at 522EH (page 28H); its index
 * selects the bit at 0F854H to clear when the test passes, and its
 * activation words (+2/+4/+6 by the result's bits 1 and 2) for the
 * freeze-frame lists at 0C3DBH and 0C441H when a new fault is recorded.
 * Replaces dtc_activation.a66. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "rt.h"

void DTC_Update_Immediate(unsigned char *rec, const unsigned char *desc) __asm__("DTC_UPDATE_IMMEDIATE");
void DTC_Calc_Activation(unsigned char *rec, const unsigned char *desc) __asm__("DTC_CALC_ACTIVATION");
void DTC_Calc_Activation_MIL(unsigned mask) __asm__("DTC_CALC_ACTIVATION_MIL");

void DTC_Capture_FreezeFrame(void) __asm__("DTC_CAPTURE_FREEZEFRAME");
void DTC_Update_Status_MIL(unsigned char *rec, const unsigned char *desc) __asm__("DTC_UPDATE_STATUS_MIL");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define result ZS_U8(dtc_test_result)
#define FF(i) B(0xC3DBU + (i))           /* the freeze-frame lists */
#define SFF(i) B(0xC441U + (i))
#define DESC0 0x522EU
#define MIL_REC ((unsigned char *)dtc_st_ecu_mil__addr)
#define MIL_DESC ((const unsigned char *)0x57F0U)

/* the descriptor's activation word for the fault id, by the result */
static unsigned act(unsigned char id)
{
    unsigned a = 0x5230U + 22U * id;

    if (result & 2)
        return W(a + 2);
    if (result & 4)
        return W(a + 4);
    return W(a);
}

/* a new fault: its id into both lists, the activation words, the counts */
static void record(unsigned char id)
{
    FF(fmy_f_anz) = id;
    SFF(fmy_s_f_anz) = FF(fmy_f_anz);
    dtc_act_shadow = act(SFF(fmy_s_f_anz));
    dtc_act = act(FF(fmy_f_anz));
}

static void copy_env(unsigned char *rec, const unsigned char *desc)
{
    const unsigned *p = (const unsigned *)(desc + 8);

    rec[4] = B(p[0]);
    rec[5] = B(p[1]);
    rec[6] = B(p[2]);
    rec[7] = B(p[3]);
}

static unsigned char id_of(const unsigned char *desc)
{
    return ((unsigned)desc - DESC0) / 22U;
}

static void update(unsigned char *rec, const unsigned char *desc, int activation)
{
    dtc_status_work = rec[0];
    if (desc[0] == 0 || ((desc[0] & 0x0F) && TST(obd_sf, 13)))
        rec[0x0A] |= 0x20;
    if (result == 0) {                           /* passed */
        unsigned char id = id_of(desc);

        if (B(0xD0DAU + 14U * id) & 0x20)
            W(0xF854U + 2U * (id >> 4)) &= ~(1U << (id & 15));
        if (TST(dtc_status_work, 6)) {
            dtc_status_work = (dtc_status_work | 0x80) & ~0x40U;
            rec[0] = dtc_status_work;
            rec[1] = 0;
        }
        return;
    }
    DTC_Capture_FreezeFrame();
    if (!TST(dtc_status_work, 6)) {
        if (!TST(dtc_status_work, 5)) {
            record(id_of(desc));
            fmy_f_anz++;
            fmy_s_f_anz++;
            copy_env(rec, desc);
            dtc_status_work = (desc[0] & 0x10) | result | 0x20;
            rec[0x0D] = result;
            rec[9] = trt_word;
            rec[8] = ZS_U8(diag_f87f);
        }
        dtc_status_work |= 0x40;
        if ((dtc_status_work & 0x0F) != result)
            copy_env(rec, desc);
        rec[0] = (dtc_status_work & 0xF0) | result;
        rec[1] = 0xFF;
        if (activation && rec[0x0C] == 0)
            rec[0x0C] = 1;
        DTC_Update_Status_MIL(rec, desc);
        rec[3] = 0x28;
        if (rec[2] < 0xFF)
            rec[2]++;
    } else {
        if ((dtc_status_work & 0x0F) != result)
            copy_env(rec, desc);
        rec[0] = (dtc_status_work & 0xF0) | result;
        DTC_Update_Status_MIL(rec, desc);
    }
    result = 0;
}

void DTC_Update_Immediate(unsigned char *rec, const unsigned char *desc)
{
    update(rec, desc, 0);
}

void DTC_Calc_Activation(unsigned char *rec, const unsigned char *desc)
{
    update(rec, desc, 1);
}

/* the ECU's own fault (id 43h): its record at 0D47AH, its descriptor at
   57F0H; mask selects the ecu_diag_sf_word bits that count */
void DTC_Calc_Activation_MIL(unsigned mask)
{
    unsigned char *rec = MIL_REC;

    dtc_status_work = rec[0];
    if (MIL_DESC[0] == 0 || (MIL_DESC[0] & 7))
        rec[0x0A] |= 0x20;
    if (!(ecu_diag_sf_word & mask)) {
        if (rec[0x0A] & 0x20)
            ZS_U16(dtc_mil_grp) &= 0xFFF7;
        if (TST(dtc_status_work, 6)) {
            if (ecu_diag_sf_word == 0)
                dtc_status_work = (dtc_status_work & ~0x40U) | 0x80;
            rec[0] = dtc_status_work;
        }
        return;
    }
    DTC_Capture_FreezeFrame();
    if (!TST(dtc_status_work, 5)) {
        record(0x43);
        rec[4] = B(W(0x57F8U));
        rec[5] = B(W(0x57FAU));
        rec[9] = trt_word;
        rec[8] = ZS_U8(diag_f87f);
        fmy_f_anz++;
        fmy_s_f_anz++;
        dtc_status_work = (MIL_DESC[0] & 0x10) | 0x28;
        rec[0x0D] = 8;
    }
    rec[6] |= mask & ecu_diag_sf_word;
    rec[7] |= (mask >> 8) & ecu_diag_sf_byte_1_;
    if (!TST(dtc_status_work, 6)) {
        rec[3] = 0x28;
        dtc_status_work |= 0x40;
        rec[0] = dtc_status_work;
        if (rec[2] < 0xFF)
            rec[2]++;
    }
    result = 8;
    DTC_Update_Status_MIL(rec, MIL_DESC);
    result = 0;
}
