/*
 * A word or byte at page:offset (16 KB pages), the offset wrapping in its
 * page, as the bootloader's EXTP reads do.
 */
#ifndef BSW_BOOT_PAGE_H
#define BSW_BOOT_PAGE_H

#include <c166.h>

static inline unsigned page_word(unsigned page, unsigned off)
{
    return *(const unsigned _huge *)((unsigned long)page << 14 | (off & 0x3FFFU));
}

static inline unsigned char page_byte(unsigned page, unsigned off)
{
    return *(const unsigned char _huge *)((unsigned long)page << 14 | (off & 0x3FFFU));
}

#endif
