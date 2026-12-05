/*
 * The KWP record services for OBD modes 02, 03/07 and 04: the freeze
 * frame's PIDs (KWP_ReadRecord_Fmt2: the request's PID and frame 0, the
 * answer from the request's next byte on, its length in RL4 counting the
 * frame byte; 0FEH not supported or no frame stored, obd_sf bit 4; 0FFH
 * the OBD services off, lv_conf_mis bit 4), the stored or pending DTCs
 * (KWP_ReadRecord_Single: mode 3 the confirmed emission DTCs, else the
 * pending ones; their count, then each one's code), and the learned
 * values' reset (KWP_ClearLearnedValues: with the engine off and the
 * ignition on, else 0FDH).
 *
 * All far, called from comm_process.a66, which reads only RL4 afterwards
 * (tools/callers.py). KWP_ReadRecord_Fmt2's DTC (PID 02H) comes from
 * Get_DTC_Record_2, which returns its caller's R13 when kwp_c360 is
 * neither 0 nor 1: R13 is Fmt2's own second parameter, the R13 its
 * caller left, passed on. Replaces the record services of comm_m01_2.a66
 * (KWP_App_Read_DataBlock_By_RecordId stays there).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

unsigned char KWP_ReadRecord_Fmt2(unsigned char *req, unsigned r13) __asm__("KWP_READRECORD_FMT2");
unsigned char KWP_ReadRecord_Single(unsigned char *p, unsigned mode) __asm__("KWP_READRECORD_SINGLE");
unsigned char KWP_ClearLearnedValues(void) __asm__("KWP_CLEARLEARNEDVALUES");

unsigned Get_DTC_Record_2(unsigned i, unsigned r13) __asm__("GET_DTC_RECORD_2");
unsigned Read_FreezeFrame_1(unsigned i) __asm__("READ_FREEZEFRAME_1");
unsigned Read_FreezeFrame_2(unsigned i) __asm__("READ_FREEZEFRAME_2");
unsigned char Reset_Adaptive_LearnedValues(void) __asm__("RESET_ADAPTIVE_LEARNEDVALUES");
unsigned char OBD_Scale_FuelSys(unsigned carrier, unsigned state) __asm__("OBD_SCALE_FUELSYS");
unsigned char OBD_Scale_FuelTrim(unsigned trim) __asm__("OBD_SCALE_FUELTRIM");
unsigned char OBD_Scale_Temp(unsigned t) __asm__("OBD_SCALE_TEMP");
void OBD_Scale_RPM(unsigned char *p, unsigned n) __asm__("OBD_SCALE_RPM");
unsigned long Calc_CtrlModule_Voltage(unsigned long n __attribute__((c166_regparam("R4"))),
                                      unsigned long d __attribute__((c166_regparam("R10"))))
    __asm__("CALC_CTRLMODULE_VOLTAGE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define U8(n) ZS_U8(n)
#define U16(n) ZS_U16(n)
#define FRAME TST(obd_sf, 4)
#define FM ((const unsigned char *)0xC3DBU)                   /* the fault memory's ids */
#define REC0(id) (*(const unsigned char *)(0xD0DAU + 14U * (id)))
#define REC2(id) (*(const unsigned char *)(0xD0DCU + 14U * (id)))
#define DESC0(id) (*(const unsigned char *)(0x522EU + 22U * (id)))  /* page 28H, DPP1 */

/* a word big-endian, the length with the frame byte */
static unsigned char word(unsigned char *p, unsigned w)
{
    p[0] = (unsigned char)(w >> 8);
    p[1] = (unsigned char)w;
    return 3;
}

/* one byte, the length with the frame byte */
static unsigned char byte(unsigned char *p, unsigned char b)
{
    p[0] = b;
    return 2;
}

