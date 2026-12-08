/*
 * The bootloader's K-line channel driver over ASC0: selecting a channel table
 * (mode, parity, baud rate from its configuration record), the baud rate's
 * reload value and what it achieves, the channel's status, the interrupt
 * hooks that call the channel's callbacks, ASC0's shut-down, and the
 * protocol-level helpers (the default baud rate, a byte sent once the
 * transmitter is free, the page-0 entries' thunks).
 *
 * A channel table (page:offset at 0E53EH:0E53CH, read with EXTP): a count
 * byte, then the configuration record's offset and page (+2, +4). The record:
 * +1 the mode byte (0-9, the data bits and stop bits of S0CON), +2 the parity
 * byte (below 2: none), +4 S0CON's base value, +6 the baud rate, and three
 * far callbacks (offset, segment): +8 a byte sent, +0CH a byte received,
 * +10H the channel operation. Every offset wraps in its page as the EXTP
 * reads of the assembly do.
 *
 * bl_mode_status_flags: bit 0 transmitter free, bit 1 a byte being sent,
 * bit 2 nothing received, bit 3 a receive error (cleared at set-up); bit 5
 * the bootloader's own routines (else the application's through page 0's
 * pointers, an indirect far call through ___c166_icall).
 *
 * The callbacks and the entries passed on get R12-R15 as the caller left
 * them (the assembly didn't touch them): those entries take all four and
 * pass them on, the others load only what they pass. BL_Kline_ASC0_Shutdown's
 * wait left PSW.USR0 as the last test's operand; nothing reads it (nothing
 * calls the shut-down at all).
 *
 * All far. BaudSelect returns the reload value in R4 (R5 left over in the
 * assembly; its wrapper's callers read neither).
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"

void BL_Kline_OnTxBufIrq(void) __asm__("BL_KLINE_ONTXBUFIRQ");
void BL_Kline_TxByte_Handler(unsigned, unsigned, unsigned, unsigned) __asm__("BL_KLINE_TXBYTE_HANDLER");
void BL_Kline_OnRxIrq(unsigned, unsigned, unsigned, unsigned) __asm__("BL_KLINE_ONRXIRQ");
void BL_Kline_ChannelOp(unsigned, unsigned, unsigned, unsigned) __asm__("?BL_KLINE_CHANNELOP");
unsigned long q_BL_Kline_BaudSelect(unsigned off, unsigned page) __asm__("Q_BL_KLINE_BAUDSELECT");
unsigned long BL_Kline_GetAchievableBaudrate(unsigned ch, unsigned lo, unsigned hi)
    __asm__("BL_KLINE_GETACHIEVABLEBAUDRATE");
unsigned long BL_Kline_GetChannelStatus(unsigned ch) __asm__("BL_KLINE_GETCHANNELSTATUS");
void BL_Kline_ASC0_Shutdown(void) __asm__("BL_KLINE_ASC0_SHUTDOWN");
unsigned BL_Kline_CalcBaudrateReload(unsigned long baud) __asm__("BL_KLINE_CALCBAUDRATERELOAD");
void BL_Kline_Service_Dispatch(unsigned, unsigned, unsigned, unsigned) __asm__("BL_KLINE_SERVICE_DISPATCH");
void BL_Kline_InitBaud_Default(void) __asm__("BL_KLINE_INITBAUD_DEFAULT");
void BL_Kline_SendByte_Blocking(unsigned b) __asm__("BL_KLINE_SENDBYTE_BLOCKING");
void q_BL_Kline_RxByte_ToBuf(unsigned ch, unsigned *buf) __asm__("Q_BL_KLINE_RXBYTE_TOBUF");
void q_BL_Kline_TxByte_FromBuf(unsigned ch, unsigned v) __asm__("Q_BL_KLINE_TXBYTE_FROMBUF");
void j_BL_Kline_KwpProtocol_SM(unsigned, unsigned, unsigned, unsigned) __asm__("J_BL_KLINE_KWPPROTOCOL_SM");
void BL_Stub_Empty_08c7f4(void) __asm__("BL_STUB_EMPTY_08C7F4");

/* elsewhere in the bootloader */
void BL_Kline_KwpProtocol_SM(unsigned, unsigned, unsigned, unsigned) __asm__("BL_KLINE_KWPPROTOCOL_SM");
void BL_Kline_RxByte_ToBuf(unsigned ch, unsigned *buf) __asm__("BL_KLINE_RXBYTE_TOBUF");
void BL_Kline_TxByte_FromBuf(unsigned ch, const unsigned *buf) __asm__("BL_KLINE_TXBYTE_FROMBUF");
unsigned long q_BL_Kline_GetChannelStatus(unsigned ch) __asm__("Q_BL_KLINE_GETCHANNELSTATUS");
unsigned long BL_Sub_8C778(unsigned, unsigned, unsigned) __asm__("BL_SUB_8C778");
unsigned long BL_Kline_SetBaudrate_Wrapper(unsigned, unsigned, unsigned) __asm__("BL_KLINE_SETBAUDRATE_WRAPPER");
/* page 0's 32/32 unsigned division (2014H) the assembly called, through
   bsw/boot_icall.a66's far label: C's own would be the runtime's ___udivsi3,
   which isn't linked */
