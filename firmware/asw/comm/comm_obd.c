/*
 * The OBD statistics and the continuous monitors' readiness: the codings
 * (lv_maf_trim bit 0, lv_pl bit 15); the misfire/fuel-system readiness
 * (obd_rdy_cont bits 0/1) from the grouped DTCs' entries (+5 the counter
 * of each group's three lists at 0D69AH/0D6BAH/0D6DAH, or 0D6FAH; 3 a
 * confirmed fault) and the trip-done words at 0D70AH; the time since
 * start, the time and distance since the DTCs were cleared and the time
 * with the MIL on, with their NVM block at 1C2H (sum at 1CCH) restore,
 * reset and save; and the distance since clear from the speed sensor's
 * pulse count (p_vs_meas).
 *
 * All far. Callers read nothing else afterwards (tools/callers.py: the
 * "R9L on entry" of OBD_Build_DTC_List is its push, every path sets R9
 * bit 0 before reading it; NVM_Save_s1c2's "RH4" is Parse_Serial_Nibbles,
 * C since diag_nvm.c, which doesn't read it). Replaces comm_obd.a66.
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"

void Set_lv_maf_trim_e2d7(void) __asm__("SET_LV_MAF_TRIM_E2D7");
void Set_lv_pl(void) __asm__("SET_LV_PL");
void OBD_Build_DTC_List(void) __asm__("OBD_BUILD_DTC_LIST");
void Set__t_ast_obd_ee2(void) __asm__("SET__T_AST_OBD_EE2");
void Calc_TAst_OBD(void) __asm__("CALC_TAST_OBD");
void Restore_OBD_Stat(void) __asm__("RESTORE_OBD_STAT");
void Reset_OBD_Stat(void) __asm__("RESET_OBD_STAT");
void NVM_Save_s1c2(void) __asm__("NVM_SAVE_S1C2");
void Inc_Ctr_Wup_DTC_Clr(void) __asm__("INC_CTR_WUP_DTC_CLR");
void Set_lv_maf_trim_e31a(void) __asm__("SET_LV_MAF_TRIM_E31A");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define U8(a) (*(unsigned char *)(a))
#define REC0(id) U8(0xD0DAU + 14U * (id))
#define GROUP ((const unsigned char *)0x5AF8U)           /* page 28H, DPP1 */
#define DONE(i) (*(unsigned *)(0xD70AU + 2U * (i)))

void Set_lv_maf_trim_e2d7(void)
{
    _putbit(c_conf_kwp_io_vin != 0, lv_maf_trim, 0);
}

void Set_lv_pl(void)
{
    _putbit(c_conf_kobd != 0, lv_pl, 15);
}

/* the trip-done bit of the DTC at GROUP[0] */
static _Bool done(void)
{
    unsigned char k = GROUP[0];

    return (DONE(k >> 4) & (1U << (k & 15))) != 0;
}

void OBD_Build_DTC_List(void)
{
    _Bool ok = 0;
    unsigned char i;

    if (TST(obd_rdy_cont, 0)) {
        for (i = 0; i < 4; i++) {
            unsigned char a = U8(0xD69FU + 8U * i), b = U8(0xD6BFU + 8U * i), c = U8(0xD6DFU + 8U * i);
            unsigned char d = ZS_U8(diag_d4b0);

            if (a == 0 && b == 0 && c == 0 && d == 0) {
                ok = 1;
                continue;
            }
            if (a == 3 || b == 3 || c == 3 || d == 3) {
                _putbit(0, obd_rdy_cont, 0);
                ok = 0;
                break;
            }
            ok = !(REC0(GROUP[2 + i]) & 0x10);
            if (!ok)
                break;
        }
        if (ok && !done())
            _putbit(0, obd_rdy_cont, 0);
    }
    if (TST(obd_rdy_cont, 1)) {
        unsigned char a = U8(0xD6FFU);

        if (a == 0) {
            ok = 1;
        } else if (a == 3) {
            _putbit(0, obd_rdy_cont, 1);
            ok = 0;
        } else {
            ok = !(REC0(GROUP[1]) & 0x10);
        }
        if (ok && !done())
            _putbit(0, obd_rdy_cont, 1);
    }
}

void Set__t_ast_obd_ee2(void)
{
    ZS_U16(t_ast_obd) = 0;
}

static void mil_start(void)
{
    ZS_U8(obd_c4f2) = 0;
    ZS_U16(t_act_mil) = 0;
    ZS_U8(obd_c4f3) = 1;
}

