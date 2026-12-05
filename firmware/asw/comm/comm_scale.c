/*
 * OBD-II mode 09 and the mode 01 scalings: the info-type dispatcher (the
 * request's type 0-8, the answer from the request's next byte on, its
 * length in RL4: 0FEH not supported, 0FFH off, lv_conf_mis bit 4) and its
 * types (00H the supported types, 02H the VIN from the calibration or,
 * with lv_maf_trim bit 0, from page 0 at 3E1DH, 04H the calibration id at
 * 9004CH, 06H the calibration verification number diag_cdc0, 08H the
 * in-use performance counters at 0C4D0H when OBD_Mode09_CountItems finds
 * none pending, else 0FDH); and the scalings the mode 01 PIDs use (fuel
 * system status, fuel trim, temperature, engine speed, load).
 *
 * The dispatcher is a far function (comm_process.a66 calls it) and becomes
 * a switch; the types, which the table at 0A1B9CH still lists by offset,
 * are near functions taking the answer's pointer (the dispatcher's R9)
 * and returning the length (its RL6); L_E2868, the shared tail, is the
 * return. The scalings are far; their callers read only RL4 afterwards
 * (tools/callers.py). Replaces comm_scale.a66 and the mode 09 part of
 * comm_m01_2.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

unsigned char KWP_OBD_Svc09_VehicleInfo(unsigned char *req) __asm__("KWP_OBD_SVC09_VEHICLEINFO");
unsigned char _near RetC_5_4ba(unsigned char *p) __asm__("RETC_5_4BA");
unsigned char _near KWP_Build_VIN_Response(unsigned char *p) __asm__("KWP_BUILD_VIN_RESPONSE");
unsigned char _near KWP_Build_ECUID_Response(unsigned char *p) __asm__("KWP_BUILD_ECUID_RESPONSE");
unsigned char _near RetC_6_704(unsigned char *p) __asm__("RETC_6_704");
unsigned char _near OBD_Build_Mode09_Status(unsigned char *p) __asm__("OBD_BUILD_MODE09_STATUS");
unsigned char _near RetC_fe_85e(void) __asm__("RETC_FE_85E");
unsigned char _near RetC_ff_864(void) __asm__("RETC_FF_864");
unsigned char OBD_Scale_FuelSys(unsigned carrier, unsigned state) __asm__("OBD_SCALE_FUELSYS");
unsigned Tail_Div_Ratio_U8_Sat_89e(unsigned a) __asm__("TAIL_DIV_RATIO_U8_SAT_89E");
unsigned OBD_Scale_Temp(unsigned t) __asm__("OBD_SCALE_TEMP");
unsigned OBD_Scale_FuelTrim(unsigned trim) __asm__("OBD_SCALE_FUELTRIM");
void OBD_Scale_RPM(unsigned char *p, unsigned n) __asm__("OBD_SCALE_RPM");

unsigned char OBD_Mode09_CountItems(unsigned char *dst) __asm__("OBD_MODE09_COUNTITEMS");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define M09 ((const unsigned char *)obd_m09_b0__addr)          /* 0C4D0H, 32 bytes */
#define ECUID ((const unsigned char *)0x004CU)                /* 9004CH, 12 bytes (DPP0) */
/* the calibration's VIN: c_kwp_io_vin_1 at 207H, _2-_9 at 210H-217H,
   _10-_17 at 208H-20FH */
#define VIN_PAGE0(i) (*(const unsigned char _far *)_mkfp(0x3E1DU + (i), 0))

static unsigned char *copy(unsigned char *p, const unsigned char *s, unsigned char n)
{
    while (n--)
        *p++ = *s++;
    return p;
}

unsigned char _near RetC_fe_85e(void)
{
    return 0xFE;
}

unsigned char _near RetC_ff_864(void)
{
    return 0xFF;
}

unsigned char KWP_OBD_Svc09_VehicleInfo(unsigned char *req)
{
    unsigned char *p = req + 1;

    if (!TST(lv_conf_mis, 4))
        return RetC_ff_864();
    switch (req[0]) {
    case 0: return RetC_5_4ba(p);
    case 2: return KWP_Build_VIN_Response(p);
    case 4: return KWP_Build_ECUID_Response(p);
    case 6: return RetC_6_704(p);
    case 8: return OBD_Build_Mode09_Status(p);
    default: return RetC_fe_85e();
    }
}

/* the supported info types: 02H, 04H, 06H, 08H */
unsigned char _near RetC_5_4ba(unsigned char *p)
{
    p[0] = 0x55;
    p[1] = 0;
    p[2] = 0;
    p[3] = 0;
    return 5;
}

unsigned char _near KWP_Build_VIN_Response(unsigned char *p)
{
    unsigned char i;

    *p++ = 1;
    if (TST(lv_maf_trim, 0)) {
        for (i = 0; i < 17; i++)
            *p++ = VIN_PAGE0(i);
    } else {
        *p++ = c_kwp_io_vin_1;
        p = copy(p, &c_kwp_io_vin_2, 8);            /* 210H-217H */
        copy(p, &c_kwp_io_vin_10, 8);               /* 208H-20FH */
    }
    return 0x13;
}

unsigned char _near KWP_Build_ECUID_Response(unsigned char *p)
{
    *p++ = 1;
    p = copy(p, ECUID, 12);
    p[0] = 0;
    p[1] = 0;
    p[2] = 0;
    p[3] = 0;
    return 0x12;
}

unsigned char _near RetC_6_704(unsigned char *p)
{
    p[0] = 1;
    p[1] = 0;
    p[2] = 0;
    p[3] = (unsigned char)(ZS_U16(diag_cdc0) >> 8);
    p[4] = (unsigned char)ZS_U16(diag_cdc0);
    return 6;
}

unsigned char _near OBD_Build_Mode09_Status(unsigned char *p)
{
    ZS_U8(obd_m09_count) = OBD_Mode09_CountItems((unsigned char *)obd_m09_b0__addr);
    if (ZS_U8(obd_m09_count) != 0)
        return 0xFD;
    *p++ = 0x10;
    copy(p, M09, 32);
    return 0x22;
}

/* ---- the mode 01 scalings ---- */

/* the fuel system status: 08H open loop by fault, else by the carrier's
   bits: 01H open (bit 6 clear), 02H closed (bit 0), 04H open by load */
unsigned char OBD_Scale_FuelSys(unsigned carrier, unsigned state)
{
    if ((unsigned char)state == 1)                  /* RL13: CMPB */
        return 8;
    if (!(carrier & 0x40))
        return 1;
    return (carrier & 1) ? 2 : 4;
}

/* the load: maf over its maximum, 0-0FFH */
unsigned Tail_Div_Ratio_U8_Sat_89e(unsigned a)
{
    return Div_Ratio_U8_Sat(a, (unsigned)c_maf_max << 8);
}

/* a temperature byte to the OBD's (+40 C) */
unsigned OBD_Scale_Temp(unsigned t)
{
    return sub_r12_13_ret_r4((unsigned char)Mul_S16_Q7_Sat((unsigned char)t, 0x60), 8);
}

/* a fuel trim (signed, 8000H = 0) to the OBD's (80H = 0) */
unsigned OBD_Scale_FuelTrim(unsigned trim)
{
    return ((unsigned)(trim + 0x8000) >> 9) + 0x40;
}

/* the engine speed, 1/4 rpm, big-endian, saturated */
void OBD_Scale_RPM(unsigned char *p, unsigned n)
{
    n = n > 0x3FFF ? 0xFFFF : n << 2;
    p[0] = (unsigned char)(n >> 8);
    p[1] = (unsigned char)n;
}
