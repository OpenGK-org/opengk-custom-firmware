/*
 * The KWP flash-reprogramming services: the response's start
 * (KWP_Init_Resp), the service dispatcher (the command kwp_cmd_id,
 * 01H-23H, once the programming session is entered, kwp_c36b 1; before
 * that only 01H and 05H, the session check) and its 35 commands, which
 * answer through kwp_resp_status (3 done, 4-8 with data), the response
 * bytes and kwp_nrc_D78B (31H security, 32H request, 33H region, 36H
 * not supported, 11H/22H state), and end in the shared tail (L_CC708:
 * the response's echo and pad, the event 26H queued); the download
 * address (kwp_dl_addr low and kwp_dl_count high word of a linear
 * address, written through EXTS), the DAQ lists' configuration (0E50CH
 * + 8 k, the code flash's table at 4F56H + 6 k), the CRC, the programming
 * routines (33H: the bootloader's program zone), the scheduler's event
 * queues (Log_Event_fd62).
 *
 * The dispatcher is a far entry of the KWP SID tables and becomes a
 * switch; the commands, which the table at 0A0FA8H still lists by
 * offset, are near functions using their own frame where the assembly
 * used the dispatcher's 8 bytes. All far otherwise. Callers read nothing
 * afterwards (tools/callers.py; Cmd33's "R13-R15 on entry" is
 * call_to_RSW_from_prog_zone's far call into the RSW window at 082018H,
 * which the tool can't follow and which only runs when the external RSW
 * EEPROM's signature matches). Replaces comm_cmd01.a66, comm_flash.a66
 * and comm_flash_2.a66 to comm_flash_8.a66.
 */
#include <c166.h>
#include "zone_syms.h"

void KWP_Init_Resp(void) __asm__("KWP_INIT_RESP");
void KWP_Flash_Svc_Dispatch(void) __asm__("KWP_FLASH_SVC_DISPATCH");
void Log_Event_fd62(void) __asm__("LOG_EVENT_FD62");
void _near KWP_Flash_Svc_Default(void) __asm__("KWP_FLASH_SVC_DEFAULT");
void _near KWP_Flash_Cmd01_SessionChk(void) __asm__("KWP_FLASH_CMD01_SESSIONCHK");
void _near KWP_Flash_Cmd02_SetDownloadAddr(void) __asm__("KWP_FLASH_CMD02_SETDOWNLOADADDR");
void _near KWP_Flash_Cmd33_RoutineCtrl_ProgErase(void) __asm__("KWP_FLASH_CMD33_ROUTINECTRL_PROGERASE");
#define ARM(n) void _near KWP_Flash_Cmd##n##_arm(void) __asm__("KWP_FLASH_CMD" #n "_ARM");
ARM(03) ARM(04) ARM(05) ARM(06) ARM(07) ARM(08) ARM(09) ARM(12) ARM(13) ARM(14) ARM(15) ARM(16)
ARM(17) ARM(18) ARM(19) ARM(20) ARM(21) ARM(22) ARM(23) ARM(24) ARM(25) ARM(27) ARM(32) ARM(34)
ARM(35)

unsigned CanPurge_SetAct_2(unsigned long addr, unsigned len, unsigned sel) __asm__("CANPURGE_SETACT_2");
unsigned Calc_CRC16_Flash(unsigned long addr, unsigned len) __asm__("CALC_CRC16_FLASH");
unsigned char Interp_Scale_Buffer(unsigned long addr, const unsigned char *src, unsigned n)
    __asm__("INTERP_SCALE_BUFFER");
