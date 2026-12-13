/*
 * Small parts of the bootloader's KWP layer: the receive buffer's reset, the
 * P2 timer's tick, the positive and negative response's header, and the
 * service table a session selects.
 *
 * The receive buffer is 0E559H (after the SID byte 0E558H), FFh long. The
 * response header (ISO 14230): the format byte (0E76AH; its top two bits the
 * address mode, reset to 80H when any is set), the length in it up to 3FH or
 * in the extra length byte (0E76DH, bl_prog_comm_flags bit 8 says which);
 * the target and source addresses (0E76BH, 0E76CH): the response goes to the
 * request's source, from 11H, this ECU's address. (These two were named a
 * "state timer" before.)
 *
 * All far. Callers read nothing afterwards but registers that the code after
 * the call sets itself or the indirect calls further on (tools/callers.py's
 * assumption). The negative response is BL_KWP_Build_NegResponse here: the
 * application's CCP_Send_CRM (comm_build.c) was named KWP_Build_NegResponse
 * too, and the bootloader's C names reach it through boot_syms.inc.
 * KWP_SelectServiceTable is only in page 0's table (20EH), which nothing
 * reads; it returns a transport's service table (604H, CAN, for 2; 610H,
 * K-Line, for 3: not session tables) in
 * R4:R5 as the assembly did (that also left it in R14:R15).
 */
#include <c166.h>
#include "zone_syms.h"
#include "kwp_ids.h"
#include "bsw/boot.h"

void KWP_P2Timer_Tick(void) __asm__("KWP_P2TIMER_TICK");
unsigned long KWP_SelectServiceTable(unsigned long session) __asm__("KWP_SELECTSERVICETABLE");

#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define RESP_PHASE    B(0xE780U)
#define PCI           B(0xE76AU)
#define LEN_EXT       B(0xE76DU)
#define HDR_SRC       B(0xE76CU)       /* kwp_hdr_src: the header's source address */
#define HDR_TGT       B(0xE76BU)       /* kwp_hdr_tgt: the header's target address */
#define RXBUF         0xE559U

static void rx_reset(void)
{
    W(kwp_req_ptr__addr) = RXBUF;
    W(kwp_buf_base__addr) = RXBUF;
    W(kwp_buf_limit__addr) = 0xFF;
}

void KWP_RxBuf_Reset_ClrFd04(void)
{
    rx_reset();
    kwp_prog_flags = 0;
}

void KWP_RxBuf_Reset_ClrFd02(void)
{
    rx_reset();
    bl_prog_comm_flags = 0;
}

/* from 0 when bit 9 asks, then up to 0FFEEH */
void KWP_P2Timer_Tick(void)
{
    if (_getbit(kwp_comms_flags, 9)) {
        W(kwp_timing_counter__addr) = 0;
        _putbit(0, kwp_comms_flags, 9);
    }
    if (W(kwp_timing_counter__addr) < 0xFFEE)
        W(kwp_timing_counter__addr)++;
}

/* the response's addresses: to the request's source, from 11H (this ECU) */
static void resp_addresses(void)
{
    HDR_TGT = HDR_SRC;
    HDR_SRC = 0x11;
}

/* 7FH, the request's SID, the code */
void BL_KWP_Build_NegResponse(void)
{
    unsigned char *buf = (unsigned char *)W(kwp_buf_base__addr);

    B(bl_kwp_sid__addr) = KWP_SID_0x7F_NEGATIVE_RESPONSE;
    buf[0] = B(kwp_req_sid__addr);
    buf[1] = B(kwp_nrc__addr);
    RESP_PHASE = 3;
    if (PCI & 0xC0)
        PCI = 0x80;
    PCI = (PCI & 0xC0) | RESP_PHASE;
    _putbit(0, bl_prog_comm_flags, 8);
    resp_addresses();
}

void KWP_Build_PosResponse(void)
{
    unsigned len = W(kwp_msg_len__addr);

    B(bl_kwp_sid__addr) = B(kwp_req_sid__addr) | KWP_RESPONSE_0x40_POSITIVE;
    if (PCI & 0xC0)
        PCI = 0x80;
    PCI &= 0xC0;
    if (len > 0x3F) {
        LEN_EXT = (unsigned char)len;
        _putbit(1, bl_prog_comm_flags, 8);
    } else {
        PCI |= (unsigned char)len;
        _putbit(0, bl_prog_comm_flags, 8);
    }
    resp_addresses();
}

unsigned long KWP_SelectServiceTable(unsigned long session)
{
    if (session == 2)
        return 0x0604;
    if (session == 3)
        return 0x0610;
    return 0;
}
