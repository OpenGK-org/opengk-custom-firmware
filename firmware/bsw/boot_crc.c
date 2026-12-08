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
