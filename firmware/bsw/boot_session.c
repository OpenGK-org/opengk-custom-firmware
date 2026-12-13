/*
 * Session and routine helpers of the bootloader: Timer 1's set-up, entering
 * the programming session, a finished transfer, the routines' session check,
 * a service's permission against the unlocked levels, and the CAN receive
 * buffer's 8-byte copy.
 *
 * The programming state (0E7C1H): 1 entered, 2 downloading; its download
 * substate at 0E7C4H, the download range's class (bl_dl_area) at 0C18DH, bl_entry_refused at 0E7C3H.
 *
 * Timer1_Init, Transfer_Finalize and RamMirror_Copy8 are near (RET); the
 * others far. KWP_Check_ServicePermission is also the application's (through
 * boot_syms.inc, comm_permission.a66), which calls a service handler through
 * a pointer next with the R12/R13 it passed: the C leaves them alone, as the
 * assembly did (the difftest checks). Callers read RL4 after the routine
 * check and Transfer_Finalize, nothing else.
 *
 * BL_Adc_Poll_Accumulate stays in assembly: it keeps R5, and the main loop
 * reaches a MUL R5,R0 (in KWP_Session_Tick, behind erased words the bootloader
 * runs through at 08D7D2H) without setting it.
 */
#include <c166.h>
#include <reg167.h>
#include "zone_syms.h"
#include "kwp_ids.h"
#include "bsw/boot.h"
#include "bsw/boot_page.h"

void _near BL_Timer1_Init(void) __asm__("BL_TIMER1_INIT");
void KWP_Check_ServicePermission(unsigned off, unsigned page) __asm__("KWP_CHECK_SERVICEPERMISSION");

#define B(a) (*(unsigned char *)(a))
#define PROG_STATE   B(0xE7C1U)
#define DL_SUBSTATE  B(0xE7C4U)
#define DL_AREA      B(0xC18DU)         /* bl_dl_area */
#define E7C3         B(bl_entry_refused__addr)
#define SESSION      B(kwp_session_state__addr)
#define SESSION_IDX  B(kwp_session_type_idx__addr)

/* T1 free-running from 0, its interrupt off */
void _near BL_Timer1_Init(void)
{
    T1REL = 0;
    T1IC = 0;
    T01CON = (T01CON & 0x00FF) | 0x4400;
}

void BL_EnterProgrammingSession(void)
{
    DL_SUBSTATE = 0;
    PROG_STATE = 1;
    DL_AREA = 0;
    E7C3 = 1;
}

/* 5 when a download was under way, else 0 */
unsigned char _near BL_Transfer_Finalize(void)
{
    if (PROG_STATE != 2)
        return 0;
    DL_SUBSTATE = 0;
    return 5;
}

/* 1 when the session is active (bit 1: idx is p2; else bit 2: idx is p3),
   comparing low bytes */
unsigned char BL_CheckRoutinePreconditions(unsigned idx, unsigned p2, unsigned p3)
{
    if (SESSION & 2)
        return (unsigned char)idx == (unsigned char)p2;
    if (SESSION & 4)
        return (unsigned char)idx == (unsigned char)p3;
    return 0;
}

/* the service's permission bits for the session (the table at page:off, a
   byte per session): none 80H, none of them unlocked 33H, else 0 */
void KWP_Check_ServicePermission(unsigned off, unsigned page)
{
    unsigned a = off + SESSION_IDX;
    unsigned char p = page_byte(page, a) & 7;

    if (p == 0)
        B(kwp_nrc__addr) = KWP_NRC_0x80_NOT_IN_ACTIVE_SESSION;
    else if (p & ZS_U8(secacc_unlocked_bits))
        B(kwp_nrc__addr) = 0;
    else
        B(kwp_nrc__addr) = KWP_NRC_0x33_SECURITY_ACCESS_DENIED;
}

void _near BL_RamMirror_Copy8(unsigned char *dst, const unsigned char *src)
{
    unsigned char i;

    for (i = 0; i < 8; i++)
        dst[i] = src[i];
}
