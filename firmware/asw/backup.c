/*
 * The NVM backup of the adaptations (block 474H..4A1H, sum at 4A2H): the
 * roughness segment adaptation, altitude factor, idle throttle, lambda
 * adaptations and delay, catalyst diagnosis count, air-ratio reduction,
 * amplitude, idle torque, purge, ignition and lambda roughness memories,
 * cam reference and adaptation, the knock gains (47BH..47EH, kept where
 * their flags at 5D2H are set); each backed up only when it differs from
 * its initial value, and restored at start (or set to the initial values
 * when the block's sum is wrong or the reset request can_fd58 bit 2 is
 * set). And the DTC shadow table (ten 14-byte entries at 0CE00H, their
 * index and state pairs at 0CE8CH; block 3DAH..471H, sum at 472H). Replaces
 * backup.a66. The saves write their sums from a word on the user stack,
 * which the elevated write only records (bl_exec_src_ptr); where the C
 * keeps it may differ (compiler issue 36). Callers read no registers
 * afterwards (tools/callers.py).
 */
#include <c166.h>
#include "zone_syms.h"
#include "cal.h"
#include "rt.h"
#include "nvm.h"

void NVM_Save_s3da(void) __asm__("NVM_SAVE_S3DA");
void Backup_ER_Adapt_Seg(void) __asm__("BACKUP_ER_ADAPT_SEG");
void Backup_ER_Adapt(void) __asm__("BACKUP_ER_ADAPT");
void Init_DTC_Shadow_Table(void) __asm__("INIT_DTC_SHADOW_TABLE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define SHADOW ((unsigned char *)0xCE00)               /* ten 14-byte entries */
#define SH_IDX(i) (*(unsigned char *)(0xCE8C + 2 * (i)))
#define SH_ST(i) (*(unsigned char *)(0xCE8D + 2 * (i)))
#define SEG_BK ((unsigned *)seg_ad_mmv_backup_0___addr)
#define SEG_AD ((unsigned *)seg_ad_mmv_0___addr)
#define KNK_BK ((unsigned char *)knks_cmd_gain_ad_backup_0___addr)
#define KNK_AD ((unsigned char *)knks_cmd_gain_ad_0___addr)
#define W(n) ZS_U16(n)
#define B(n) ZS_U8(n)
#define ADDR(n) n##__addr

void NVM_Save_s3da(void)
{
    volatile unsigned sum;
    unsigned i;

    for (i = 0; i < 10; i++) {
        nvm_write(0x3DA + i, (unsigned)&SH_ST(i), 1);
        nvm_write(0x3E4 + 14 * i, (unsigned)&SHADOW[14 * SH_IDX(i)], 14);
        if (SH_ST(i) != 0xFF)
            B(diag_c35f) = i + 1;
    }
    nvm_write(0x470, ADDR(diag_c35f), 1);
    sum = nvm_sum(0x3DA, 0x98);
    nvm_write(0x472, (unsigned)&sum, 2);
}

void Backup_ER_Adapt_Seg(void)
{
    unsigned i;

    if (!TST(can_fd58, 2) && nvm_sum(0x474, 0x2E) == NVM_U16(0x4A2)) {
        SEG_BK[0] = 0;
        SEG_BK[1] = NVM_U16(0x474);
        SEG_BK[2] = NVM_U16(0x476);
        SEG_BK[3] = NVM_U16(0x478);
        W(fac_thd_ad_er_backup) = NVM_U16(0x494);
        B(maf_fac_alti_mmv_backup) = NVM_U8(0x47A);
        W(tps_ad_mmv_is_backup) = NVM_U16(0x480);
        W(ti_ad_add_mmv_1_backup) = NVM_U16(0x49A);
        W(ti_ad_fac_mmv_1_backup) = NVM_U16(0x49C);
        W(t_dly_i_ad_1_backup) = NVM_U16(0x49E);
        B(cat_diag_clc_1_backup) = NVM_U8(0x4A0);
        W(ar_red_ad_add_backup) = NVM_U16(0x482);
        W(ar_red_ad_fac_backup) = NVM_U16(0x484);
        W(amp_ad_backup) = NVM_U16(0x486);
        W(tq_dif_is_ad_backup) = NVM_U16(0x488);
        W(tq_dif_is_ad_conv_backup) = NVM_U16(0x48A);
        W(tq_dif_is_ad_acc_backup) = NVM_U16(0x48C);
        W(cppwm_ad_mem_backup) = NVM_U16(0x48E);
        B(iga_er_ad_mem_backup) = NVM_U8(0x490);
        W(lamb_er_ad_mem) = NVM_U16(0x492);     /* the memory itself, not its backup */
        W(cam_ref_ivvt_in_1_backup) = NVM_U16(0x496);
        W(cam_ad_ivvt_in_1_backup) = NVM_U16(0x498);
        for (i = 0; i < 4; i++)
            KNK_BK[i] = NVM_U8(0x47B + i);
    } else {
        for (i = 0; i < 4; i++)
            SEG_BK[i] = 0;
        B(maf_fac_alti_mmv_backup) = 0x80;
        W(ti_ad_add_mmv_1_backup) = 0;
        W(ti_ad_fac_mmv_1_backup) = 0;
        W(t_dly_i_ad_1_backup) = 0;
        W(fac_thd_ad_er_backup) = c_crk_dif_max_er << 4;
        B(cat_diag_clc_1_backup) = 0;
        W(ar_red_ad_add_backup) = 0;
        W(ar_red_ad_fac_backup) = 0;
        W(amp_ad_backup) = c_amp_ini;
        W(tq_dif_is_ad_backup) = 0;
        W(tq_dif_is_ad_conv_backup) = 0;
        W(tq_dif_is_ad_acc_backup) = 0;
        W(cppwm_ad_mem_backup) = 0;
        B(iga_er_ad_mem_backup) = 0;
        W(lamb_er_ad_mem_backup) = 0;
        W(cam_ref_ivvt_in_1_backup) = 0;
        W(cam_ad_ivvt_in_1_backup) = 0;
        for (i = 0; i < 4; i++)
            KNK_BK[i] = 0;
    }
    B(g_c362) = 4;                              /* the assembly's loop counter */
}

/* the backup takes the value when it is not the initial one */
#define KEEP_W(src, dst, ini) do { if (W(src) != (ini)) W(dst) = W(src); } while (0)
#define KEEP_B(src, dst, ini) do { if (B(src) != (ini)) B(dst) = B(src); } while (0)

static void keep_fac_thd(void)
{
    KEEP_W(fac_thd_ad_er, fac_thd_ad_er_backup, (unsigned)(c_crk_dif_max_er << 4));
}

void Backup_ER_Adapt(void)
{
    volatile unsigned sum;
    unsigned i;

    for (i = 0; i < 4; i++)
        if (SEG_AD[i] != 0)
            SEG_BK[i] = SEG_AD[i];
    nvm_write(0x474, ADDR(seg_ad_mmv_backup_1_), 6);
    keep_fac_thd();
    KEEP_B(maf_fac_alti_mmv, maf_fac_alti_mmv_backup, 0x80);
    nvm_write(0x47A, ADDR(maf_fac_alti_mmv_backup), 1);
    nvm_write(0x480, ADDR(tps_ad_mmv_is), 2);
    KEEP_W(lam_bank_1_lam_up_ti_ad_add_mmv, ti_ad_add_mmv_1_backup, 0);
    nvm_write(0x49A, ADDR(ti_ad_add_mmv_1_backup), 2);
    KEEP_W(lam_bank_1_lam_up_ti_ad_fac_mmv, ti_ad_fac_mmv_1_backup, 0);
    nvm_write(0x49C, ADDR(ti_ad_fac_mmv_1_backup), 2);
    KEEP_W(lam_bank_1_lam_dly_t_dly_i_ad, t_dly_i_ad_1_backup, 0);
    nvm_write(0x49E, ADDR(t_dly_i_ad_1_backup), 2);
    keep_fac_thd();
    nvm_write(0x494, ADDR(fac_thd_ad_er_backup), 2);
    KEEP_B(lam_bank_1_cat_eff_struct_cat_diag_clc, cat_diag_clc_1_backup, 0);
    nvm_write(0x4A0, ADDR(cat_diag_clc_1_backup), 1);
    KEEP_W(ar_red_ad_add, ar_red_ad_add_backup, 0);
    nvm_write(0x482, ADDR(ar_red_ad_add_backup), 2);
    KEEP_W(ar_red_ad_fac, ar_red_ad_fac_backup, 0);
    nvm_write(0x484, ADDR(ar_red_ad_fac_backup), 2);
    KEEP_W(amp_ad, amp_ad_backup, c_amp_ini);
    nvm_write(0x486, ADDR(amp_ad_backup), 2);
    KEEP_W(tq_dif_is_ad, tq_dif_is_ad_backup, 0);
    nvm_write(0x488, ADDR(tq_dif_is_ad_backup), 2);
    KEEP_W(tq_dif_is_ad_conv, tq_dif_is_ad_conv_backup, 0);
    nvm_write(0x48A, ADDR(tq_dif_is_ad_conv_backup), 2);
    KEEP_W(tq_dif_is_ad_acc, tq_dif_is_ad_acc_backup, 0);
    nvm_write(0x48C, ADDR(tq_dif_is_ad_acc_backup), 2);
    KEEP_W(cppwm_ad_mem, cppwm_ad_mem_backup, 0);
    nvm_write(0x48E, ADDR(cppwm_ad_mem_backup), 2);
    KEEP_B(iga_er_ad_mem, iga_er_ad_mem_backup, 0);
    nvm_write(0x490, ADDR(iga_er_ad_mem_backup), 1);
    KEEP_W(lamb_er_ad_mem, lamb_er_ad_mem_backup, 0);
    nvm_write(0x492, ADDR(lamb_er_ad_mem_backup), 2);
    KEEP_W(cam_ref_ivvt_in_1, cam_ref_ivvt_in_1_backup, 0);
    nvm_write(0x496, ADDR(cam_ref_ivvt_in_1_backup), 2);
    KEEP_W(cam_ad_ivvt_in_1, cam_ad_ivvt_in_1_backup, 0);
    nvm_write(0x498, ADDR(cam_ad_ivvt_in_1_backup), 2);
    for (i = 0; i < 4; i++)
        if (NVM_U8(0x5D2 + i) != 0)
            KNK_BK[i] = KNK_AD[i];
    nvm_write(0x47B, ADDR(knks_cmd_gain_ad_backup_0_), 4);
    sum = nvm_sum(0x474, 0x2E);
    nvm_write(0x4A2, (unsigned)&sum, 2);
}

void Init_DTC_Shadow_Table(void)
{
    unsigned i, j;

    B(diag_c35f) = 0;
    for (i = 0; i < 10; i++) {
        SH_IDX(i) = i;
        SH_ST(i) = 0xFF;
        for (j = 0; j < 14; j++)
            SHADOW[14 * SH_IDX(i) + j] = 0;
    }
}