void Calc_TAst_OBD(void)
{
    if (TST(lv_pl, 9) && ZS_U16(t_ast_obd) < 0xFFFF)
        ZS_U16(t_ast_obd)++;
    if (ZS_U8(obd_c4f4) >= 0x3B) {
        if (ZS_U16(t_dtc_clr) < 0xFFFF)
            ZS_U16(t_dtc_clr)++;
        ZS_U8(obd_c4f4) = 0;
    } else {
        ZS_U8(obd_c4f4)++;
    }
    if (!TST(can_fd58, 9) || !TST(obd_sf, 10))
        return;
    if ((obd_sf & 0xC000) && !TST(obd_sf, 12)) {
        if (ZS_U8(obd_c4f3) != 1) {
            mil_start();
            return;
        }
        if (++ZS_U8(obd_c4f2) <= 0x3B)
            return;
        ZS_U8(obd_c4f2) = 0;
        if (ZS_U16(t_act_mil) < 0xFFFF)
            ZS_U16(t_act_mil)++;
        return;
    }
    if (TST(obd_sf, 11)) {
        mil_start();
        return;
    }
    if (!TST(obd_sf, 12))
        ZS_U8(obd_c4f3) = 0;
}

void Reset_OBD_Stat(void)
{
    ZS_U8(ctr_wup_dtc_clr) = 0;
    ZS_U16(obd_d720) = 0;
    ZS_U16(obd_d722) = 0;
    ZS_U16(dist_dtc_clr) = 0;
    _putbit(0, lv_maf_trim, 1);
    ZS_U16(t_dtc_clr) = 0;
    ZS_U8(obd_c4f4) = 0;
    ZS_U16(t_act_mil) = 0;
    ZS_U8(obd_c4f2) = 0;
    ZS_U8(obd_c4f3) = 1;
}

void Restore_OBD_Stat(void)
{
    if (TST(can_fd58, 2) || NVM_U16(0x1CC) != nvm_sum(0x1C2, 0x0A)) {
        Reset_OBD_Stat();
        return;
    }
    ZS_U8(ctr_wup_dtc_clr) = NVM_U8(0x1CA);
    ZS_U16(obd_d720) = NVM_U16(0x1C2);
    ZS_U16(obd_d722) = NVM_U16(0x1C4);
    ZS_U16(dist_dtc_clr) = ZS_U16(obd_d722);
    ZS_U16(t_act_mil) = NVM_U16(0x1C6);
    ZS_U8(obd_c4f3) = NVM_U8(0x1CB);
    ZS_U16(t_dtc_clr) = NVM_U16(0x1C8);
}

void NVM_Save_s1c2(void)
{
    volatile unsigned sum;

    nvm_write(0x1CA, ctr_wup_dtc_clr__addr, 1);
    nvm_write(0x1C2, obd_d720__addr, 4);
    nvm_write(0x1C6, t_act_mil__addr, 2);
    nvm_write(0x1CB, obd_c4f3__addr, 1);
    nvm_write(0x1C8, t_dtc_clr__addr, 2);
    sum = nvm_sum(0x1C2, 0x0A);
    nvm_write(0x1CC, (unsigned)&sum, 2);
}

void Inc_Ctr_Wup_DTC_Clr(void)
{
    if (ZS_U8(ctr_wup_dtc_clr) < 0xFF)
        ZS_U8(ctr_wup_dtc_clr)++;
}

/* the speed sensor's pulse count, through its measurement record */
#define PULSES (*(unsigned *)((unsigned *)ZS_U16(p_vs_meas))[2])

void Set_lv_maf_trim_e31a(void)
{
    if (!TST(can_fd58, 9) || ZS_U8(conf_vs) == 3) {
        _putbit(0, lv_maf_trim, 1);
    } else if (!TST(lv_maf_trim, 1)) {
        ZS_U16(lv_maf_d726) = PULSES;
        _putbit(1, lv_maf_trim, 1);
    } else {
        unsigned pulses = PULSES, d = pulses - ZS_U16(lv_maf_d726);
        unsigned long dist;

        ZS_U16(lv_maf_d724) = d;
        ZS_U16(lv_maf_d726) = pulses;
        dist = Sat_Add_U32((unsigned long)ZS_U16(obd_d722) << 16 | ZS_U16(obd_d720),
                           Div_U32_U16_Round32((unsigned long)d << 16, ZS_U16(vs_fac)));
        ZS_U16(obd_d720) = (unsigned)dist;
        ZS_U16(obd_d722) = (unsigned)(dist >> 16);
    }
    ZS_U16(dist_dtc_clr) = ZS_U16(obd_d722);
}