unsigned long q_rt_udiv32(unsigned long n __attribute__((c166_regparam("R4"))),
                          unsigned long d __attribute__((c166_regparam("R10")))) __asm__("BL_UDIV32");

typedef void (*fn4)(unsigned, unsigned, unsigned, unsigned);
typedef unsigned long (*fn3l)(unsigned, unsigned, unsigned);
typedef unsigned long (*fn1l)(unsigned);
typedef void (*fn2)(unsigned, unsigned);

#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define FN(lin) (*(const unsigned long _huge *)(lin))
#define IN_BOOT _getbit(bl_mode_status_flags, 5)
#define FLAG(n) _getbit(bl_mode_status_flags, n)

#define TBL_OFF (*(unsigned *)0xE53CU)
#define TBL_PAG (*(unsigned *)0xE53EU)

/* a word or byte at page:offset, the offset wrapping in its page (EXTP) */
static unsigned pw(unsigned page, unsigned off)
{
    return *(const unsigned _huge *)((unsigned long)page << 14 | (off & 0x3FFFU));
}

static unsigned char pb(unsigned page, unsigned off)
{
    return *(const unsigned char _huge *)((unsigned long)page << 14 | (off & 0x3FFFU));
}

/* the selected channel's count byte, its configuration record's callback */
#define CHANNELS pb(TBL_PAG, TBL_OFF)

static inline __attribute__((always_inline)) unsigned long callback(unsigned at)
{
    unsigned off = pw(TBL_PAG, TBL_OFF + 2), page = pw(TBL_PAG, TBL_OFF + 4);

    return (unsigned long)pw(page, off + at + 2) << 16 | pw(page, off + at);
}

void BL_Kline_OnTxBufIrq(void)
{
    _putbit(1, bl_mode_status_flags, 0);
    _putbit(1, bl_mode_status_flags, 1);
}

void BL_Kline_TxByte_Handler(unsigned r12, unsigned r13, unsigned r14, unsigned r15)
{
    unsigned long f;

    _putbit(0, bl_mode_status_flags, 1);
    if ((f = callback(8)) != 0)
        ((fn4)f)(r12, r13, r14, r15);
}

void BL_Kline_OnRxIrq(unsigned r12, unsigned r13, unsigned r14, unsigned r15)
{
    unsigned long f;

    _putbit(0, bl_mode_status_flags, 2);
    if ((f = callback(0x0C)) != 0)
        ((fn4)f)(r12, r13, r14, r15);
}

void BL_Kline_ChannelOp(unsigned r12, unsigned r13, unsigned r14, unsigned r15)
{
    unsigned long f;

    if ((f = callback(0x10)) != 0)
        ((fn4)f)(r12, r13, r14, r15);
}

/* the channel table at page:off: TXD0 an output, S0CON from the record's
   base value, mode and parity, the four interrupt levels, the baud rate */
unsigned long q_BL_Kline_BaudSelect(unsigned off, unsigned page)
{
    unsigned rec = pw(page, off + 2), rpage = pw(page, off + 4);
    unsigned v, reload;

    P3 |= 0x0400;
    ODP3 &= ~0x0400;
    DP3 |= 0x0400;
    (void)S0RBUF;
    v = pw(rpage, rec + 4);
    switch (pb(rpage, rec + 1)) {       /* S0M: 1, 3, 4, 7; S0STP (bit 3) */
    case 0: v = (v & 0xFFF0) | 0x01; v &= ~8; break;
    case 1: v = (v & 0xFFF0) | 0x03; v &= ~8; break;
    case 3: v = (v & 0xFFF0) | 0x04; v &= ~8; break;
    case 4: v = (v & 0xFFF0) | 0x07; v &= ~8; break;
    case 5: v = (v & 0xFFF0) | 0x01 | 8; break;
    case 6: v = (v & 0xFFF0) | 0x03 | 8; break;
    case 7: v = (v & 0xFFF0) | 0x04 | 8; break;
    case 9: v = (v & 0xFFF0) | 0x07 | 8; break;
    default: break;                     /* 2, 8 and above 9: as it is */
    }
    if (pb(rpage, rec + 2) < 2)
        v &= ~8;
    else
        v |= 8;
    S0CON = v | 0x0010 | 0x8000;        /* receiver on, run */
    S0TBIC = (S0TBIC & 0xFF00) | 0x57;
    S0TIC = (S0TIC & 0xFF00) | 0x55;
    S0RIC = (S0RIC & 0xFF00) | 0x56;
    S0EIC = (S0EIC & 0xFF00) | 0x54;
    S0BG = reload = BL_Kline_CalcBaudrateReload(pw(rpage, rec + 6));
    _putbit(1, bl_mode_status_flags, 0);
    _putbit(0, bl_mode_status_flags, 1);
    _putbit(1, bl_mode_status_flags, 2);
    _putbit(0, bl_mode_status_flags, 3);
    TBL_OFF = off;
    TBL_PAG = page;
    return reload;
}

