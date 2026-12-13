/*
 * The CCP (CAN Calibration Protocol 2.1) slave: CCP_Start (at start-up:
 * the resources available, ccp_res_avail; after a RESUME the DAQ lists
 * restarted and the event message FEH/20H sent) and CCP_Dispatch, the
 * command processor for the CRO the CAN layer copied to ccp_cro_cmd ..
 * ccp_cro_7 (its length ccp_cro_dlc). Before CONNECT (01H, station address
 * 0001H; ccp_connected) only CONNECT and TEST answer; then the commands
 * 01H-23H, each checking the CRO's length (31H too short) and, where it
 * needs one, the resource unlocked in ccp_prot_mask (CAL 01H, DAQ 02H,
 * PGM 40H; 33H access denied), 32H a parameter out of range, 36H a command
 * not supported (CLEAR_MEMORY, PROGRAM, MOVE, DIAG_SERVICE, PROGRAM_6),
 * 30H an unknown one. The DTO is ccp_dto_pid (FFH) .. ccp_dto_7, its
 * length ccp_dto_dlc (3 the return code and counter, up to 8 with data),
 * sent by the event 26H the shared tail queues (L_CC708). MTA0 is
 * ccp_mta0_lo/hi (a linear address, written through EXTS), MTA1
 * ccp_mta1_lo/hi; the DAQ lists' state at 0E50CH + 8 k, their ODTs from
 * the code flash's table at 4F56H + 6 k, SET_DAQ_PTR's pointer in
 * ccp_daq_ptr_list/_odt/_elem; GET_SEED's seed is a constant (CCP_Seed)
 * and UNLOCK takes any key (CAL only while bl_selftest bit 14 is clear); ACTION_SERVICE 12H-15H runs the programming
 * routines (the bootloader's program zone). Task_Queue_Requests queues the
 * scheduler's pending events.
 *
 * CCP_Dispatch is task 25H of the scheduler's table (0A22ACH) and becomes
 * a switch; the commands, which the table at 0A0FA8H still lists by
 * offset, are near functions using their own frame where the assembly
 * used the dispatcher's 8 bytes. All far otherwise. Callers read nothing
 * afterwards (tools/callers.py; CCP_Action_Service's "R13-R15 on entry"
 * is call_to_RSW_from_prog_zone's far call into the RSW window at
 * 082018H, which the tool can't follow and which only runs when the
 * external RSW EEPROM's signature matches). Replaces comm_cmd01.a66,
 * comm_flash.a66 and comm_flash_2.a66 to comm_flash_8.a66, which named
 * it the KWP flash services.
 */
#include "tables.h"
#include <c166.h>
#include "zone_syms.h"
#include "asw/asw.h"
#include "asw/comm/comm.h"
#include "asw/sys/sys.h"
#include "bits.h"
#include "ccp_ids.h"

void CCP_Dispatch(void) __asm__("CCP_DISPATCH");
void Task_Queue_Requests(void) __asm__("TASK_QUEUE_REQUESTS");
void _near CCP_Unknown_Cmd(void) __asm__("CCP_UNKNOWN_CMD");
void _near CCP_Connect(void) __asm__("CCP_CONNECT");
void _near CCP_Set_MTA(void) __asm__("CCP_SET_MTA");
void _near CCP_Action_Service(void) __asm__("CCP_ACTION_SERVICE");
#define CMD(n, l) void _near n(void) __asm__(l);
CMD(CCP_Dnload, "CCP_DNLOAD")
CMD(CCP_Upload, "CCP_UPLOAD")
CMD(CCP_Test, "CCP_TEST")
CMD(CCP_Start_Stop, "CCP_START_STOP")
CMD(CCP_Disconnect, "CCP_DISCONNECT")
CMD(CCP_Start_Stop_All, "CCP_START_STOP_ALL")
CMD(CCP_Get_Active_Cal_Page, "CCP_GET_ACTIVE_CAL_PAGE")
CMD(CCP_Set_S_Status, "CCP_SET_S_STATUS")
CMD(CCP_Get_S_Status, "CCP_GET_S_STATUS")
CMD(CCP_Build_Chksum, "CCP_BUILD_CHKSUM")
CMD(CCP_Short_Up, "CCP_SHORT_UP")
CMD(CCP_Clear_Memory, "CCP_CLEAR_MEMORY")
CMD(CCP_Select_Cal_Page, "CCP_SELECT_CAL_PAGE")
CMD(CCP_Get_Seed, "CCP_GET_SEED")
CMD(CCP_Unlock, "CCP_UNLOCK")
CMD(CCP_Get_DAQ_Size, "CCP_GET_DAQ_SIZE")
CMD(CCP_Set_DAQ_Ptr, "CCP_SET_DAQ_PTR")
CMD(CCP_Write_DAQ, "CCP_WRITE_DAQ")
CMD(CCP_Exchange_ID, "CCP_EXCHANGE_ID")
CMD(CCP_Program, "CCP_PROGRAM")
CMD(CCP_Move, "CCP_MOVE")
CMD(CCP_Get_Version, "CCP_GET_VERSION")
CMD(CCP_Diag_Service, "CCP_DIAG_SERVICE")
CMD(CCP_Program_6, "CCP_PROGRAM_6")
CMD(CCP_Dnload_6, "CCP_DNLOAD_6")

