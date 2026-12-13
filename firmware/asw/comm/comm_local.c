/*
 * The KWP local-identifier services: 21H, read a local identifier (its
 * descriptor's variables, KWP_SID21_ResolveLID_Descriptor; or F0H, the one
 * 2CH defined: by identifier, records of 5 bytes, each a length, an
 * identifier and the offset of its first variable, or by memory, records
 * of 3 + bl_addr_size bytes, each a length and an address, big-endian),
 * 2CH, define F0H (its records checked: contiguous, within the
 * identifier's variables or, by memory, through the bootloader's range
 * check; 04H clears it), and 3BH, write identifier 90H (the VIN's
 * block, KWP_SID3B_WriteBlock90, USR0 the result) with the ignition on.
 *
 * The bootloader's range check (BL_Check_Address_Range_Access, its far
 * address at 20AH in page 0) is reached as the assembly did, through
 * App_CallFar_R5R4 with the address in R4:R5; it reads its parameter
 * block at 0E7C8H (kwp_range_chk_ptr, bl_mem_len, bl_mem_addr,
 * bl_addr_size, the NRC's address) and the 5 bytes copied from 0A28FAH
 * (the table of allowed regions: its far address, word-aligned since the
 * bootloader reads it with MOV, and its count) on the stack, both by page 3
 * and offset.
 * The assembly reached that block's words with EXTP #3; they are near RAM
 * here.
 *
 * All far, entries of the SID table; callers read nothing afterwards
 * (tools/callers.py). Replaces comm_local.a66.
 */
#include "tables.h"
#include <c166.h>
#include "zone_syms.h"
#include "kwp_ids.h"
#include "asw/asw.h"
#include "asw/sys/sys.h"
#include "bits.h"

void KWP_SID21_ReadDataByLocalId(void) __asm__("KWP_SID21_READDATABYLOCALID");
void KWP_SID2C_DynamicallyDefineLocalId(void) __asm__("KWP_SID2C_DYNAMICALLYDEFINELOCALID");
void KWP_SID3B_WriteDataByLocalId(void) __asm__("KWP_SID3B_WRITEDATABYLOCALID");

#define U8 ZS_U8
#define U16 ZS_U16
#define REQ ((unsigned char *)U16(kwp_req_ptr))
#define RXBUF 0xE558U                                   /* the request buffer */
#define DYNDEF ((unsigned char *)kwp_dyndef_rec_fmt__addr)               /* F0H's definition: kwp_dyndef_rec_fmt, ... */
#define DESC ((unsigned *)U16(kwp_lid_desc_ptr))        /* the variables' addresses */
/* the range check's parameter block (page 3) */
#define BLK 0x27C8U                                     /* kwp_range_chk_ptr, 0E7C8H */
#define CHK_PTR U16(kwp_range_chk_ptr)
#define MEM_ADDR (*(unsigned long *)bl_mem_addr__addr)
#define MEM_LEN (*(unsigned long *)bl_mem_len__addr)
#define ADDR_SIZE U8(bl_addr_size)
/* the far address of the bootloader's range check, page 0 */
#define BL_CHECK (*(const unsigned long _far *)_mkfp(0x020AU, 0))
#define REGIONS ((const unsigned char *)kwp_local_regions__near)       /* 0A28FAH, page 28H (DPP1) */
#define REGIONS_W ((const unsigned *)kwp_local_regions__near)

void KWP_SID21_ReadDataByLocalId(void)
{
    unsigned char *out = (unsigned char *)U16(kwp_buf_base), *def, n, fmt, len, j, k;
    unsigned char cnt = 1;
    unsigned total = 0;

    if (U16(kwp_msg_len) != 2) {
        U8(kwp_nrc) = KWP_NRC_0x79_WRONG_LENGTH;
        return;
    }
    U8(kwp_nrc) = 0;
    if (REQ[0] != KWP_RLID_0xF0_DYNAMIC) {
        KWP_SID21_ResolveLID_Descriptor(REQ[0]);
        if (U16(kwp_lid_desc_ptr) == 0) {
            U8(kwp_nrc) = KWP_NRC_0x12_SUBFUNCTION_NOT_SUPPORTED;
            return;
        }
        out++;
        while (U8(kwp_lid_len) != 0) {
            *out++ = *(const unsigned char *)DESC[cnt - 1];
            U8(kwp_lid_len)--;
            cnt++;
        }
        U16(kwp_msg_len) = cnt + 1U;
        return;
    }

    *(unsigned char *)U16(kwp_buf_base) = REQ[0];
    if (U16(kwp_dyndef_len) == 0) {
        U8(kwp_nrc) = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
        return;
    }
    n = U8(kwp_dyndef_count);
    total = 2;
    fmt = U8(kwp_dyndef_fmt);
    def = (unsigned char *)kwp_dyndef_fmt__addr;
    while (n != 0 && U8(kwp_nrc) == 0) {
        n--;
        def += 2;
        len = *def++;
        if (fmt == 1) {                                 /* by identifier */
            KWP_SID21_ResolveLID_Descriptor(*def);
            if (U16(kwp_lid_desc_ptr) == 0) {
                U8(kwp_nrc) = KWP_NRC_0x12_SUBFUNCTION_NOT_SUPPORTED;
            } else {
                def++;
                U16(kwp_lid_desc_ptr) = U16(kwp_lid_desc_ptr) - 2 + 2U * *def;
                def++;
            }
        } else if (fmt == 3) {                          /* by memory */
            CHK_PTR = (unsigned)def;
            MEM_ADDR = 0;
            for (k = ADDR_SIZE; k > 0; k--) {
                MEM_ADDR = (MEM_ADDR << 8) + *(unsigned char *)CHK_PTR;
                CHK_PTR++;
            }
            def += ADDR_SIZE;
        } else {
            U8(kwp_nrc) = KWP_NRC_0x12_SUBFUNCTION_NOT_SUPPORTED;
        }
        for (j = 0; len != 0 && total <= U16(kwp_buf_limit) && U8(kwp_nrc) == 0; len--, j++, total++) {
            if (fmt == 1)
                out[1 + j] = *(const unsigned char *)DESC[j];
            else if (fmt == 3)
                out[1 + j] = *(const unsigned char *)((unsigned)MEM_ADDR + j);
        }
        out += j;
    }
    if (U8(kwp_nrc) == 0)
        U16(kwp_msg_len) = total;
}

