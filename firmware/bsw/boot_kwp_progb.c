/*
 * The bootloader's programming-session-B pieces: 20H StopDiagnosticSession
 * (comms table B) and SID 31H's routine 0FAH, which checks the MTOS loader
 * GKFlasher uploaded to RAM and runs it.
 *
 * 20H: the first call answers (kwp_comms_flags bit 13 set: the change
 * pending) with the standard timing (P3 5000, P2 37H) and the security
 * grant; the next, after the response went out, applies it: the K-line
 * back at the rate the table's descriptor at 28A0H asks for (the
 * bootloader's or, while the application runs, page 0's pointers at
 * 24AH/24EH), the timing bits cleared. Its callees get R15 as left (the
 * asm's leftovers are their callers').
 *
 * 0FAH: the image's header at 0C00CH against page 0's reference at 3FE8H
 * (6 bytes) and "MT"; a CRC-16 over 0C004H-0C008H's range (linear, from the
 * value at 0C012H) against 0C000H; then the application's hook (0A047AH,
 * not in the bootloader) and the loader's entry at 0C014H, which runs until
 * it returns. RL4: 0 run, 1 CRC wrong, 2 header wrong. The asm read the
 * range with page 0's rt_read_dword_far_r5r4 and set DPP0 back to 24H, its
 * value anyway.
 *
 * Far; callers read RL4 after the routine, nothing after 20H.
 */
#include <c166.h>
#include "zone_syms.h"

void KWP_BL_SID_20_StopDiagSession_progB(void) __asm__("KWP_BL_SID_20_STOPDIAGSESSION_PROGB");
unsigned char BL_Routine_VerifyAndRunMTOS(void) __asm__("BL_ROUTINE_VERIFYANDRUNMTOS");

/* elsewhere in the bootloader */
void KWP_SecAccess_GrantFromFlashFlags(void) __asm__("KWP_SECACCESS_GRANTFROMFLASHFLAGS");
unsigned long BL_Sub_8C778(unsigned, unsigned, unsigned) __asm__("BL_SUB_8C778");
unsigned long BL_Kline_SetBaudrate_Wrapper(unsigned, unsigned, unsigned) __asm__("BL_KLINE_SETBAUDRATE_WRAPPER");
void calculate_crc16_checksum(const unsigned char _huge *p, unsigned *crc) __asm__("CALCULATE_CRC16_CHECKSUM");

typedef void (*fn0)(void);
typedef unsigned long (*fn3l)(unsigned, unsigned, unsigned);

#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define FN(lin) (*(const unsigned long _huge *)(lin))
#define HB(lin) (*(const unsigned char _huge *)(lin))
#define HW(lin) (*(const unsigned _huge *)(lin))
#define IN_BOOT _getbit(bl_mode_status_flags, 5)

#define NRC       B(kwp_nrc__addr)
#define DRIVER_RDY B(0xE784U)           /* bl_flash_driver_ready */
#define RELOAD_LO W(0xE772U)            /* bl_kline_baud_reload */
#define RELOAD_HI W(0xE774U)

void KWP_BL_SID_20_StopDiagSession_progB(void)
{
    unsigned long r;

    if (!_getbit(kwp_comms_flags, 13)) {
        _putbit(0, kwp_comms_flags, 11);
        _putbit(0, bl_prog_comm_flags, 13);
        W(0xE54CU) = 5000;              /* P3 */
        B(0xE65FU) = 0x37;              /* P2 */
        B(0xE65CU) = 0;                 /* kwp_session_type_idx */
        KWP_SecAccess_GrantFromFlashFlags();
        _putbit(1, kwp_comms_flags, 13);
        NRC = 0;
        return;
    }
    B(0xE65EU) = 0x19;
    (void)DRIVER_RDY;                   /* both branches the same */
    if (IN_BOOT)
        r = BL_Sub_8C778(0, 0x28A0, 0);
    else
        r = ((fn3l)FN(0x0024AUL))(0, 0x28A0, 0);
    RELOAD_LO = (unsigned)r;
    RELOAD_HI = (unsigned)(r >> 16);
    if (IN_BOOT)
        BL_Kline_SetBaudrate_Wrapper(0, RELOAD_LO, RELOAD_HI);
    else
        ((fn3l)FN(0x0024EUL))(0, RELOAD_LO, RELOAD_HI);
    _putbit(0, kwp_comms_flags, 12);
    _putbit(0, kwp_comms_flags, 13);
}

unsigned char BL_Routine_VerifyAndRunMTOS(void)
{
    unsigned i, crc;
    unsigned long p, end;

    for (i = 0; i < 6; i++)
        if (HB(0x03FE8UL + i) != HB(0x0C00CUL + i))
            return 2;
    if (HB(0x0C012UL) != 'M' || HB(0x0C013UL) != 'T')
        return 2;
    crc = W(0xC012U);
    p = (unsigned long)HW(0x0C006UL) << 16 | HW(0x0C004UL);
    for (;;) {
        end = (unsigned long)HW(0x0C00AUL) << 16 | HW(0x0C008UL);
        if (p > end)
            break;
        calculate_crc16_checksum((const unsigned char _huge *)p, &crc);
        p++;
    }
    if (crc != HW(0x0C000UL))
        return 1;
    if (!IN_BOOT)
        ((fn0)FN(0xA047AUL))();
    ((fn0)0x0000C014UL)();
    return 0;
}