#define U8(n) ZS_U8(n)
#define U16(n) ZS_U16(n)
#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define DLC U8(ccp_cro_dlc)
#define NRC U8(ccp_dto_err)
#define STATUS U8(ccp_dto_dlc)
#define MASK U8(ccp_prot_mask)
#define BUF U8(ccp_cro_2)
#define D1 U8(ccp_cro_3)
#define D2 U8(ccp_cro_4)
#define D3 U8(ccp_cro_5)
#define D4 U8(ccp_cro_6)
#define D5 U8(ccp_cro_7)
#define LIST(k) B(0xE50CU + 8U * (k))
#define ODT_BASE(k) (*(const unsigned *)(ccp_odt_tab__near + 6U * (k)))  /* page 28H, DPP1 */
#define ODT_N(k) (*(const unsigned char *)((ccp_odt_tab__near + 0x2U) + 6U * (k)))
#define ODT_FIRST(k) (*(const unsigned char *)((ccp_odt_tab__near + 0x3U) + 6U * (k)))

/* MTA0, a linear address in two words */
#define DL ((unsigned long)U16(ccp_mta0_hi) << 16 | U16(ccp_mta0_lo))
static void set_dl(unsigned long a)
{
    U16(ccp_mta0_lo) = (unsigned)a;
    U16(ccp_mta0_hi) = (unsigned)(a >> 16);
}
#define AT(a) (*(unsigned char _huge *)(a))

/* the 32-bit values the request carries */
#define DATA2_5 ((unsigned long)D5 << 24 | (unsigned long)D4 << 16 | (unsigned)D3 << 8 | D2)
#define BUF_3 ((unsigned long)D3 << 24 | (unsigned long)D2 << 16 | (unsigned)D1 << 8 | BUF)

static inline __attribute__((always_inline)) void queue(unsigned char *q, unsigned char *wr, unsigned char *rd,
                                                     unsigned char e, unsigned flag)
{
    q[*wr] = e;
    *wr = (*wr + 1) & 0x1F;
    if (*wr == *rd) {
        sched_flags |= flag;
        *rd = (*rd + 1) & 0x1F;
    }
}
#define QUEUE_LO(e) queue((unsigned char *)tq_lo_ring__addr, (unsigned char *)tq_lo_wr__addr, \
                          (unsigned char *)tq_lo_rd__addr, e, 1U << 3)
#define QUEUE_HI(e) queue((unsigned char *)tq_hi_ring__addr, (unsigned char *)tq_hi_wr__addr, \
                          (unsigned char *)tq_hi_rd__addr, e, 1U << 1)

void CCP_Start(void)
{
    unsigned char i;

    U8(ccp_res_avail) = (U16(bl_selftest) & 0x4000) ? CCP_RES_0x02_DAQ : CCP_RES_0x01_CAL | CCP_RES_0x02_DAQ | CCP_RES_0x40_PGM;
    if (U8(ccp_resume) != 0) {
        U8(ccp_s_status) = 4;
        for (i = 0; i < 6; i++)
            if (LIST(i) == CCP_DAQ_0x03_RESUME)
                LIST(i) = CCP_DAQ_0x01_START;
        STATUS = 3;
        U8(ccp_dto_pid) = CCP_PID_0xFE_EVENT;
        NRC = CCP_ERR_0x20_COLD_START_REQUEST;
        U8(ccp_dto_ctr) = 0;
        U8(ccp_dto_7) = 0x55;
        U8(ccp_dto_6) = 0x55;
        U8(ccp_dto_5) = 0x55;
        U8(ccp_dto_4) = 0x55;
        U8(ccp_dto_3) = 0x55;
        if (!TST(kwp_prog_flags, 8))
            QUEUE_HI(0x26);
    }
    PUTFLAG(0, ccp_rsw_write);
    PUTFLAG(0, ccp_eng_idle);
}

