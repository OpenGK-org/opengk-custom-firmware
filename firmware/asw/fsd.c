/*
 * Fuel system diagnosis: the lean/rich adaptation monitor on bank 1
 * (lv_inh_fsd_cp, state_cat_diag bits 9..12, the sums in the bank
 * structure at p_lam_bank1 + 1BEH..1C6H), the engine-stop counter and the
 * OBD completion reset. Replaces fsd.a66. The assembly's BCMP/JMPR cc_NV
 * tests the OR of the two bits. Callers read no registers afterwards
 * (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"

void Calc_Inh_FSD_CP(void) __asm__("CALC_INH_FSD_CP");
void Calc_Ctr_Stop_FSD(void) __asm__("CALC_CTR_STOP_FSD");
void Calc_FSD_OBD2_Ratio(void) __asm__("CALC_FSD_OBD2_RATIO");
void Calc_Ctr_Stop_FSD_2(void) __asm__("CALC_CTR_STOP_FSD_2");
void Check_N_Window(unsigned p) __asm__("CHECK_N_WINDOW");
void Eval_DTC_Status(unsigned bit) __asm__("EVAL_DTC_STATUS");
void Diag_DTC_dd2c8(void) __asm__("DIAG_DTC_DD2C8");
void DTC_Update_Immediate(unsigned rec, unsigned dtc) __asm__("DTC_UPDATE_IMMEDIATE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define inh lv_inh_fsd_cp
#define cat state_cat_diag
#define ticks ZS_U8(g_c253)

/* the bank 1 structure (p_lam_bank1, read once on entry as the assembly
   kept it in R7): words at byte offsets, the countdown a byte */
#define B16(k) (*(unsigned *)(bank + (k)))
#define B8(k)  (*(unsigned char *)(bank + (k)))
#define T_MAX   0x1BE
#define T_MIN   0x1C0
#define T_RST   0x1C2
#define T_DIV   0x1C4
#define T_OK    0x1C6

/* the stop counter less its oil temperature decrement */
static unsigned stop_dec(void)
{
    Get_Byte_Y_Axis(CAL_AT(ldp_toil_max__stop_dec_fsd), toil_max);
    return sub_r12_13_ret_r4(ctr_stop_fsd, (unsigned char)Read_Byte_Far(CAL_AT(id_stop_dec_fsd__toil_max)));
}

/* a fault found (lean or rich): its DTC */
static void report(void)
{
    if (!TST(lv_cam_ad_di_ivvt, 9))
        Eval_DTC_Status(0x24);
    Diag_DTC_dd2c8();
}

