/*
 * The KWP record services for OBD modes 02, 03/07 and 04: the freeze
 * frame's PIDs (KWP_ReadRecord_Fmt2: the request's PID and frame 0, the
 * answer from the request's next byte on, its length in RL4 counting the
 * frame byte; 0FEH not supported or no frame stored, obd_sf bit 4; 0FFH
 * the OBD services off, flags_fd8e bit 4), the stored or pending DTCs
 * (KWP_ReadRecord_Single: mode 3 the confirmed emission DTCs, else the
 * pending ones; their count, then each one's code), and mode 04's clear
 * (KWP_OBD_ClearDiagInfo: the fault memory, freeze frames and readiness,
 * DTC_Clear_FaultMemory, with the engine off and the ignition on, else 0FDH).
 *
 * All far, called from comm_process.c, which reads only RL4 afterwards
 * (tools/callers.py). KWP_ReadRecord_Fmt2's DTC (PID 02H) comes from
 * Get_DTC_Record_2, which returns its caller's R13 when kwp_dtc_mem_sel is
 * neither 0 nor 1: R13 is Fmt2's own second parameter, the R13 its
 * caller left, passed on. Replaces the record services of comm_m01_2.a66
 * (KWP_App_Read_DataBlock_By_RecordId stays there).
 */
#include "tables.h"
#include <c166.h>
#include "zone_syms.h"
#include "obd_ids.h"
#include "cal.h"
#include "rt.h"
#include "asw/comm/comm.h"
#include "asw/dtc/dtc.h"
#include "asw/misc/misc.h"
#include "bits.h"