/* L_CC708: the response's end */
static void tail(void)
{
    if (NRC != 0)
        STATUS = 3;
    U8(ccp_dto_pid) = CCP_PID_0xFF_CRM;
    U8(ccp_dto_ctr) = U8(ccp_cro_ctr);
    if (STATUS != 0 && !TST(kwp_prog_flags, 8))
        QUEUE_LO(0x26);
}

void _near CCP_Unknown_Cmd(void)
{
    NRC = CCP_ERR_0x30_UNKNOWN_COMMAND;
}

/* CONNECT's and TEST's station address: 0001H */
#define STATION_OK (((unsigned)D1 << 8 | BUF) == CCP_STATION_0x0001_ECU)

void CCP_Dispatch(void)
{
    unsigned char i;

    for (i = 0; i < 5; i++)
        B(0xD78DU + i) = 0x55;
    STATUS = 0;
    NRC = CCP_ERR_0x00_ACK;
    if (U8(ccp_connected) == 0) {
        if (U8(ccp_cro_cmd) == CCP_CMD_0x01_CONNECT) {
            if (DLC >= 4 && STATION_OK) {
                STATUS = 3;
                U8(ccp_connected) = 1;
            }
        } else if (U8(ccp_cro_cmd) == CCP_CMD_0x05_TEST) {
            if (DLC >= 4 && STATION_OK)
                STATUS = 3;
        }
        tail();
        return;
    }
    if (U8(ccp_connected) == 1) {
        switch ((unsigned char)(U8(ccp_cro_cmd) - 1)) {     /* as the assembly: the code less 1 */
        case CCP_CMD_0x01_CONNECT - 1: CCP_Connect(); break;
        case CCP_CMD_0x02_SET_MTA - 1: CCP_Set_MTA(); break;
        case CCP_CMD_0x03_DNLOAD - 1: CCP_Dnload(); break;
        case CCP_CMD_0x04_UPLOAD - 1: CCP_Upload(); break;
        case CCP_CMD_0x05_TEST - 1: CCP_Test(); break;
        case CCP_CMD_0x06_START_STOP - 1: CCP_Start_Stop(); break;
        case CCP_CMD_0x07_DISCONNECT - 1: CCP_Disconnect(); break;
        case CCP_CMD_0x08_START_STOP_ALL - 1: CCP_Start_Stop_All(); break;
        case CCP_CMD_0x09_GET_ACTIVE_CAL_PAGE - 1: CCP_Get_Active_Cal_Page(); break;
        case CCP_CMD_0x0C_SET_S_STATUS - 1: CCP_Set_S_Status(); break;
        case CCP_CMD_0x0D_GET_S_STATUS - 1: CCP_Get_S_Status(); break;
        case CCP_CMD_0x0E_BUILD_CHKSUM - 1: CCP_Build_Chksum(); break;
        case CCP_CMD_0x0F_SHORT_UP - 1: CCP_Short_Up(); break;
        case CCP_CMD_0x10_CLEAR_MEMORY - 1: CCP_Clear_Memory(); break;
        case CCP_CMD_0x11_SELECT_CAL_PAGE - 1: CCP_Select_Cal_Page(); break;
        case CCP_CMD_0x12_GET_SEED - 1: CCP_Get_Seed(); break;
        case CCP_CMD_0x13_UNLOCK - 1: CCP_Unlock(); break;
        case CCP_CMD_0x14_GET_DAQ_SIZE - 1: CCP_Get_DAQ_Size(); break;
        case CCP_CMD_0x15_SET_DAQ_PTR - 1: CCP_Set_DAQ_Ptr(); break;
        case CCP_CMD_0x16_WRITE_DAQ - 1: CCP_Write_DAQ(); break;
        case CCP_CMD_0x17_EXCHANGE_ID - 1: CCP_Exchange_ID(); break;
        case CCP_CMD_0x18_PROGRAM - 1: CCP_Program(); break;
        case CCP_CMD_0x19_MOVE - 1: CCP_Move(); break;
        case CCP_CMD_0x1B_GET_CCP_VERSION - 1: CCP_Get_Version(); break;
        case CCP_CMD_0x20_DIAG_SERVICE - 1: CCP_Diag_Service(); break;
        case CCP_CMD_0x21_ACTION_SERVICE - 1: CCP_Action_Service(); break;
        case CCP_CMD_0x22_PROGRAM_6 - 1: CCP_Program_6(); break;
        case CCP_CMD_0x23_DNLOAD_6 - 1: CCP_Dnload_6(); break;
        default: CCP_Unknown_Cmd(); break;
        }
    }
    tail();
}