void Nop_ccac2(unsigned sof, unsigned seg, unsigned lo, unsigned hi) __asm__("NOP_CCAC2");
unsigned Find_FlashCmd_Index(unsigned id) __asm__("FIND_FLASHCMD_INDEX");
unsigned Resolve_Paged_Addr(unsigned sof, unsigned seg) __asm__("RESOLVE_PAGED_ADDR");
void Advance_Buffer_Ptr(unsigned char *p, unsigned n, unsigned odt) __asm__("ADVANCE_BUFFER_PTR");
unsigned Flash_Compare_Block(unsigned char *dst, const unsigned *blk) __asm__("FLASH_COMPARE_BLOCK");
unsigned long RetC_90000_160(void) __asm__("RETC_90000_160");
unsigned long Calc_CatHeat_State(void) __asm__("CALC_CATHEAT_STATE");
unsigned RetC_1_156(unsigned lo, unsigned hi) __asm__("RETC_1_156");
unsigned Is_CCP_Active(unsigned a, unsigned b, unsigned c, unsigned d) __asm__("IS_CCP_ACTIVE");
unsigned RetC_1_142(unsigned a, unsigned b, unsigned c, unsigned d) __asm__("RETC_1_142");
unsigned RetC_1_14c(unsigned a, unsigned b, unsigned c, unsigned d) __asm__("RETC_1_14C");
void Set_ADDRSEL2_15a(void) __asm__("SET_ADDRSEL2_15A");
unsigned char Is_BL_Prog_Session(void) __asm__("IS_BL_PROG_SESSION");
unsigned char call_to_RSW_from_prog_zone(unsigned char mode) __asm__("CALL_TO_RSW_FROM_PROG_ZONE");

#define TST(w, n) (((w) & (1U << (n))) != 0)
#define U8(n) ZS_U8(n)
#define U16(n) ZS_U16(n)
#define B(a) (*(unsigned char *)(a))
#define W(a) (*(unsigned *)(a))
#define SEC U8(kwp_sec_level)
#define NRC U8(kwp_nrc_D78B)
#define STATUS U8(kwp_resp_status)
#define MASK U8(kwp_dl_mask)
#define BUF U8(kwp_dl_buf)
#define D1 U8(kwp_dl_data1)
#define D2 U8(kwp_dl_data2)
#define D3 U8(kwp_dl_data3)
#define D4 U8(kwp_dl_data4)
#define D5 U8(kwp_dl_data5)
#define LIST(k) B(0xE50CU + 8U * (k))
#define ODT_BASE(k) (*(const unsigned *)(0x4F56U + 6U * (k)))  /* page 28H, DPP1 */
#define ODT_N(k) (*(const unsigned char *)(0x4F58U + 6U * (k)))
#define ODT_FIRST(k) (*(const unsigned char *)(0x4F59U + 6U * (k)))

/* the download address, a linear address in two words */
#define DL ((unsigned long)U16(kwp_dl_count) << 16 | U16(kwp_dl_addr))
static void set_dl(unsigned long a)
{
    U16(kwp_dl_addr) = (unsigned)a;
    U16(kwp_dl_count) = (unsigned)(a >> 16);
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
#define QUEUE_LO(e) queue((unsigned char *)0xF66EU, (unsigned char *)tq_lo_wr__addr, \
                          (unsigned char *)tq_lo_rd__addr, e, 1U << 3)
#define QUEUE_HI(e) queue((unsigned char *)0xF62EU, (unsigned char *)tq_hi_wr__addr, \
                          (unsigned char *)tq_hi_rd__addr, e, 1U << 1)

void KWP_Init_Resp(void)
{
    unsigned char i;

    U8(kwp_c368) = (U16(ccp_e79e) & 0x4000) ? 2 : 0x43;
    if (U8(kwp_c365) != 0) {
        U8(kwp_c36c) = 4;
        for (i = 0; i < 6; i++)
            if (LIST(i) == 3)
                LIST(i) = 1;
        STATUS = 3;
        U8(kwp_resp_pad) = 0xFE;
        NRC = 0x20;
        U8(kwp_resp_cmd_echo) = 0;
        U8(kwp_resp_cnt_hi) = 0x55;
        U8(kwp_resp_cnt_lo) = 0x55;
        U8(kwp_resp_addr_hi) = 0x55;
        U8(kwp_resp_addr_lo) = 0x55;
        U8(kwp_resp_status2) = 0x55;
        if (!TST(kwp_prog_flags, 8))
            QUEUE_HI(0x26);
    }
    _putbit(0, lv_cp_act, 3);
    _putbit(0, lv_cp_act, 4);
}