unsigned char KWP_ReadRecord_Fmt2(unsigned char *req, unsigned r13)
{
    unsigned char *p = req + 2;

    if (!TST(lv_conf_mis, 4))
        return 0xFF;
    if (req[1] != 0)                                /* frame 0 only */
        return 0xFE;
    switch (req[0]) {
    case 0x00:
        p[0] = TST(lv_conf_mis, 0) ? 0x7E : 0x78;
        p[1] = 0x1F;
        p[2] = 0x80;
        p[3] = 0x03;
        return 5;
    case 0x02:
        if (U8(obd_ff_mon_id) != 0xFF && FRAME)
            return word(p, Get_DTC_Record_2(U8(obd_ff_mon_id), r13));
        return word(p, 0);
    case 0x03:
        if (!FRAME || !TST(lv_conf_mis, 0))
            return 0xFE;
        p[0] = OBD_Scale_FuelSys(U16(obd_ff_lam_carrier), U8(obd_ff_lam_ready));
        p[1] = 0;
        return 3;
    case 0x04:
        return FRAME ? byte(p, U8(obd_ff_load)) : 0xFE;
    case 0x05:
        return FRAME ? byte(p, OBD_Scale_Temp(U8(obd_ff_tco))) : 0xFE;
    case 0x06:
        return FRAME && TST(lv_conf_mis, 0) ? byte(p, OBD_Scale_FuelTrim(U16(obd_ff_ti_lam))) : 0xFE;
    case 0x07:
        return FRAME && TST(lv_conf_mis, 0) ? byte(p, OBD_Scale_FuelTrim(U16(obd_ff_lam_ad))) : 0xFE;
    case 0x0C:
        if (!FRAME)
            return 0xFE;
        OBD_Scale_RPM(p, U16(obd_ff_rpm));
        return 3;
    case 0x0D:
        return FRAME ? byte(p, U8(obd_ff_vs)) : 0xFE;
    case 0x0E: {
        unsigned char a;

        if (!FRAME)
            return 0xFE;
        a = U8(obd_ff_iga) < 0x17 ? 0x17 : U8(obd_ff_iga);
        return byte(p, (unsigned char)Sat_Sub_U16(0x110, (unsigned char)Ret_Const_fe0f(a, 0xC0)));
    }
    case 0x0F:
        return FRAME ? byte(p, OBD_Scale_Temp(U8(obd_ff_tia))) : 0xFE;
    case 0x10:
        return FRAME ? word(p, Read_MulDiv_MD(U16(obd_ff_maf), 0xDE)) : 0xFE;
    case 0x11:
        return FRAME ? byte(p, U8(obd_ff_tps_raw)) : 0xFE;
    case 0x1F:
        return FRAME ? word(p, U16(obd_ff_tast)) : 0xFE;
    case 0x20:
        p[0] = 0;
        p[1] = (U8(conf_cp) != 0 ? 4 : 0) | (U8(conf_diagcp) != 0 ? 2 : 0);
        p[2] = 0x20;
        p[3] = 1;
        return 5;
    case 0x2E:
        return U8(conf_cp) != 0 && FRAME ? byte(p, (unsigned char)(U16(obd_ff_cp_duty) >> 7)) : 0xFE;
    case 0x2F:
        return U8(conf_diagcp) != 0 && FRAME ? byte(p, U8(obd_ff_purge_vol)) : 0xFE;
    case 0x33:
        return FRAME ? byte(p, (unsigned char)Sat_HiByte_ff(U16(obd_ff_amp) / 0x79U)) : 0xFE;
    case 0x40:
        p[0] = 0x7C;
        p[1] = 0;
        p[2] = 0;
        p[3] = 0;
        return 5;
    case 0x42:
        return FRAME ? word(p, (unsigned)Calc_CtrlModule_Voltage((unsigned long)U8(obd_ff_vbat) * 0x6590U, 0xFF))
                     : 0xFE;
    case 0x43:
        return FRAME ? word(p, U16(obd_ff_maf_ratio)) : 0xFE;
    case 0x44:
        if (!FRAME)
            return 0xFE;
        return word(p, U16(obd_ff_lamb_sp) < 0x800 ? U16(obd_ff_lamb_sp) << 5 : 0xFFFF);
    case 0x45:
        return FRAME ? byte(p, (unsigned char)Div_Ratio_U8_Sat(U16(obd_ff_tps), 0x32E0)) : 0xFE;
    case 0x46:
        return FRAME ? byte(p, OBD_Scale_Temp(U8(obd_ff_tam))) : 0xFE;
    default:                                        /* 08H, 09H, 0BH too */
        return 0xFE;
    }
}

/* the fault memory's entry i counts: mode 3 a confirmed emission DTC, else
   a pending one (its trip counter running, 3 or more or not yet
   confirmed) */
static _Bool counts(unsigned char i, unsigned char mode)
{
    unsigned char id = FM[i];

    if (mode == 3)
        return (REC0(id) & 4) && (DESC0(id) & 0x10);
    if (!(DESC0(id) & 0x10))
        return 0;
    if (REC2(id) < 3 && (REC0(id) & 8))
        return 0;
    return REC2(id) != 0;
}

unsigned char KWP_ReadRecord_Single(unsigned char *p, unsigned mode)
{
    unsigned char i, n = 0;

    if (!TST(lv_conf_mis, 4))
        return 0xFF;
    if (U8(fmy_f_anz) == 0) {
        *p = 0;
        return 1;
    }
    for (i = 0; i < U8(fmy_f_anz); i++)
        if (counts(i, (unsigned char)mode))
            n++;
    *p++ = n;
    if (n == 0) {
        *p = 0;
        return 1;
    }
    n = 0;
    for (i = 0; i < U8(fmy_f_anz); i++) {
        unsigned w;

        if (!counts(i, (unsigned char)mode))
            continue;
        w = (unsigned char)mode == 3 ? Read_FreezeFrame_2(i) : Read_FreezeFrame_1(i);
        *p++ = (unsigned char)(w >> 8);
        *p++ = (unsigned char)w;
        n += 2;
    }
    return 1 + n;
}

unsigned char KWP_ClearLearnedValues(void)
{
    if (!TST(lv_conf_mis, 4))
        return 0xFF;
    if (!TST(can_fd58, 9) || !TST(lv_cdn_diag_maf_dif_ch_int, 11))
        return 0xFD;
    Reset_Adaptive_LearnedValues();
    return 0;
}