void Task_Queue_Requests(void)
{
    if (TST(sched_flags2, 0)) {
        _putbit(0, sched_flags2, 0);
        QUEUE_LO(0x25);
    }
    if (TST(sched_flags2, 1)) {
        _putbit(0, sched_flags2, 1);
        QUEUE_HI(0x2A);
    }
}

/* ---- the session ---- */

void _near CCP_Connect(void)
{
    if (DLC < 4)
        return;
    if (STATION_OK)
        STATUS = 3;
    else
        U8(ccp_connected) = 0;
}

void _near CCP_Test(void)
{
    if (DLC >= 4 && STATION_OK)
        STATUS = 3;
}

/* ---- the download ---- */

void _near CCP_Set_MTA(void)
{
    unsigned long v;

    if (DLC < 8) {
        NRC = CCP_ERR_0x31_COMMAND_SYNTAX;
        return;
    }
    if (BUF > CCP_MTA_0x01_MTA1 || D1 != 0) {
        NRC = CCP_ERR_0x32_OUT_OF_RANGE;
        return;
    }
    v = DATA2_5;
    if (BUF == CCP_MTA_0x00_MTA0) {
        set_dl(v);
    } else {
        U16(ccp_mta1_lo) = (unsigned)v;
        U16(ccp_mta1_hi) = (unsigned)(v >> 16);
    }
    STATUS = 3;
}

/* the download's CRC snapshot */
static void crc_snap(void)
{
    U8(kwp_dl_crc_snap0) = U8(kwp_dl_crc0);
    U8(kwp_dl_crc_snap1) = U8(kwp_dl_crc1);
    U8(kwp_dl_crc_snap2) = U8(kwp_dl_crc2);
    U8(kwp_dl_crc_snap3) = U8(kwp_dl_crc3);
}

/* the download address in the response */
static void dl_answer(void)
{
    if (NRC != 0)
        return;
    U8(ccp_dto_3) = 0;
    U8(ccp_dto_7) = U8(ccp_mta0_hi_byte_1_);
    U8(ccp_dto_6) = (unsigned char)U16(ccp_mta0_hi);
    U8(ccp_dto_5) = U8(ccp_mta0_lo_byte_1_);
    U8(ccp_dto_4) = (unsigned char)U16(ccp_mta0_lo);
    STATUS = 8;
}

void _near CCP_Dnload(void)
{
    unsigned n = BUF, i;

    if ((int)DLC < (int)(BUF + 2)) {
        NRC = CCP_ERR_0x31_COMMAND_SYNTAX;
        return;
    }
    if (n != 0 && (unsigned char)(CCP_Find_Region(DL, n, 1) & MASK) == 0) {
        NRC = CCP_ERR_0x33_ACCESS_DENIED;
        return;
    }
    if (n != 0) {
        if (FLAG(ccp_rsw_write)) {
            if (RSW_Write(DL, (const unsigned char *)ccp_cro_3__addr, n) == 0) {
                set_dl(DL + n);
            } else {
                PUTFLAG(0, ccp_rsw_write);
                NRC = CCP_ERR_0x32_OUT_OF_RANGE;
            }
        } else {
            if ((U16(ccp_mta0_lo) & 1) || (n & 1)) {
                for (i = 1; i <= n; i++) {
                    unsigned long a = DL;

                    set_dl(a + 1);
                    AT(a) = B(0xD782U + i);
                }
            } else if (n == 4) {
                Write_Far_U32(U16(ccp_mta0_lo), U16(ccp_mta0_hi), (unsigned)D2 << 8 | D1, (unsigned)D4 << 8 | D3);
                set_dl(DL + 4);
            } else {
                for (i = 1; i <= n; i += 2) {
                    *(unsigned _huge *)DL = (unsigned)B(0xD783U + i) << 8 | B(0xD782U + i);
                    set_dl(DL + 2);
                }
            }
            crc_snap();
        }
    }
    dl_answer();
}

void _near CCP_Dnload_6(void)
{
    unsigned char r;

    if (DLC != 8) {
        NRC = CCP_ERR_0x31_COMMAND_SYNTAX;
        return;
    }
    r = (unsigned char)CCP_Find_Region(DL, 6, 1);
    if (!(MASK & r)) {
        NRC = CCP_ERR_0x33_ACCESS_DENIED;
        return;
    }
    if (FLAG(ccp_rsw_write)) {
        if (RSW_Write(DL, (const unsigned char *)ccp_cro_2__addr, 6) == 0) {
            set_dl(DL + 6);
        } else {
            PUTFLAG(0, ccp_rsw_write);
            NRC = CCP_ERR_0x32_OUT_OF_RANGE;
        }
    } else {
        unsigned char i;

        for (i = 0; i < 6; i++) {
            unsigned long a = DL;

            set_dl(a + 1);
            AT(a) = B(0xD782U + i);                 /* buf, data1-data5 */
        }
        crc_snap();
    }
    dl_answer();
}

