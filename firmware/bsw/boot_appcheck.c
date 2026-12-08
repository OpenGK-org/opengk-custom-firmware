/*
 * What tells the bootloader whether an application is there to start
 * (BL_validate_app_launch_or_download, cstart, the erase and verify routines).
 *
 * The program zone's header (0A0000H: 4890H 4224H) and the application's
 * signature (09FFF0H: 2442H 9048H): 1 there, 2 erased (FFFFh FFFFh), else 0.
 *
 * The redundant blocks: three blocks, each stored three times in a row
 * (page 0 at 3FE8H, 8 bytes; and where the application's pointers at
 * 0A049AH and 0A04BEH say, 12 and 16 bytes), copied to RAM at 0C000H,
 * 0C010H and 0C020H when two copies agree; then the first two compared with
 * their mirrors 10H further on, bytes chosen by a mask (R12, R13 of the
 * caller). The result: bits 0-2 a block unreadable (or its pointer erased),
 * bits 3/4 a mismatch, 20H for all good.
 *
 * All near (RET), called with CALLA from the bootloader's segment. Callers
 * read RL4; cstart keeps its self-test result in R15 across the header check
 * (and the erase routine its R15 across both), which the code below doesn't
 * touch: the difftest checks R15 is preserved.
 */
#include <c166.h>

unsigned char _near Compare_start_of_PRG_zone_to_hardcoded_values_rets_bool_rl4(void)
    __asm__("COMPARE_START_OF_PRG_ZONE_TO_HARDCODED_VALUES_RETS_BOOL_RL4");
unsigned char _near BL_check_app_signature_09fff0(void) __asm__("BL_CHECK_APP_SIGNATURE_09FFF0");
unsigned char _near BL_read_triple_redundant_block(const unsigned char _huge *src, unsigned char *dst,
                                                   unsigned len) __asm__("BL_READ_TRIPLE_REDUNDANT_BLOCK");
unsigned char _near BL_compare_block_mirror_masked(const unsigned char *p, unsigned n, unsigned mask)
    __asm__("BL_COMPARE_BLOCK_MIRROR_MASKED");
unsigned char _near BL_load_verify_redundant_blocks(unsigned mask1, unsigned mask2)
    __asm__("BL_LOAD_VERIFY_REDUNDANT_BLOCKS");

#define HW(a) (*(const unsigned _huge *)(a))
#define HL(a) (*(const unsigned long _huge *)(a))

static inline __attribute__((always_inline)) unsigned char mark(unsigned long at, unsigned lo, unsigned hi)
{
    unsigned a = HW(at), b = HW(at + 2);

    if (a == lo && b == hi)
        return 1;
    if (a == 0xFFFF && b == 0xFFFF)
        return 2;
    return 0;
}

unsigned char _near Compare_start_of_PRG_zone_to_hardcoded_values_rets_bool_rl4(void)
{
    return mark(0xA0000UL, 0x4890, 0x4224);
}

unsigned char _near BL_check_app_signature_09fff0(void)
{
    return mark(0x9FFF0UL, 0x2442, 0x9048);
}

/* copy 0 against copy 2, then 0 against 1, then 1 against 2; 1 when one pair
   agrees in all len bytes (len and the copies' offset count in a byte) */
unsigned char _near BL_read_triple_redundant_block(const unsigned char _huge *src, unsigned char *dst,
                                                   unsigned len)
{
    unsigned char n = (unsigned char)len, k = 0, attempt = 1;
    unsigned other = len;

    while (attempt < 4) {
        if (src[(unsigned char)other] == *src) {
            *dst++ = *src++;
            if (++k == n)
                return 1;
        } else {
            attempt++;
            dst -= k;
            src -= k;
            if (attempt == 2) {
                other = (unsigned)n << 1;
            } else {
                src += n;
                other = len;
            }
            k = 0;
        }
    }
    return 0;
}

/* p[i] against p[i + 10H] for the n (a byte) bytes whose mask bit (from bit
   15 down) is set: 1 when all agree */
unsigned char _near BL_compare_block_mirror_masked(const unsigned char *p, unsigned n, unsigned mask)
{
    unsigned char c;

    for (c = (unsigned char)n; c != 0; c--, mask <<= 1, p++)
        if ((mask & 0x8000) && p[0x10] != p[0])
            return 0;
    return 1;
}

#define BLK0 0x03FE8UL                  /* page 0 */
#define PTR1 HL(0xA049AUL)              /* the application's block pointers */
#define PTR2 HL(0xA04BEUL)
#define RAM0 ((unsigned char *)0xC000U)
#define RAM1 ((unsigned char *)0xC010U)
#define RAM2 ((unsigned char *)0xC020U)

unsigned char _near BL_load_verify_redundant_blocks(unsigned mask1, unsigned mask2)
{
    unsigned char r = 0;

    if (BL_read_triple_redundant_block((const unsigned char _huge *)BLK0, RAM0, 8) != 1)
        r = 1;
    if (PTR1 == 0xFFFFFFFFUL ||
        BL_read_triple_redundant_block((const unsigned char _huge *)PTR1, RAM1, 0x0C) != 1)
        r |= 2;
    if (PTR2 == 0xFFFFFFFFUL ||
        BL_read_triple_redundant_block((const unsigned char _huge *)PTR2, RAM2, 0x10) != 1)
        r |= 4;
    if (!(r & 3) && BL_compare_block_mirror_masked(RAM0, 8, mask1) != 1)
        r |= 8;
    if (!(r & 6) && BL_compare_block_mirror_masked(RAM1, 0x0C, mask2) != 1)
        r |= 0x10;
    return r ? r : 0x20;
}