static void monitor(unsigned bank)
{
    int dev;

    _putbit(1, cat, 9);
    dev = Sat_Add_S16(*(int *)(bank + 0x0A), *(int *)(bank + 0x1A)) >> 1;
    if (n_32 > c_n_min_ti_ad_fsd && ZS_U8(lv_iga_cc2b) > c_maf_min_ti_ad_fsd)
        dev = Sat_Add_S16(dev, *(int *)(bank + 0x1E));

    if (dev >= c_lam_max_fsd) {
        _putbit(1, cat, 10);
        _putbit(0, cat, 11);
        B16(T_MAX)++;
        if (!TST(inh, 7))
            Check_N_Window(0xC952);
        if (B16(T_MAX) > c_t_sum_max_max_fsd &&
            (int)B16(0x1A) > (int)(c_ti_ad_fac_max_fsd - 0x8000U)) {
            _putbit(1, inh, 7);
            _putbit(1, inh, 5);
            _putbit(0, inh, 4);
            report();
        }
    } else if (ctr_stop_fsd_new >= c_stop_max_fsd) {
        /* too soon after a start */
    } else if (dev <= c_lam_min_fsd) {
        _putbit(0, cat, 10);
        _putbit(1, cat, 11);
        B16(T_MIN)++;
        if (!TST(inh, 7))
            Check_N_Window(0xC952);
        if (B16(T_MIN) > c_t_sum_min_max_fsd &&
            (int)B16(0x1A) < (int)(c_ti_ad_fac_min_fsd - 0x8000U)) {
            _putbit(1, inh, 7);
            _putbit(1, inh, 4);
            _putbit(0, inh, 5);
            report();
        }
    } else if (!TST(lv_cps_err, 4)) {
        unsigned t;

        _putbit(0, cat, 10);
        _putbit(0, cat, 11);
        t = c_t_sum_max_max_fsd > c_t_sum_min_max_fsd ? c_t_sum_max_max_fsd : c_t_sum_min_max_fsd;
        if (B16(T_OK) >= Add_r12_r13_Return_r4(t, 0x9C4)) {
            /* long enough in the window without a fault: passed */
            _putbit(0, inh, 4);
            _putbit(0, inh, 5);
            if (!TST(lv_cam_ad_di_ivvt, 9))
                Eval_DTC_Status(0x24);
            ZS_U8(lv_cps_d2c9) = 1;
            DTC_Update_Immediate(0xD2C8, 0x5546);
            _putbit(TST(dtc_status_work, 6), lv_cps_err, 4);
            if (ZS_U8(diag_d2d2) & 0x20)
                ZS_U16(dtc_st_grp_cp) &= 0xFFEF;
        } else {
            B16(T_OK)++;
        }
    }

    if (TST(lv_cps_err, 4))
        B16(T_OK) = 0;

    /* the sums restart every c_t_sum_rst_max_fsd x 50 calls once a
       deviation was seen */
    if (!TST(cat, 12)) {
        if (TST(cat, 11) || TST(cat, 10)) {
            _putbit(1, cat, 12);
            B16(T_RST) = c_t_sum_rst_max_fsd;
            B8(T_DIV) = 0x32;
        }
    } else if (B8(T_DIV) != 0) {
        B8(T_DIV)--;
    } else {
        B8(T_DIV) = 0x32;
        if (--B16(T_RST) == 0) {
            B16(T_MIN) = 0;
            B16(T_MAX) = 0;
            B16(T_RST) = c_t_sum_rst_max_fsd;
        }
    }
}

void Calc_Inh_FSD_CP(void)
{
    unsigned bank = ZS_U16(p_lam_bank1);

    if (!TST(inh, 1))
        return;
    if (!TST(obd_sf, 13)) {
        _putbit(0, inh, 4);
        _putbit(0, inh, 5);
        B16(T_OK) = 0;
        ticks = 0;
        return;
    }
    if (ticks >= 0x32) {
        ctr_stop_fsd_new = stop_dec();
        ticks = 1;
    } else {
        ticks++;
    }
    _putbit(!((cp_state == 4 && cl_mmv <= c_cl_mmv_max_fsd) || cp_state == 0 || cp_state == 1),
            inh, 6);
    if (TST(inh, 6) || !TST(state_lam_ctl, 0) || TST(lv_cat_diag_inh_1, 1)) {
        _putbit(0, cat, 9);
        _putbit(0, cat, 10);
        _putbit(0, cat, 11);
        return;
    }
    monitor(bank);
}

void Calc_Ctr_Stop_FSD(void)
{
    if (conf_cat_eff != 1 || TST(lv_cps_err, 4))
        return;
    Get_Byte_Y_Axis(CAL_AT(sst_tkw_st), tco_st);
    ctr_stop_fsd = Sat_Add_U8(ctr_stop_fsd, (unsigned char)Read_Byte_Far(CAL_AT(id_stop_inc_fsd__tco_st)));
}

void Calc_FSD_OBD2_Ratio(void)
{
    if (conf_cat_eff != 1)
        return;
    _putbit(0, inh, 7);
    lam_bank_1_fsd_obd2_struct_fsd_obd2_carrier = 0;
    cat &= 0xE1FF;
    lam_bank_1_fsd_obd2_struct_t_sum_rst_fsd = 0;
    lam_bank_1_fsd_obd2_struct_t_sum_max_fsd = 0;
    lam_bank_1_fsd_obd2_struct_t_sum_min_fsd = 0;
}

void Calc_Ctr_Stop_FSD_2(void)
{
    if (conf_cat_eff != 1 || TST(lv_cps_err, 4))
        return;
    ctr_stop_fsd = stop_dec();
}