/* the upload: n (1-5) bytes from a to the response */
static void upload(unsigned long a, unsigned char n, _Bool keep)
{
    unsigned char i;

    for (i = 0; i < n; i++, a++)
        B(0xD78DU + i) = AT(a);
    if (!keep)
        set_dl(a);
}

void _near CCP_Upload(void)
{
    unsigned char r;

    if (DLC < 3) {
        NRC = CCP_ERR_0x31_COMMAND_SYNTAX;
        return;
    }
    r = (unsigned char)CCP_Find_Region(DL, BUF, 0);
    if (r != 0 && !(MASK & r)) {
        NRC = CCP_ERR_0x33_ACCESS_DENIED;
        return;
    }
    if (BUF == 0 || BUF > 5) {
        NRC = CCP_ERR_0x32_OUT_OF_RANGE;
        return;
    }
    upload(DL, BUF, 0);
    STATUS = BUF + 3;
}

void _near CCP_Short_Up(void)
{
    unsigned char r;

    if (DLC != 8) {
        NRC = CCP_ERR_0x31_COMMAND_SYNTAX;
        return;
    }
    r = (unsigned char)CCP_Find_Region(DATA2_5, BUF, 0);
    if (r != 0 && !(MASK & r)) {
        NRC = CCP_ERR_0x33_ACCESS_DENIED;
        return;
    }
    if (D1 != 0 || BUF > 5 || BUF == 0) {
        NRC = CCP_ERR_0x32_OUT_OF_RANGE;
        return;
    }
    upload(DATA2_5, BUF, 1);
    STATUS = BUF + 3;
}

void _near CCP_Build_Chksum(void)
{
    unsigned long n = BUF_3;
    unsigned crc;

    if (DLC < 6) {
        NRC = CCP_ERR_0x31_COMMAND_SYNTAX;
        return;
    }
    if (n > 0x80) {
        NRC = CCP_ERR_0x32_OUT_OF_RANGE;
        return;
    }
    if (!((unsigned char)CCP_Find_Region(DL, (unsigned)n, 0) & MASK)) {
        NRC = CCP_ERR_0x33_ACCESS_DENIED;
        return;
    }
    crc = Calc_CRC16_Flash(DL, (unsigned)n);
    U8(ccp_dto_3) = 2;
    U8(ccp_dto_4) = (unsigned char)crc;
    U8(ccp_dto_5) = (unsigned char)(crc >> 8);
    STATUS = 6;
}

/* ---- the DAQ lists ---- */

void _near CCP_Start_Stop(void)
{
    unsigned char k, b = BUF;
    unsigned odt;

    if (DLC < 8) {
        NRC = CCP_ERR_0x31_COMMAND_SYNTAX;
        return;
    }
    if (!(MASK & CCP_RES_0x02_DAQ)) {
        NRC = CCP_ERR_0x33_ACCESS_DENIED;
        return;
    }
    k = (unsigned char)CCP_Find_DAQ_List(D1);
    odt = (unsigned)D5 << 8 | D4;
    if (b != CCP_DAQ_0x00_STOP && (b > CCP_DAQ_0x02_PREPARE || D1 != D3 || ODT_N(k) < D2 || odt == 0)) {
        NRC = CCP_ERR_0x32_OUT_OF_RANGE;
        return;
    }
    if (k >= 6) {
        NRC = CCP_ERR_0x33_ACCESS_DENIED;
        return;
    }
    if (!(U16(ccp_daq_size_msk) & (1U << k))) {
        NRC = CCP_ERR_0x22_DAQ_INIT_REQUEST;
        return;
    }
    if (b == CCP_DAQ_0x00_STOP) {
        LIST(k) = CCP_DAQ_0x00_STOP;
        W(0xE512U + 8U * k) = 0;
        W(0xE510U + 8U * k) = 0;
        B(0xE50EU + 8U * k) = 0;
        B(0xE50DU + 8U * k) = 0;
    } else {
        LIST(k) = b;
        B(0xE50DU + 8U * k) = D2;
        B(0xE50EU + 8U * k) = 0;
        W(0xE510U + 8U * k) = odt;
        W(0xE512U + 8U * k) = 0;
    }
    STATUS = 3;
}

