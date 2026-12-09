/*
 * calculate_crc16_checksum: one byte into a CRC-16 (reflected, polynomial
 * A001H: CRC-16/Modbus without its final step), the step every flash check
 * of the bootloader takes per byte: the background checks of the boot, ECU
 * and calibration areas (BL_Crc_Verify_Step, which the application also
 * calls through page 0) and the check of an MTOS image in RAM before it runs
 * (BL_Routine_VerifyAndRunMTOS).
 *
 * Far, the byte's address in R12 (offset) / R13 (segment), the CRC's in R14
 * (near, DPP3: 0C17AH-0C17EH, or the caller's stack). The callers set
 * R12-R14 before every call and read neither those nor R4/R15 afterwards.
 */
#include <c166.h>
#include "zone_syms.h"

void calculate_crc16_checksum(const unsigned char _huge *p, unsigned *crc)
    __asm__("CALCULATE_CRC16_CHECKSUM");

void calculate_crc16_checksum(const unsigned char _huge *p, unsigned *crc)
{
    unsigned b = *p;
    unsigned c = *crc;
    unsigned i;

    for (i = 0; i < 8; i++) {
        c = ((c ^ b) & 1) ? (c >> 1) ^ 0xA001U : c >> 1;
        b >>= 1;
    }
    *crc = c;
}

/*
 * BL_Crc_Verify_Step: one step of the three background flash checks, by
 * crc_status (0E7B6H): the boot area (bit 12 start, 11 under way; zones in
 * page 0's table at 3EECH: expected CRC, count, start/end pairs; the CRC's
 * start at 3FE6H; result bits 13 done, 10 good, 13+14 no table), the ECU's
 * program blocks (bit 7 start, 6 under way; the image header at 0A0010H,
 * the CRC's start where 0A0496H points; result 8 done, 5 good, 8+9 none)
 * and the calibration (bit 2 start, 1 under way; its header at 097EE0H,
 * the start where 0A04BAH points; 3 done, 0 good, 3+4 none; an unset
 * header with 0A004CH = 0A8H counts as good). Each walk takes one byte a
 * call (0C184H, 0C180H, 0C188H the cursors, 0C17CH, 0C17AH, 0C17EH the
 * CRCs, 0C18FH-0C191H the zone indexes); the calibration's step returns.
 * The application's and calibration's tables are read as the asm read them,
 * near through DPP1 (4010H on: 0A0010H) and DPP2 (0BEE0H on: 097EE0H).
 *
 * Far; callers (the scheduler's, page 0's 27EH) read nothing it leaves.
 */
#define W(a)  (*(unsigned *)(a))
#define B(a)  (*(unsigned char *)(a))
#define HB(a) (*(const unsigned char _huge *)(a))
#define HW(a) (*(const unsigned _huge *)(a))
#define HL(a) (*(const unsigned long _huge *)(a))
/* page 0's table (EXTP #0: the offset wraps in the page) and the
   application's and calibration's (near, through DPP1/DPP2 as the asm read
   them: a zone index past the table reads on, past 0C000H into RAM) */
#define P0L(off) HL((unsigned long)((off) & 0x3FFFU))
#define NB(a)    (*(const unsigned char *)(a))
#define NW(a)    (*(const unsigned *)(a))
#define NL(a)    (*(const unsigned long *)(a))

#define CRC_STATUS W(0xE7B6U)
#define BOOT_ACC   0xC17CU
#define ECU_ACC    0xC17AU
#define CAL_ACC    0xC17EU
#define CUR(a)     (*(unsigned long *)(a))
#define BOOT_CUR   CUR(0xC184U)
#define ECU_CUR    CUR(0xC180U)
#define CAL_CUR    CUR(0xC188U)
#define BOOT_BLK   B(0xC18FU)
#define ECU_BLK    B(0xC190U)
#define CAL_BLK    B(0xC191U)

void BL_Crc_Verify_Step(void) __asm__("BL_CRC_VERIFY_STEP");