/* L_CC708: the response's end */
static void tail(void)
{
    if (NRC != 0)
        STATUS = 3;
    U8(kwp_resp_pad) = 0xFF;
    U8(kwp_resp_cmd_echo) = U8(kwp_cmd_param);
    if (STATUS != 0 && !TST(kwp_prog_flags, 8))
        QUEUE_LO(0x26);
}

void _near KWP_Flash_Svc_Default(void)
{
    NRC = 0x30;
}

/* the session request: data1:buf 0001H */
#define SESSION_REQ (((unsigned)D1 << 8 | BUF) == 1)

void KWP_Flash_Svc_Dispatch(void)
{
    unsigned char i;

    for (i = 0; i < 5; i++)
        B(0xD78DU + i) = 0x55;
    STATUS = 0;
    NRC = 0;
    if (U8(kwp_c36b) == 0) {
        if (U8(kwp_cmd_id) == 1) {
            if (SEC >= 4 && SESSION_REQ) {
                STATUS = 3;
                U8(kwp_c36b) = 1;
            }
        } else if (U8(kwp_cmd_id) == 5) {
            if (SEC >= 4 && SESSION_REQ)
                STATUS = 3;
        }
        tail();
        return;
    }
    if (U8(kwp_c36b) == 1) {
        switch ((unsigned char)(U8(kwp_cmd_id) - 1)) {
        case 0x00: KWP_Flash_Cmd01_SessionChk(); break;
        case 0x01: KWP_Flash_Cmd02_SetDownloadAddr(); break;
        case 0x02: KWP_Flash_Cmd03_arm(); break;
        case 0x03: KWP_Flash_Cmd04_arm(); break;
        case 0x04: KWP_Flash_Cmd05_arm(); break;
        case 0x05: KWP_Flash_Cmd06_arm(); break;
        case 0x06: KWP_Flash_Cmd07_arm(); break;
        case 0x07: KWP_Flash_Cmd08_arm(); break;
        case 0x08: KWP_Flash_Cmd09_arm(); break;
        case 0x0B: KWP_Flash_Cmd12_arm(); break;
        case 0x0C: KWP_Flash_Cmd13_arm(); break;
        case 0x0D: KWP_Flash_Cmd14_arm(); break;
        case 0x0E: KWP_Flash_Cmd15_arm(); break;
        case 0x0F: KWP_Flash_Cmd16_arm(); break;
        case 0x10: KWP_Flash_Cmd17_arm(); break;
        case 0x11: KWP_Flash_Cmd18_arm(); break;
        case 0x12: KWP_Flash_Cmd19_arm(); break;
        case 0x13: KWP_Flash_Cmd20_arm(); break;
        case 0x14: KWP_Flash_Cmd21_arm(); break;
        case 0x15: KWP_Flash_Cmd22_arm(); break;
        case 0x16: KWP_Flash_Cmd23_arm(); break;
        case 0x17: KWP_Flash_Cmd24_arm(); break;
        case 0x18: KWP_Flash_Cmd25_arm(); break;
        case 0x1A: KWP_Flash_Cmd27_arm(); break;
        case 0x1F: KWP_Flash_Cmd32_arm(); break;
        case 0x20: KWP_Flash_Cmd33_RoutineCtrl_ProgErase(); break;
        case 0x21: KWP_Flash_Cmd34_arm(); break;
        case 0x22: KWP_Flash_Cmd35_arm(); break;
        default: KWP_Flash_Svc_Default(); break;
        }
    }
    tail();
}

void Log_Event_fd62(void)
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

void _near KWP_Flash_Cmd01_SessionChk(void)
{
    if (SEC < 4)
        return;
    if (SESSION_REQ)
        STATUS = 3;
    else
        U8(kwp_c36b) = 0;
}

void _near KWP_Flash_Cmd05_arm(void)
{
    if (SEC >= 4 && SESSION_REQ)
        STATUS = 3;
}

/* ---- the download ---- */