void _near CCP_Disconnect(void)
{
    unsigned char i;

    if (DLC < 6) {
        NRC = CCP_ERR_0x31_COMMAND_SYNTAX;
        return;
    }
    if (((unsigned)D3 << 8 | D2) != CCP_STATION_0x0001_ECU)
        return;
    if (BUF == CCP_DISC_0x01_END_OF_SESSION) {
        MASK = 0;
        PUTFLAG(0, ccp_region_flag);
        U16(ccp_cebe) = 0;
        U16(ccp_cec0) = 0;
        for (i = 0; i < 6; i++)
            LIST(i) = LIST(i) == CCP_DAQ_0x01_START ? CCP_DAQ_0x03_RESUME : CCP_DAQ_0x00_STOP;
    }
    U8(ccp_connected) = 0;
    STATUS = 3;
}

void _near CCP_Start_Stop_All(void)
{
    unsigned char i;

    if (DLC < 3) {
        NRC = CCP_ERR_0x31_COMMAND_SYNTAX;
        return;
    }
    if (!(MASK & CCP_RES_0x02_DAQ)) {
        NRC = CCP_ERR_0x33_ACCESS_DENIED;
        return;
    }
    if (BUF == CCP_SSALL_0x00_STOP) {
        for (i = 0; i < 6; i++)
            LIST(i) = CCP_DAQ_0x00_STOP;
    } else if (BUF == CCP_SSALL_0x01_START) {
        for (i = 0; i < 6; i++)
            if (LIST(i) == CCP_DAQ_0x02_PREPARE)
                LIST(i) = CCP_DAQ_0x01_START;
    } else {
        NRC = CCP_ERR_0x32_OUT_OF_RANGE;
    }
    STATUS = 3;
}

void _near CCP_Get_DAQ_Size(void)
{
    unsigned char k;

    if (DLC < 8) {
        NRC = CCP_ERR_0x31_COMMAND_SYNTAX;
        return;
    }
    if (!(MASK & CCP_RES_0x02_DAQ)) {
        NRC = CCP_ERR_0x33_ACCESS_DENIED;
        return;
    }
    k = (unsigned char)CCP_Find_DAQ_List(BUF);
    if (k >= 6) {
        U8(ccp_dto_4) = 0;
        U8(ccp_dto_3) = 0;
    } else {
        LIST(k) = CCP_DAQ_0x00_STOP;
        CCP_ODT_Init((unsigned char *)ODT_BASE(k), ODT_N(k), ODT_FIRST(k));
        U16(ccp_daq_size_msk) |= 1U << k;
        U8(ccp_dto_3) = ODT_N(k);
        U8(ccp_dto_4) = ODT_FIRST(k);
    }
    STATUS = 5;
}

void _near CCP_Set_DAQ_Ptr(void)
{
    unsigned char k;

    if (DLC < 5) {
        NRC = CCP_ERR_0x31_COMMAND_SYNTAX;
        return;
    }
    if (!(MASK & CCP_RES_0x02_DAQ)) {
        NRC = CCP_ERR_0x33_ACCESS_DENIED;
        return;
    }
    k = (unsigned char)CCP_Find_DAQ_List(BUF);
    if (k >= 6 || D2 >= 7 || ODT_N(k) < D1) {
        NRC = CCP_ERR_0x32_OUT_OF_RANGE;
        return;
    }
    if (LIST(k) != 0) {
        NRC = CCP_ERR_0x11_DAQ_BUSY;
        return;
    }
    U8(ccp_daq_ptr_list) = k;
    U8(ccp_daq_ptr_odt) = D1;
    U8(ccp_daq_ptr_elem) = D2;
    STATUS = 3;
}

void _near CCP_Write_DAQ(void)
{
    unsigned char n = BUF, i;
    unsigned p;
    unsigned char *e;

    if (DLC < 8) {
        NRC = CCP_ERR_0x31_COMMAND_SYNTAX;
        return;
    }
    if (!(MASK & CCP_RES_0x02_DAQ)) {
        NRC = CCP_ERR_0x33_ACCESS_DENIED;
        return;
    }
    p = Resolve_Paged_Addr((unsigned)DATA2_5, (unsigned)(DATA2_5 >> 16));
    if (p == 0 || D1 != 0 || U8(ccp_daq_ptr_elem) >= 7 || (n != 1 && n != 2 && n != 4)) {
        NRC = CCP_ERR_0x32_OUT_OF_RANGE;
        return;
    }
    if (LIST(U8(ccp_daq_ptr_list)) != 0) {
        NRC = CCP_ERR_0x11_DAQ_BUSY;
        return;
    }
    e = (unsigned char *)(ODT_BASE(U8(ccp_daq_ptr_list)) + 16U * U8(ccp_daq_ptr_odt));
    if ((e[0] >> 4) != U8(ccp_daq_ptr_elem) || (e[0] & 15) + n > 7) {
        NRC = CCP_ERR_0x32_OUT_OF_RANGE;
        return;
    }
    for (i = 0; i < n; i++)
        W(e + 2 + 2 * ((e[0] & 15) + i)) = p + i;
    e[0] += 0x10 + n;
    U8(ccp_daq_ptr_elem)++;
    STATUS = 3;
}

