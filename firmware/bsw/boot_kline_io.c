/*
 * The bootloader's K-line UART (ASC0), polled: its set-up, a byte in and out
 * of a channel, and the channel's interrupt enables, with the wrappers the
 * protocol layer (and through it the application, page 0 at 246H/256H) calls.
 *
 * A channel is valid below the count byte the channel table starts with; the
 * table's page:offset at 0E53EH:0E53CH (EXTP). A byte read sets
 * bl_mode_status_flags bit 2. The enables' shadow byte (0E540H): bit 0 receive,
 * bit 1 transmit, bit 2 error.
 *
 * All far. Callers read R4 after RX_Byte, nothing else (the R5 and R12-R15
 * that tools/callers.py lists after the wrappers come from a shared return
 * and from the indirect calls further on).
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"

void BL_Kline_ASC0_Init(void) __asm__("BL_KLINE_ASC0_INIT");
void BL_Kline_TX_Byte(unsigned ch, unsigned v) __asm__("BL_KLINE_TX_BYTE");
unsigned BL_Kline_RX_Byte(unsigned ch) __asm__("BL_KLINE_RX_BYTE");
void BL_Kline_WriteSerialIrqEnables(unsigned ch, unsigned en) __asm__("BL_KLINE_WRITESERIALIRQENABLES");
void BL_Kline_SetRxIrqEnable(unsigned ch, unsigned on) __asm__("BL_KLINE_SETRXIRQENABLE");
void BL_Kline_SetErrIrqEnable(unsigned ch, unsigned on) __asm__("BL_KLINE_SETERRIRQENABLE");
void BL_Kline_RxByte_ToBuf(unsigned ch, unsigned *buf) __asm__("BL_KLINE_RXBYTE_TOBUF");
void BL_Kline_TxByte_FromBuf(unsigned ch, const unsigned *buf) __asm__("BL_KLINE_TXBYTE_FROMBUF");

#define TBL_OFF  (*(unsigned *)0xE53CU)
#define TBL_PAG  (*(unsigned *)0xE53EU)
#define SHADOW   (*(unsigned char *)0xE540U)
#define CHANNELS (*(const unsigned char _huge *)((unsigned long)TBL_PAG << 14 | (TBL_OFF & 0x3FFFU)))

void BL_Kline_ASC0_Init(void)
{
    _putbit(0, S0CON, 13);      /* S0BRS */
    S0BG = 0x0C34;              /* 10400 baud at 20 MHz */
    S0CON = 0x8011;             /* 8N1, receiver on, run */
    S0TBUF = 0;
    S0TIR = 0;                  /* the requests, then the enables: polled */
    S0TBIR = 0;
    S0RIR = 0;
    S0EIR = 0;
    S0TIE = 0;
    S0TBIE = 0;
    S0RIE = 0;
    S0EIE = 0;
}

void BL_Kline_TX_Byte(unsigned ch, unsigned v)
{
    if (ch < CHANNELS)
        S0TBUF = v;
}

unsigned BL_Kline_RX_Byte(unsigned ch)
{
    unsigned v = 0;

    if (ch < CHANNELS) {
        v = S0RBUF;
        _putbit(1, bl_mode_status_flags, 2);
    }
    return v;
}

/* en's low byte: bit 1 transmit, bit 0 receive, bit 2 error */
void BL_Kline_WriteSerialIrqEnables(unsigned ch, unsigned en)
{
    if (ch >= CHANNELS)
        return;
    S0TIE = (en & 2) != 0;
    S0RIE = (en & 1) != 0;
    S0EIE = (en & 4) != 0;
}

void BL_Kline_SetRxIrqEnable(unsigned ch, unsigned on)
{
    if ((unsigned char)on == 0)
        SHADOW &= 0xFE;
    else
        SHADOW |= 1;
    BL_Kline_WriteSerialIrqEnables(ch, SHADOW);
}

void BL_Kline_SetErrIrqEnable(unsigned ch, unsigned on)
{
    if ((unsigned char)on == 0)
        SHADOW &= 0xFB;
    else
        SHADOW |= 4;
    BL_Kline_WriteSerialIrqEnables(ch, SHADOW);
}

void BL_Kline_RxByte_ToBuf(unsigned ch, unsigned *buf)
{
    *buf = BL_Kline_RX_Byte(ch);
}

void BL_Kline_TxByte_FromBuf(unsigned ch, const unsigned *buf)
{
    BL_Kline_TX_Byte(ch, *buf);
}