#define U8(n) ZS_U8(n)
#define U16(n) ZS_U16(n)
#define FRAME TST(obd_sf, 4)
#define FM ((const unsigned char *)fmy_f_list__addr)                   /* the fault memory's ids */
#define REC0(id) (*(const unsigned char *)(dtc_table__addr + 14U * (id)))
#define REC2(id) (*(const unsigned char *)((dtc_table__addr + 2U) + 14U * (id)))
#define DESC0(id) (*(const unsigned char *)(dtc_desc__near + 22U * (id)))  /* page 28H, DPP1 */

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

    if (!FLAG(conf_fmy_obd))
        return 0xFF;
    if (req[1] != 0)                                /* frame 0 only */
        return 0xFE;
    switch (req[0]) {
    case OBD_PID_0x00_SUPPORTED_01_20:
        p[0] = FLAG(conf_lam_fitted) ? 0x7E : 0x78;
        p[1] = 0x1F;
        p[2] = 0x80;
        p[3] = 0x03;
        return 5;
    case OBD_PID_0x02_FREEZE_FRAME_DTC:
        if (U8(obd_ff_mon_id) != 0xFF && FRAME)
            return word(p, Get_DTC_Record_2(U8(obd_ff_mon_id), r13));
        return word(p, 0);
    case OBD_PID_0x03_FUEL_SYSTEM_STATUS:
        if (!FRAME || !FLAG(conf_lam_fitted))
            return 0xFE;
        p[0] = OBD_Scale_FuelSys(U16(obd_ff_lam_carrier), U8(obd_ff_lam_ready));
        p[1] = 0;
        return 3;
    case OBD_PID_0x04_ENGINE_LOAD:
        return FRAME ? byte(p, U8(obd_ff_load)) : 0xFE;
    case OBD_PID_0x05_COOLANT_TEMP:
        return FRAME ? byte(p, OBD_Scale_Temp(U8(obd_ff_tco))) : 0xFE;
    case OBD_PID_0x06_STFT_B1:
        return FRAME && FLAG(conf_lam_fitted) ? byte(p, OBD_Scale_FuelTrim(U16(obd_ff_ti_lam))) : 0xFE;
    case OBD_PID_0x07_LTFT_B1:
        return FRAME && FLAG(conf_lam_fitted) ? byte(p, OBD_Scale_FuelTrim(U16(obd_ff_lam_ad))) : 0xFE;
    case OBD_PID_0x0C_ENGINE_RPM:
        if (!FRAME)
            return 0xFE;
        OBD_Scale_RPM(p, U16(obd_ff_rpm));
        return 3;
    case OBD_PID_0x0D_VEHICLE_SPEED:
        return FRAME ? byte(p, U8(obd_ff_vs)) : 0xFE;
    case OBD_PID_0x0E_TIMING_ADVANCE: {
        unsigned char a;

        if (!FRAME)
            return 0xFE;
        a = U8(obd_ff_iga) < 0x17 ? 0x17 : U8(obd_ff_iga);
        return byte(p, (unsigned char)Sat_Sub_U16(0x110, (unsigned char)Mul_Q8_U8(a, 0xC0)));
    }
    case OBD_PID_0x0F_INTAKE_AIR_TEMP:
        return FRAME ? byte(p, OBD_Scale_Temp(U8(obd_ff_tia))) : 0xFE;
    case OBD_PID_0x10_MAF:
        return FRAME ? word(p, Read_MulDiv_MD(U16(obd_ff_maf), 0xDE)) : 0xFE;
    case OBD_PID_0x11_THROTTLE_POS:
        return FRAME ? byte(p, U8(obd_ff_tps_raw)) : 0xFE;
    case OBD_PID_0x1F_RUN_TIME:
        return FRAME ? word(p, U16(obd_ff_tast)) : 0xFE;
    case OBD_PID_0x20_SUPPORTED_21_40:
        p[0] = 0;
        p[1] = (U8(conf_cp) != 0 ? 4 : 0) | (U8(conf_diagcp) != 0 ? 2 : 0);
        p[2] = 0x20;
        p[3] = 1;
        return 5;
    case OBD_PID_0x2E_COMMANDED_PURGE:
        return U8(conf_cp) != 0 && FRAME ? byte(p, (unsigned char)(U16(obd_ff_cp_duty) >> 7)) : 0xFE;
    case OBD_PID_0x2F_FUEL_LEVEL:
        return U8(conf_diagcp) != 0 && FRAME ? byte(p, U8(obd_ff_purge_vol)) : 0xFE;
    case OBD_PID_0x33_BARO_PRESSURE:
        return FRAME ? byte(p, (unsigned char)Sat_HiByte_ff(U16(obd_ff_amp) / 0x79U)) : 0xFE;
    case OBD_PID_0x40_SUPPORTED_41_60:
        p[0] = 0x7C;
        p[1] = 0;
        p[2] = 0;
        p[3] = 0;
        return 5;
    case OBD_PID_0x42_MODULE_VOLTAGE:
        return FRAME ? word(p, (unsigned)Div_U32_U32((unsigned long)U8(obd_ff_vbat) * 0x6590U, 0xFF))
                     : 0xFE;
    case OBD_PID_0x43_ABSOLUTE_LOAD:
        return FRAME ? word(p, U16(obd_ff_maf_ratio)) : 0xFE;
    case OBD_PID_0x44_COMMANDED_LAMBDA:
        if (!FRAME)
            return 0xFE;
        return word(p, U16(obd_ff_lamb_sp) < 0x800 ? U16(obd_ff_lamb_sp) << 5 : 0xFFFF);
    case OBD_PID_0x45_RELATIVE_THROTTLE:
        return FRAME ? byte(p, (unsigned char)Div_Ratio_U8_Sat(U16(obd_ff_tps), 0x32E0)) : 0xFE;
    case OBD_PID_0x46_AMBIENT_AIR_TEMP:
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

    if (!FLAG(conf_fmy_obd))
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

unsigned char KWP_OBD_ClearDiagInfo(void)
{
    if (!FLAG(conf_fmy_obd))
        return 0xFF;
    if (!FLAG(lv_igk) || !FLAG(lv_es))
        return 0xFD;
    DTC_Clear_FaultMemory();
    return 0;
}