/* ---- the programming state ---- */

void _near CCP_Get_Active_Cal_Page(void)
{
    unsigned long v;

    if (DLC < 2) {
        NRC = CCP_ERR_0x31_COMMAND_SYNTAX;
        return;
    }
    v = RetC_90000_160();
    U8(ccp_dto_3) = 0;
    U8(ccp_dto_7) = (unsigned char)(v >> 24);
    U8(ccp_dto_6) = (unsigned char)(v >> 16);
    U8(ccp_dto_5) = (unsigned char)(v >> 8);
    U8(ccp_dto_4) = (unsigned char)v;
    STATUS = 8;
}

void _near CCP_Set_S_Status(void)
{
    unsigned char b = BUF;

    if (DLC < 3) {
        NRC = CCP_ERR_0x31_COMMAND_SYNTAX;
        return;
    }
    if ((b & (CCP_SSTAT_0x80_RUN | CCP_SSTAT_0x40_STORE | CCP_SSTAT_0x04_RESUME | CCP_SSTAT_0x02_DAQ | CCP_SSTAT_0x01_CAL)) != b) {
        NRC = CCP_ERR_0x32_OUT_OF_RANGE;
        return;
    }
    U8(ccp_s_status) = b;
    PUTFLAG((b & CCP_SSTAT_0x40_STORE) && (MASK & CCP_RES_0x01_CAL), ccp_store_pend);
    if ((b & CCP_SSTAT_0x04_RESUME) && (MASK & CCP_RES_0x01_CAL)) {
        PUTFLAG(1, ccp_resume_pend);
        U8(ccp_resume) = 1;
        U8(ccp_resume_tries) = 0;
    } else {
        PUTFLAG(0, ccp_resume_pend);
        U8(ccp_resume_tries) = 0;
        U8(ccp_resume) = 0;
    }
    STATUS = 3;
}

void _near CCP_Get_S_Status(void)
{
    if (DLC < 2) {
        NRC = CCP_ERR_0x31_COMMAND_SYNTAX;
        return;
    }
    U8(ccp_dto_3) = U8(ccp_s_status);
    U8(ccp_dto_4) = 0;
    STATUS = 5;
}

void _near CCP_Select_Cal_Page(void)
{
    if (DLC < 2) {
        NRC = CCP_ERR_0x31_COMMAND_SYNTAX;
        return;
    }
    if (!(MASK & CCP_RES_0x01_CAL) || CCP_Cal_Page_Ok() == 0) {
        NRC = CCP_ERR_0x33_ACCESS_DENIED;
        return;
    }
    STATUS = 3;
}

void _near CCP_Get_Seed(void)
{
    unsigned char b = BUF;

    if (DLC < 2) {
        NRC = CCP_ERR_0x31_COMMAND_SYNTAX;
        return;
    }
    U8(ccp_seed_res) = 0;
    if (b & (b - 1)) {                              /* more than one bit */
        NRC = CCP_ERR_0x32_OUT_OF_RANGE;
        return;
    }
    if (!(U8(ccp_res_avail) & b)) {
        NRC = CCP_ERR_0x36_NOT_AVAILABLE;
        return;
    }
    if (MASK & b) {
        U8(ccp_dto_3) = 0;
        U16(ccp_seed_lo) = 0;
        U16(ccp_seed_hi) = 0;
    } else {
        unsigned long v;

        U8(ccp_dto_3) = 1;
        v = CCP_Seed();
        U16(ccp_seed_lo) = (unsigned)v;
        U16(ccp_seed_hi) = (unsigned)(v >> 16);
    }
    U8(ccp_seed_res) = b;
    U8(ccp_dto_4) = (unsigned char)U16(ccp_seed_lo);
    U8(ccp_dto_5) = U8(ccp_seed_lo_byte_1_);
    U8(ccp_dto_6) = (unsigned char)U16(ccp_seed_hi);
    U8(ccp_dto_7) = U8(ccp_seed_hi_byte_1_);
    STATUS = 8;
}