void _near KWP_Flash_Cmd02_SetDownloadAddr(void)
{
    unsigned long v;

    if (SEC < 8) {
        NRC = 0x31;
        return;
    }
    if (BUF > 1 || D1 != 0) {
        NRC = 0x32;
        return;
    }
    v = DATA2_5;
    if (BUF == 0) {
        set_dl(v);
    } else {
        U16(kwp_dl_len) = (unsigned)v;
        U16(kwp_cf08) = (unsigned)(v >> 16);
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
    U8(kwp_resp_status2) = 0;
    U8(kwp_resp_cnt_hi) = U8(kwp_cf05);
    U8(kwp_resp_cnt_lo) = (unsigned char)U16(kwp_dl_count);
    U8(kwp_resp_addr_hi) = U8(kwp_cf03);
    U8(kwp_resp_addr_lo) = (unsigned char)U16(kwp_dl_addr);
    STATUS = 8;
}

void _near KWP_Flash_Cmd03_arm(void)
{
    unsigned n = BUF, i;

    if ((int)SEC < (int)(BUF + 2)) {
        NRC = 0x31;
        return;
    }
    if (n != 0 && (unsigned char)(CanPurge_SetAct_2(DL, n, 1) & MASK) == 0) {
        NRC = 0x33;
        return;
    }
    if (n != 0) {
        if (TST(lv_cp_act, 3)) {
            if (Interp_Scale_Buffer(DL, (const unsigned char *)0xD783U, n) == 0) {
                set_dl(DL + n);
            } else {
                _putbit(0, lv_cp_act, 3);
                NRC = 0x32;
            }
        } else {
            if ((U16(kwp_dl_addr) & 1) || (n & 1)) {
                for (i = 1; i <= n; i++) {
                    unsigned long a = DL;

                    set_dl(a + 1);
                    AT(a) = B(0xD782U + i);
                }
            } else if (n == 4) {
                Nop_ccac2(U16(kwp_dl_addr), U16(kwp_dl_count), (unsigned)D2 << 8 | D1, (unsigned)D4 << 8 | D3);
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

void _near KWP_Flash_Cmd35_arm(void)
{
    unsigned char r;

    if (SEC != 8) {
        NRC = 0x31;
        return;
    }
    r = (unsigned char)CanPurge_SetAct_2(DL, 6, 1);
    if (!(MASK & r)) {
        NRC = 0x33;
        return;
    }
    if (TST(lv_cp_act, 3)) {
        if (Interp_Scale_Buffer(DL, (const unsigned char *)0xD782U, 6) == 0) {
            set_dl(DL + 6);
        } else {
            _putbit(0, lv_cp_act, 3);
            NRC = 0x32;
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

void _near KWP_Flash_Cmd04_arm(void)
{
    unsigned char r;

    if (SEC < 3) {
        NRC = 0x31;
        return;
    }
    r = (unsigned char)CanPurge_SetAct_2(DL, BUF, 0);
    if (r != 0 && !(MASK & r)) {
        NRC = 0x33;
        return;
    }
    if (BUF == 0 || BUF > 5) {
        NRC = 0x32;
        return;
    }
    upload(DL, BUF, 0);
    STATUS = BUF + 3;
}

void _near KWP_Flash_Cmd15_arm(void)
{
    unsigned char r;

    if (SEC != 8) {
        NRC = 0x31;
        return;
    }
    r = (unsigned char)CanPurge_SetAct_2(DATA2_5, BUF, 0);
    if (r != 0 && !(MASK & r)) {
        NRC = 0x33;
        return;
    }
    if (D1 != 0 || BUF > 5 || BUF == 0) {
        NRC = 0x32;
        return;
    }
    upload(DATA2_5, BUF, 1);
    STATUS = BUF + 3;
}

void _near KWP_Flash_Cmd14_arm(void)
{
    unsigned long n = BUF_3;
    unsigned crc;

    if (SEC < 6) {
        NRC = 0x31;
        return;
    }
    if (n > 0x80) {
        NRC = 0x32;
        return;
    }
    if (!((unsigned char)CanPurge_SetAct_2(DL, (unsigned)n, 0) & MASK)) {
        NRC = 0x33;
        return;
    }
    crc = Calc_CRC16_Flash(DL, (unsigned)n);
    U8(kwp_resp_status2) = 2;
    U8(kwp_resp_addr_lo) = (unsigned char)crc;
    U8(kwp_resp_addr_hi) = (unsigned char)(crc >> 8);
    STATUS = 6;
}

/* ---- the DAQ lists ---- */

void _near KWP_Flash_Cmd06_arm(void)
{
    unsigned char k, b = BUF;
    unsigned odt;

    if (SEC < 8) {
        NRC = 0x31;
        return;
    }
    if (!(MASK & 2)) {
        NRC = 0x33;
        return;
    }
    k = (unsigned char)Find_FlashCmd_Index(D1);
    odt = (unsigned)D5 << 8 | D4;
    if (b != 0 && (b > 2 || D1 != D3 || ODT_N(k) < D2 || odt == 0)) {
        NRC = 0x32;
        return;
    }
    if (k >= 6) {
        NRC = 0x33;
        return;
    }
    if (!(U16(kwp_e1ba) & (1U << k))) {
        NRC = 0x22;
        return;
    }
    if (b == 0) {
        LIST(k) = 0;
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

void _near KWP_Flash_Cmd07_arm(void)
{
    unsigned char i;

    if (SEC < 6) {
        NRC = 0x31;
        return;
    }
    if (((unsigned)D3 << 8 | D2) != 1)
        return;
    if (BUF == 1) {
        MASK = 0;
        _putbit(0, lv_cp_act, 2);
        U16(kwp_cebe) = 0;
        U16(kwp_cec0) = 0;
        for (i = 0; i < 6; i++)
            LIST(i) = LIST(i) == 1 ? 3 : 0;
    }
    U8(kwp_c36b) = 0;
    STATUS = 3;
}

void _near KWP_Flash_Cmd08_arm(void)
{
    unsigned char i;

    if (SEC < 3) {
        NRC = 0x31;
        return;
    }
    if (!(MASK & 2)) {
        NRC = 0x33;
        return;
    }
    if (BUF == 0) {
        for (i = 0; i < 6; i++)
            LIST(i) = 0;
    } else if (BUF == 1) {
        for (i = 0; i < 6; i++)
            if (LIST(i) == 2)
                LIST(i) = 1;
    } else {
        NRC = 0x32;
    }
    STATUS = 3;
}

void _near KWP_Flash_Cmd20_arm(void)
{
    unsigned char k;

    if (SEC < 8) {
        NRC = 0x31;
        return;
    }
    if (!(MASK & 2)) {
        NRC = 0x33;
        return;
    }
    k = (unsigned char)Find_FlashCmd_Index(BUF);
    if (k >= 6) {
        U8(kwp_resp_addr_lo) = 0;
        U8(kwp_resp_status2) = 0;
    } else {
        LIST(k) = 0;
        Advance_Buffer_Ptr((unsigned char *)ODT_BASE(k), ODT_N(k), ODT_FIRST(k));
        U16(kwp_e1ba) |= 1U << k;
        U8(kwp_resp_status2) = ODT_N(k);
        U8(kwp_resp_addr_lo) = ODT_FIRST(k);
    }
    STATUS = 5;
}

void _near KWP_Flash_Cmd21_arm(void)
{
    unsigned char k;

    if (SEC < 5) {
        NRC = 0x31;
        return;
    }
    if (!(MASK & 2)) {
        NRC = 0x33;
        return;
    }
    k = (unsigned char)Find_FlashCmd_Index(BUF);
    if (k >= 6 || D2 >= 7 || ODT_N(k) < D1) {
        NRC = 0x32;
        return;
    }
    if (LIST(k) != 0) {
        NRC = 0x11;
        return;
    }
    U8(kwp_c36d) = k;
    U8(kwp_c36e) = D1;
    U8(kwp_c36f) = D2;
    STATUS = 3;
}

void _near KWP_Flash_Cmd22_arm(void)
{
    unsigned char n = BUF, i;
    unsigned p;
    unsigned char *e;

    if (SEC < 8) {
        NRC = 0x31;
        return;
    }
    if (!(MASK & 2)) {
        NRC = 0x33;
        return;
    }
    p = Resolve_Paged_Addr((unsigned)DATA2_5, (unsigned)(DATA2_5 >> 16));
    if (p == 0 || D1 != 0 || U8(kwp_c36f) >= 7 || (n != 1 && n != 2 && n != 4)) {
        NRC = 0x32;
        return;
    }
    if (LIST(U8(kwp_c36d)) != 0) {
        NRC = 0x11;
        return;
    }
    e = (unsigned char *)(ODT_BASE(U8(kwp_c36d)) + 16U * U8(kwp_c36e));
    if ((e[0] >> 4) != U8(kwp_c36f) || (e[0] & 15) + n > 7) {
        NRC = 0x32;
        return;
    }
    for (i = 0; i < n; i++)
        W(e + 2 + 2 * ((e[0] & 15) + i)) = p + i;
    e[0] += 0x10 + n;
    U8(kwp_c36f)++;
    STATUS = 3;
}

/* ---- the programming state ---- */

void _near KWP_Flash_Cmd09_arm(void)
{
    unsigned long v;

    if (SEC < 2) {
        NRC = 0x31;
        return;
    }
    v = RetC_90000_160();
    U8(kwp_resp_status2) = 0;
    U8(kwp_resp_cnt_hi) = (unsigned char)(v >> 24);
    U8(kwp_resp_cnt_lo) = (unsigned char)(v >> 16);
    U8(kwp_resp_addr_hi) = (unsigned char)(v >> 8);
    U8(kwp_resp_addr_lo) = (unsigned char)v;
    STATUS = 8;
}

void _near KWP_Flash_Cmd12_arm(void)
{
    unsigned char b = BUF;

    if (SEC < 3) {
        NRC = 0x31;
        return;
    }
    if ((b & 0xC7) != b) {
        NRC = 0x32;
        return;
    }
    U8(kwp_c36c) = b;
    _putbit((b & 0x40) && (MASK & 1), ccp_engine_flags, 7);
    if ((b & 4) && (MASK & 1)) {
        _putbit(1, ccp_engine_flags, 8);
        U8(kwp_c365) = 1;
        U8(kwp_c366) = 0;
    } else {
        _putbit(0, ccp_engine_flags, 8);
        U8(kwp_c366) = 0;
        U8(kwp_c365) = 0;
    }
    STATUS = 3;
}

void _near KWP_Flash_Cmd13_arm(void)
{
    if (SEC < 2) {
        NRC = 0x31;
        return;
    }
    U8(kwp_resp_status2) = U8(kwp_c36c);
    U8(kwp_resp_addr_lo) = 0;
    STATUS = 5;
}

void _near KWP_Flash_Cmd17_arm(void)
{
    if (SEC < 2) {
        NRC = 0x31;
        return;
    }
    if (!(MASK & 1) || RetC_1_156(U16(kwp_dl_addr), U16(kwp_dl_count)) == 0) {
        NRC = 0x33;
        return;
    }
    STATUS = 3;
}

void _near KWP_Flash_Cmd18_arm(void)
{
    unsigned char b = BUF;

    if (SEC < 2) {
        NRC = 0x31;
        return;
    }
    U8(kwp_c369) = 0;
    if (b & (b - 1)) {                              /* more than one bit */
        NRC = 0x32;
        return;
    }
    if (!(U8(kwp_c368) & b)) {
        NRC = 0x36;
        return;
    }
    if (MASK & b) {
        U8(kwp_resp_status2) = 0;
        U16(kwp_cec2) = 0;
        U16(kwp_cec4) = 0;
    } else {
        unsigned long v;

        U8(kwp_resp_status2) = 1;
        v = Calc_CatHeat_State();
        U16(kwp_cec2) = (unsigned)v;
        U16(kwp_cec4) = (unsigned)(v >> 16);
    }
    U8(kwp_c369) = b;
    U8(kwp_resp_addr_lo) = (unsigned char)U16(kwp_cec2);
    U8(kwp_resp_addr_hi) = U8(kwp_cec3);
    U8(kwp_resp_cnt_lo) = (unsigned char)U16(kwp_cec4);
    U8(kwp_resp_cnt_hi) = U8(kwp_cec5);
    STATUS = 8;
}

void _near KWP_Flash_Cmd19_arm(void)
{
    unsigned lo = (unsigned)BUF_3, hi = (unsigned)(BUF_3 >> 16), ok;

    if (SEC < 6) {
        NRC = 0x31;
        return;
    }
    switch (U8(kwp_c369)) {
    case 1: ok = Is_CCP_Active(U16(kwp_cec2), U16(kwp_cec4), lo, hi); break;
    case 2: ok = RetC_1_142(U16(kwp_cec2), U16(kwp_cec4), lo, hi); break;
    case 0x40: ok = RetC_1_14c(U16(kwp_cec2), U16(kwp_cec4), lo, hi); break;
    default: ok = 0; break;
    }
    if (ok != 0) {
        MASK |= U8(kwp_c369);
        if (U8(kwp_c369) & 1)
            Set_ADDRSEL2_15a();
    }
    U8(kwp_resp_status2) = MASK;
    STATUS = 4;
}

void _near KWP_Flash_Cmd23_arm(void)
{
    if (SEC < 2) {
        NRC = 0x31;
        return;
    }
    set_dl(0xCEC6);
    U8(kwp_resp_status2) = (unsigned char)Flash_Compare_Block((unsigned char *)0xCEC6U, (const unsigned *)0x4C98U);
    U8(kwp_resp_addr_lo) = 0xD7;
    U8(kwp_resp_addr_hi) = U8(kwp_c368);
    U8(kwp_resp_cnt_lo) = MASK ^ U8(kwp_c368);
    STATUS = 5;
}

void _near KWP_Flash_Cmd27_arm(void)
{
    if (SEC < 4) {
        NRC = 0x31;
        return;
    }
    U8(kwp_resp_status2) = 2;
    U8(kwp_resp_addr_lo) = 1;
    STATUS = 4;
}

void _near KWP_Flash_Cmd16_arm(void)
{
    NRC = 0x36;
}

void _near KWP_Flash_Cmd24_arm(void)
{
    NRC = 0x36;
}

void _near KWP_Flash_Cmd25_arm(void)
{
    NRC = 0x36;
}

void _near KWP_Flash_Cmd32_arm(void)
{
    NRC = 0x36;
}

void _near KWP_Flash_Cmd34_arm(void)
{
    NRC = 0x36;
}

/* ---- the programming routines ---- */

void _near KWP_Flash_Cmd33_RoutineCtrl_ProgErase(void)
{
    unsigned char r;

    if (SEC < 4) {
        NRC = 0x31;
        return;
    }
    if (BUF < 0x12 || BUF > 0x15) {
        NRC = 0x32;
        return;
    }
    if (!(MASK & 0x40)) {
        NRC = 0x33;
        return;
    }
    switch (BUF) {
    case 0x12:
        r = Is_BL_Prog_Session();
        U8(kwp_c367) = r;
        if (r == 0)
            _putbit(1, lv_cp_act, 4);
        set_dl(kwp_c367__addr);
        U8(kwp_resp_status2) = 1;
        U8(kwp_resp_addr_lo) = 0xD1;
        break;
    case 0x13:
        if (!TST(lv_cp_act, 4)) {
            NRC = 0x32;
            return;
        }
        _putbit(1, lv_cp_act, 3);
        U8(kwp_resp_status2) = 0;
        U8(kwp_resp_addr_lo) = 0;
        break;
    case 0x14:
        if (!(TST(lv_cp_act, 4) && TST(lv_cp_act, 3))) {
            NRC = 0x32;
            return;
        }
        U8(kwp_c367) = call_to_RSW_from_prog_zone(U8(kwp_cmd_param));
        _putbit(0, lv_cp_act, 3);
        set_dl(kwp_c367__addr);
        U8(kwp_resp_status2) = 1;
        U8(kwp_resp_addr_lo) = 0xD2;
        break;
    default:
        set_dl(0xCEC6);
        U8(kwp_resp_status2) = (unsigned char)Flash_Compare_Block((unsigned char *)0xCEC6U, (const unsigned *)0x4CCEU);
        U8(kwp_resp_addr_lo) = 0xD3;
        break;
    }
    STATUS = 5;
}