/* fCPU / 32 (S0BRS 0) or / 48 (S0BRS 1) */
static unsigned long base(void)
{
    return q_rt_udiv32(24000000UL, S0BRS ? 48 : 32);
}

/* the baud rate the reload value for lo:hi gives, 0 for a channel beyond the
   table's count */
unsigned long BL_Kline_GetAchievableBaudrate(unsigned ch, unsigned lo, unsigned hi)
{
    unsigned long b;

    if (ch >= CHANNELS)
        return 0;
    b = base();
    return q_rt_udiv32(b, (unsigned)(BL_Kline_CalcBaudrateReload((unsigned long)hi << 16 | lo) + 1));
}

/* bit 0 transmitter free, 1 nothing being sent, 2 nothing received, 3 no
   receive error, 4-6 S0CON's overrun, framing and parity errors */
unsigned long BL_Kline_GetChannelStatus(unsigned ch)
{
    unsigned s = 0;

    if (ch < CHANNELS) {
        if (FLAG(0))
            s |= 1;
        if (!FLAG(1))
            s |= 2;
        if (FLAG(2))
            s |= 4;
        if (!FLAG(3))
            s |= 8;
        if (S0OE)
            s |= 0x10;
        if (S0FE)
            s |= 0x20;
        if (S0PE)
            s |= 0x40;
    }
    return s;
}

/* once the transmitter is free: ASC0 off, its interrupts off and cleared */
void BL_Kline_ASC0_Shutdown(void)
{
    while (!FLAG(0) || FLAG(1))
        ;
    S0CON = 0;
    S0TIR = 0;
    S0TBIR = 0;
    S0RIR = 0;
    S0EIR = 0;
    S0TIE = 0;
    S0TBIE = 0;
    S0RIE = 0;
    S0EIE = 0;
    S0BG = 0;
    S0TBUF = 0;
    _putbit(1, bl_mode_status_flags, 0);
    _putbit(0, bl_mode_status_flags, 1);
    _putbit(1, bl_mode_status_flags, 2);
    _putbit(0, bl_mode_status_flags, 3);
}

/* S0BG for a baud rate: the base rate over it, rounded, 1-2000H, less one;
   0 for 0 */
unsigned BL_Kline_CalcBaudrateReload(unsigned long baud)
{
    unsigned long b, r;

    if (baud == 0)
        return 0;
    b = base();
    if (b > baud) {
        r = q_rt_udiv32(b + (baud >> 1), baud);
        if (r > 0x2000)
            r = 0x2000;
    } else
        r = 1;
    return (unsigned)r - 1;
}

void BL_Kline_Service_Dispatch(unsigned r12, unsigned r13, unsigned r14, unsigned r15)
{
    if (IN_BOOT)
        j_BL_Kline_KwpProtocol_SM(r12, r13, r14, r15);
    else
        ((fn4)FN(0x00236UL))(r12, r13, r14, r15);
}

/* the protocol's state reset, channel 0 at the baud rate 0F0H asks for */
void BL_Kline_InitBaud_Default(void)
{
    unsigned long r;

    bl_prog_comm_flags = 0;
    B(bl_kline_proto_state__addr) = 0;
    if (IN_BOOT)
        r = BL_Sub_8C778(0, 0xF0, 0);
    else
        r = ((fn3l)FN(0x0024AUL))(0, 0xF0, 0);
    W(bl_kline_baud_reload_lo__addr) = (unsigned)r;
    W(bl_kline_baud_reload_hi__addr) = (unsigned)(r >> 16);
    if (IN_BOOT)
        BL_Kline_SetBaudrate_Wrapper(0, W(bl_kline_baud_reload_lo__addr), W(bl_kline_baud_reload_hi__addr));
    else
        ((fn3l)FN(0x0024EUL))(0, W(bl_kline_baud_reload_lo__addr), W(bl_kline_baud_reload_hi__addr));
}

/* channel 0: wait for the transmitter (status bit 0), then send b's low byte */
void BL_Kline_SendByte_Blocking(unsigned b)
{
    unsigned long s;

    do {
        if (IN_BOOT)
            s = q_BL_Kline_GetChannelStatus(0);
        else
            s = ((fn1l)FN(0x00242UL))(0);
    } while (!(s & 1));
    if (IN_BOOT)
        q_BL_Kline_TxByte_FromBuf(0, (unsigned char)b);
    else
        ((fn2)FN(0x00256UL))(0, (unsigned char)b);
}

void q_BL_Kline_RxByte_ToBuf(unsigned ch, unsigned *buf)
{
    BL_Kline_RxByte_ToBuf(ch, buf);
}

void q_BL_Kline_TxByte_FromBuf(unsigned ch, unsigned v)
{
    BL_Kline_TxByte_FromBuf(ch, &v);
}

void j_BL_Kline_KwpProtocol_SM(unsigned r12, unsigned r13, unsigned r14, unsigned r15)
{
    BL_Kline_KwpProtocol_SM(r12, r13, r14, r15);
}

void BL_Stub_Empty_08c7f4(void)
{
}