void KWP_SID2C_DynamicallyDefineLocalId(void)
{
    unsigned char off = 0, mode = 0, rs = 0;
    unsigned count = 0;

    if (REQ[0] != KWP_RLID_0xF0_DYNAMIC) {
        U8(kwp_nrc) = KWP_NRC_0x12_SUBFUNCTION_NOT_SUPPORTED;
    } else if (U16(kwp_msg_len) <= 2) {
        U8(kwp_nrc) = KWP_NRC_0x79_WRONG_LENGTH;
    } else if (U16(kwp_msg_len) == 3 && REQ[1] == KWP_DEFINE_0x04_CLEAR) {
        U16(kwp_dyndef_len) = 0;
        U16(kwp_msg_len) = 2;
        U8(kwp_nrc) = 0;
    } else {
        if (U16(kwp_dyndef_len) != 0) {
            U8(kwp_nrc) = KWP_NRC_0x50_UPLOAD_NOT_ACCEPTED;
        } else {
            off = (unsigned char)(U16(kwp_req_ptr) - RXBUF) - 1;
            U8(kwp_nrc) = 0;
            U16(kwp_req_ptr)++;
            mode = REQ[0];
            if (mode == KWP_DEFINE_0x01_BY_LOCAL_ID)
                rs = 5;
            else if (mode == KWP_DEFINE_0x03_BY_MEMORY)
                rs = ADDR_SIZE + 3;
            else
                U8(kwp_nrc) = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
        }
        if (U8(kwp_nrc) == 0) {
            if ((U16(kwp_msg_len) - 2) % rs != 0) {
                U8(kwp_nrc) = KWP_NRC_0x79_WRONG_LENGTH;
            } else {
                count = (U16(kwp_msg_len) - 2) / rs;
                U8(kwp_dyndef_count) = (unsigned char)count;
            }
        }
        while (U8(kwp_nrc) == 0 && (unsigned char)count != 0) {
            unsigned char *req = REQ;

            MEM_LEN = req[2];
            if (MEM_LEN == 0 || req[0] != mode)
                U8(kwp_nrc) = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
            else if ((unsigned char)count > 1 && req[1] + MEM_LEN - req[1 + rs] != 0)
                U8(kwp_nrc) = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;                     /* not contiguous */
            if (U8(kwp_nrc) != 0) {
                U8(kwp_nrc) = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
                break;
            }
            if (mode == KWP_DEFINE_0x01_BY_LOCAL_ID) {
                KWP_SID21_ResolveLID_Descriptor(req[3]);
                if (U16(kwp_lid_desc_ptr) == 0)
                    U8(kwp_nrc) = KWP_NRC_0x12_SUBFUNCTION_NOT_SUPPORTED;
                else if (req[4] + MEM_LEN - 1 > U8(kwp_lid_len) || req[4] == 0)
                    U8(kwp_nrc) = KWP_NRC_0x31_REQUEST_OUT_OF_RANGE;
            } else if (mode == KWP_DEFINE_0x03_BY_MEMORY) {
                /* words: the bootloader reads the table's far address with
                   MOV, which traps at an odd address */
                unsigned frame[3];

                MEM_LEN = req[2];
                CHK_PTR = (unsigned)(req + 3);
                frame[0] = REGIONS_W[0];
                frame[1] = REGIONS_W[1];
                *(unsigned char *)&frame[2] = REGIONS[4];
                App_CallFar_R5R4(BLK, 3, (unsigned)frame & 0x3FFF, 3, BL_CHECK);
            } else {
                U8(kwp_nrc) = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
            }
            count = (count & 0xFF00) | (unsigned char)(count - 1);
            U16(kwp_req_ptr) += rs;
        }
        if (U8(kwp_nrc) == 0) {
            U16(kwp_dyndef_len) = U16(kwp_msg_len);
            U8(kwp_dyndef_rec_fmt) = U8(kwp_req_sid);
            for (count = 1; count < U16(kwp_msg_len); count++)
                DYNDEF[count] = ((unsigned char *)RXBUF)[off + count];
            U16(kwp_msg_len) = 2;
        }
    }
    U16(kwp_req_ptr) = U16(kwp_buf_base);
}

void KWP_SID3B_WriteDataByLocalId(void)
{
    if (REQ[0] != KWP_WLID_0x90_VIN) {
        _putbit(0, kwp_comms_flags, 15);
        return;
    }
    if (!FLAG(lv_igk)) {
        U8(kwp_nrc) = KWP_NRC_0x22_CONDITIONS_NOT_CORRECT;
        return;
    }
    if (U16(kwp_msg_len) != 0x13) {
        U8(kwp_nrc) = KWP_NRC_0x79_WRONG_LENGTH;
        return;
    }
    if (KWP_SID3B_WriteBlock90(REQ + 1)) {
        U16(kwp_msg_len) = 2;
        U8(kwp_nrc) = 0;
    } else {
        U8(kwp_nrc) = KWP_NRC_0x40_DOWNLOAD_NOT_ACCEPTED;
    }
}
