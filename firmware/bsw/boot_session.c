/*
 * Session and routine helpers of the bootloader: Timer 1's set-up, entering
 * the programming session, a finished transfer, the routines' session check,
 * a service's permission against the unlocked levels, and the CAN receive
 * buffer's 8-byte copy.
 *
 * The programming state (0E7C1H): 1 entered, 2 downloading; its download
 * substate at 0E7C4H, the MTOS driver's state at 0C18DH, kwp_e7c3 at 0E7C3H.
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

void _near BL_Timer1_Init(void) __asm__("BL_TIMER1_INIT");
void BL_EnterProgrammingSession(void) __asm__("BL_ENTERPROGRAMMINGSESSION");
unsigned char _near BL_Transfer_Finalize(void) __asm__("BL_TRANSFER_FINALIZE");
unsigned char BL_CheckRoutinePreconditions(unsigned idx, unsigned p2, unsigned p3)
    __asm__("BL_CHECKROUTINEPRECONDITIONS");
void KWP_Check_ServicePermission(unsigned off, unsigned page) __asm__("KWP_CHECK_SERVICEPERMISSION");
void _near BL_RamMirror_Copy8(unsigned char *dst, const unsigned char *src) __asm__("BL_RAMMIRROR_COPY8");

#define B(a) (*(unsigned char *)(a))
#define PROG_STATE   B(0xE7C1U)
#define DL_SUBSTATE  B(0xE7C4U)
#define MTOS_DRIVER  B(0xC18DU)
#define E7C3         B(0xE7C3U)
#define SESSION      B(0xE660U)         /* kwp_session_state */
#define SESSION_IDX  B(0xE65CU)         /* kwp_session_type_idx */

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
    MTOS_DRIVER = 0;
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
    unsigned char p = *(const unsigned char _huge *)((unsigned long)page << 14 | (a & 0x3FFFU)) & 7;

    if (p == 0)
        B(kwp_nrc__addr) = 0x80;
    else if (p & ZS_U8(secacc_unlocked_bits))
        B(kwp_nrc__addr) = 0;
    else
        B(kwp_nrc__addr) = 0x33;
}

void _near BL_RamMirror_Copy8(unsigned char *dst, const unsigned char *src)
{
    unsigned char i;

    for (i = 0; i < 8; i++)
        dst[i] = src[i];
}