/* a CRC's start: the two bytes a far pointer points at */
static unsigned start_crc(unsigned ptr_at)
{
    const unsigned char _huge *p = (const unsigned char _huge *)NL(ptr_at);

    return p[0] + ((unsigned)p[1] << 8);
}

void BL_Crc_Verify_Step(void)
{
    /* the boot area */
    if (CRC_STATUS & 0x1000) {
        CRC_STATUS &= 0x83FF;
        if (P0L(0x3EF0U) == 0xFFFFFFFFUL)
            CRC_STATUS |= 0x6000;
        else {
            BOOT_CUR = P0L(0x3EF0U);
            W(BOOT_ACC) = HW(0x03FE6UL);
            CRC_STATUS |= 0x0800;
            BOOT_BLK = 0;
        }
    } else if (CRC_STATUS & 0x0800) {
        if (BOOT_CUR <= P0L(0x3EF4U + ((unsigned)BOOT_BLK << 3))) {
            calculate_crc16_checksum((const unsigned char _huge *)BOOT_CUR, (unsigned *)BOOT_ACC);
            BOOT_CUR++;
        } else if (++BOOT_BLK < HB(0x03EEEUL))
            BOOT_CUR = P0L(0x3EF0U + ((unsigned)BOOT_BLK << 3));
        else if (W(BOOT_ACC) == HW(0x03EECUL))
            CRC_STATUS = (CRC_STATUS & 0xF7FF) | 0x2400;
        else
            CRC_STATUS = (CRC_STATUS & 0xF3FF) | 0x2000;
    }
    /* the ECU's program blocks */
    if (CRC_STATUS & 0x0080) {
        CRC_STATUS &= 0xFC1F;
        if (NL(0x4014U) == 0xFFFFFFFFUL)
            CRC_STATUS |= 0x0300;
        else {
            ECU_CUR = NL(0x4014U);
            W(ECU_ACC) = start_crc(0x4496U);
            CRC_STATUS |= 0x0040;
        }
        ECU_BLK = 0;
    } else if (CRC_STATUS & 0x0040) {
        if (ECU_CUR <= NL(0x4018U + ((unsigned)ECU_BLK << 3))) {
            calculate_crc16_checksum((const unsigned char _huge *)ECU_CUR, (unsigned *)ECU_ACC);
            ECU_CUR++;
        } else if (++ECU_BLK < NB(0x4012U))
            ECU_CUR = NL(0x4014U + ((unsigned)ECU_BLK << 3));
        else if (W(ECU_ACC) == NW(0x4010U))
            CRC_STATUS = (CRC_STATUS & 0xFFBF) | 0x0120;
        else
            CRC_STATUS = (CRC_STATUS & 0xFF9F) | 0x0100;
    }
    /* the calibration */
    if (CRC_STATUS & 0x0004) {
        CRC_STATUS &= 0xFFE0;
        if (NL(0xBEE4U) == 0xFFFFFFFFUL)
            CRC_STATUS |= 0x0018;
        else if (NW(0xBEFEU) == 0xFFFF)
            CRC_STATUS |= NB(0x404CU) == 0xA8 ? 0x0009 : 0x0008;
        else {
            CAL_CUR = NL(0xBEE4U);
            W(CAL_ACC) = start_crc(0x44BAU);
            CRC_STATUS |= 0x0002;
        }
        CAL_BLK = 0;
        return;
    }
    if (!(CRC_STATUS & 0x0002))
        return;
    if (CAL_CUR <= NL(0xBEE8U + ((unsigned)CAL_BLK << 3))) {
        calculate_crc16_checksum((const unsigned char _huge *)CAL_CUR, (unsigned *)CAL_ACC);
        CAL_CUR++;
    } else if (++CAL_BLK < NB(0xBEE2U))
        CAL_CUR = NL(0xBEE4U + ((unsigned)CAL_BLK << 3));
    else if (W(CAL_ACC) == NW(0xBEE0U))
        CRC_STATUS = (CRC_STATUS & 0xFFFD) | 0x0009;
    else
        CRC_STATUS = (CRC_STATUS & 0xFFFC) | 0x0008;
}