void _near CCP_Unlock(void)
{
    unsigned ok;

    if (DLC < 6) {
        NRC = CCP_ERR_0x31_COMMAND_SYNTAX;
        return;
    }
    /* the assembly passed ccp_seed_lo, ccp_seed_hi and the request's 32-bit value
       in R12-R15; none of the three checks reads them */
    switch (U8(ccp_seed_res)) {
    case CCP_RES_0x01_CAL: ok = CCP_Key_Ok_Cal(); break;
    case CCP_RES_0x02_DAQ: ok = CCP_Key_Ok_Daq(); break;
    case CCP_RES_0x40_PGM: ok = CCP_Key_Ok_Pgm(); break;
    default: ok = 0; break;
    }
    if (ok != 0) {
        MASK |= U8(ccp_seed_res);
        if (U8(ccp_seed_res) & CCP_RES_0x01_CAL)
            Set_ADDRSEL2();
    }
    U8(ccp_dto_3) = MASK;
    STATUS = 4;
}

void _near CCP_Exchange_ID(void)
{
    if (DLC < 2) {
        NRC = CCP_ERR_0x31_COMMAND_SYNTAX;
        return;
    }
    set_dl(0xCEC6);
    U8(ccp_dto_3) = (unsigned char)Flash_Compare_Block((unsigned char *)ccp_id_buf__addr, (const unsigned *)ccp_id_blocks__near);
    U8(ccp_dto_4) = 0xD7;
    U8(ccp_dto_5) = U8(ccp_res_avail);
    U8(ccp_dto_6) = MASK ^ U8(ccp_res_avail);
    STATUS = 5;
}

void _near CCP_Get_Version(void)
{
    if (DLC < 4) {
        NRC = CCP_ERR_0x31_COMMAND_SYNTAX;
        return;
    }
    U8(ccp_dto_3) = CCP_VERSION_0x02_MAJOR;
    U8(ccp_dto_4) = CCP_VERSION_0x01_MINOR;
    STATUS = 4;
}

void _near CCP_Clear_Memory(void)
{
    NRC = CCP_ERR_0x36_NOT_AVAILABLE;
}

void _near CCP_Program(void)
{
    NRC = CCP_ERR_0x36_NOT_AVAILABLE;
}

void _near CCP_Move(void)
{
    NRC = CCP_ERR_0x36_NOT_AVAILABLE;
}

void _near CCP_Diag_Service(void)
{
    NRC = CCP_ERR_0x36_NOT_AVAILABLE;
}

void _near CCP_Program_6(void)
{
    NRC = CCP_ERR_0x36_NOT_AVAILABLE;
}

/* ---- the programming routines ---- */

void _near CCP_Action_Service(void)
{
    unsigned char r;

    if (DLC < 4) {
        NRC = CCP_ERR_0x31_COMMAND_SYNTAX;
        return;
    }
    if (BUF < 0x12 || BUF > 0x15) {
        NRC = CCP_ERR_0x32_OUT_OF_RANGE;
        return;
    }
    if (!(MASK & CCP_RES_0x40_PGM)) {
        NRC = CCP_ERR_0x33_ACCESS_DENIED;
        return;
    }
    switch (BUF) {
    case CCP_ACTION_0x12_ENGINE_IDLE:
        r = Is_Eng_Busy();
        U8(ccp_action_res) = r;
        if (r == 0)
            PUTFLAG(1, ccp_eng_idle);
        set_dl(ccp_action_res__addr);
        U8(ccp_dto_3) = 1;
        U8(ccp_dto_4) = 0xD1;
        break;
    case CCP_ACTION_0x13_RSW_WRITE:
        if (!FLAG(ccp_eng_idle)) {
            NRC = CCP_ERR_0x32_OUT_OF_RANGE;
            return;
        }
        PUTFLAG(1, ccp_rsw_write);
        U8(ccp_dto_3) = 0;
        U8(ccp_dto_4) = 0;
        break;
    case CCP_ACTION_0x14_CALL_RSW:
        if (!(FLAG(ccp_eng_idle) && FLAG(ccp_rsw_write))) {
            NRC = CCP_ERR_0x32_OUT_OF_RANGE;
            return;
        }
        U8(ccp_action_res) = call_to_RSW_from_prog_zone(U8(ccp_cro_ctr));
        PUTFLAG(0, ccp_rsw_write);
        set_dl(ccp_action_res__addr);
        U8(ccp_dto_3) = 1;
        U8(ccp_dto_4) = 0xD2;
        break;
    default:
        set_dl(0xCEC6);
        U8(ccp_dto_3) = (unsigned char)Flash_Compare_Block((unsigned char *)ccp_id_buf__addr, (const unsigned *)ccp_id_blocks_2__near);
        U8(ccp_dto_4) = 0xD3;
        break;
    }
    STATUS = 5;
}
