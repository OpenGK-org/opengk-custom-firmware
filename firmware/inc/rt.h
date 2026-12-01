/*
 * The segment-0FH runtime (asw/rt/, asw/sys/sys_div.c, asw/sys/sys_mul.c),
 * for C callers. The names are the OEM ones; what each function computes is
 * documented at its definition (rt_sat.c, sys_div.c, sys_mul.c).
 * The "8-bit" functions return a word of which only the low byte is defined.
 */
#ifndef RT_H
#define RT_H

long Sat_Add_S32(long a, long b) __asm__("SAT_ADD_S32");
int Sat_Add_S16(int a, int b) __asm__("SAT_ADD_S16");
unsigned Sat_Add_S8(unsigned a, unsigned b) __asm__("SAT_ADD_S8");
unsigned Sat_Add_S16_v2(unsigned a, int b) __asm__("SAT_ADD_S16_V2");
unsigned Add_Clamp_U8(unsigned a, unsigned b) __asm__("ADD_CLAMP_U8");
unsigned Sat_Add3_U16(unsigned a, unsigned b, unsigned c) __asm__("SAT_ADD3_U16");
unsigned Sat_Add_U8(unsigned a, unsigned b) __asm__("SAT_ADD_U8");
unsigned Add_r12_r13_Return_r4(unsigned a, unsigned b) __asm__("ADD_R12_R13_RETURN_R4");
unsigned long Sat_Add_U32(unsigned long a, unsigned long b) __asm__("SAT_ADD_U32");
unsigned Sat_Add_U16(unsigned a, unsigned b) __asm__("SAT_ADD_U16");
unsigned Interp_U16(unsigned x0, unsigned x1, unsigned frac) __asm__("INTERP_U16");
int Interp_S16(int x0, int x1, unsigned frac) __asm__("INTERP_S16");
unsigned long Interp_Lin_U32(unsigned long base, unsigned y1, unsigned frac) __asm__("INTERP_LIN_U32");
unsigned long Interp_Lin_S32(unsigned long base, int y1, unsigned frac) __asm__("INTERP_LIN_S32");

unsigned MulDiv_U16(unsigned a, unsigned b, unsigned c, unsigned d) __asm__("MULDIV_U16");
int Div_Q16_Round(int a, unsigned b) __asm__("DIV_Q16_ROUND");
int Div_S32_S16_Round(long x, int d) __asm__("DIV_S32_S16_ROUND");
unsigned Div_Frac_U16_Q16(unsigned a, unsigned b) __asm__("DIV_FRAC_U16_Q16");
unsigned multipied_r12_r13_UGT_r14_rets_r4(unsigned a, unsigned b, unsigned c)
    __asm__("MULTIPIED_R12_R13_UGT_R14_RETS_R4");
int Div_S16_Round_Sat(int a, unsigned b) __asm__("DIV_S16_ROUND_SAT");
unsigned Div_Ratio_U8_Sat(unsigned a, unsigned b) __asm__("DIV_RATIO_U8_SAT");
unsigned Div_U32_U16_Round(unsigned long n, unsigned d) __asm__("DIV_U32_U16_ROUND");

/* rt_ip2d.c: the interpolating 2D lookups. The descriptor is in page 28H
   (a constant offset such as 49CEH, through DPP1): (data offset, data
   page, axis offset, axis page). The byte-table ones return a byte. */
struct ip2d;
#define IP2D(addr) ((const struct ip2d *)(addr))
unsigned Get_IP_Word_2D_Table_DWord_YWord(const struct ip2d *t, unsigned x)
    __asm__("GET_IP_WORD_2D_TABLE_DWORD_YWORD");
unsigned char Get_IP_Byte_2D_Table_DWord_YWord(const struct ip2d *t, unsigned x)
    __asm__("GET_IP_BYTE_2D_TABLE_DWORD_YWORD");
unsigned char Get_IP_Byte_2D_Table_DWord_YByte(const struct ip2d *t, unsigned x)
    __asm__("GET_IP_BYTE_2D_TABLE_DWORD_YBYTE");
unsigned Get_IP_Word_2D_Table_DWord_YByte(const struct ip2d *t, unsigned x)
    __asm__("GET_IP_WORD_2D_TABLE_DWORD_YBYTE");

/* rt_ip3d.c: the interpolating 3D lookups, descriptor (data, page, axis 1,
   page, axis 2, page) in page 28H; R13 (x) goes with axis 1, R14 (y) with
   axis 2. The byte-table ones return a byte. */
struct ip3d;
#define IP3D(addr) ((const struct ip3d *)(addr))
unsigned Get_IP_Word_3D_Table_DWord_XWord_YWord(const struct ip3d *t, unsigned x, unsigned y)
    __asm__("GET_IP_WORD_3D_TABLE_DWORD_XWORD_YWORD");
unsigned char Get_IP_Byte_3D_Table_DWord_XWord_YByte(const struct ip3d *t, unsigned x, unsigned y)
    __asm__("GET_IP_BYTE_3D_TABLE_DWORD_XWORD_YBYTE");
unsigned Get_IP_Word_3D_Table_DWord_XWord_YByte(const struct ip3d *t, unsigned x, unsigned y)
    __asm__("GET_IP_WORD_3D_TABLE_DWORD_XWORD_YBYTE");
unsigned char Get_IP_Byte_3D_Table_DWord_XByte_YByte(const struct ip3d *t, unsigned x, unsigned y)
    __asm__("GET_IP_BYTE_3D_TABLE_DWORD_XBYTE_YBYTE");
unsigned Get_IP_Word_3D_Table_DWord_XByte_YWord(const struct ip3d *t, unsigned x, unsigned y)
    __asm__("GET_IP_WORD_3D_TABLE_DWORD_XBYTE_YWORD");
unsigned Get_IP_Word_3D_Table_DWord_XByte_YByte(const struct ip3d *t, unsigned x, unsigned y)
    __asm__("GET_IP_WORD_3D_TABLE_DWORD_XBYTE_YBYTE");
unsigned char Get_IP_Byte_3D_Table_DWord_XByte_YWord(const struct ip3d *t, unsigned x, unsigned y)
    __asm__("GET_IP_BYTE_3D_TABLE_DWORD_XBYTE_YWORD");
unsigned char Get_IP_Byte_3D_Table_DWord_XWord_YWord(const struct ip3d *t, unsigned x, unsigned y)
    __asm__("GET_IP_BYTE_3D_TABLE_DWORD_XWORD_YWORD");

/* rt_axis.c, rt_ip.c: the split lookups. An axis search (axis as page
   offset and page, CAL_POF/CAL_PAG of its label) leaves the index and
   fraction in RAM; a table read (the same) interpolates there. The byte
   tables return a byte. */
void Get_IP_Byte_X_Axis(unsigned off, unsigned pag, unsigned x) __asm__("GET_IP_BYTE_X_AXIS");
void Get_IP_Byte_Y_Axis(unsigned off, unsigned pag, unsigned x) __asm__("GET_IP_BYTE_Y_AXIS");
void Get_IP_Word_X_Axis(unsigned off, unsigned pag, unsigned x) __asm__("GET_IP_WORD_X_AXIS");
void Get_IP_Word_Y_Axis(unsigned off, unsigned pag, unsigned x) __asm__("GET_IP_WORD_Y_AXIS");
unsigned Get_IP_Word_2D_Table(unsigned off, unsigned pag) __asm__("GET_IP_WORD_2D_TABLE");
unsigned char Get_IP_Byte_2D_Table(unsigned off, unsigned pag) __asm__("GET_IP_BYTE_2D_TABLE");
unsigned Get_IP_Word_3D_Table(unsigned off, unsigned pag) __asm__("GET_IP_WORD_3D_TABLE");
unsigned char Get_IP_Byte_3D_Table(unsigned off, unsigned pag) __asm__("GET_IP_BYTE_3D_TABLE");
#define CAL_AT(n) CAL_POF(n), CAL_PAG(n)    /* the two arguments for a label */

/* sys_dword.c, sys_tab3d.c: the table reads at a breakpoint (not
   interpolated), descriptors as for rt_ip2d.c and rt_ip3d.c */
unsigned Get_Word_2D_Table_DWord_YWord(const struct ip2d *t, unsigned x)
    __asm__("GET_WORD_2D_TABLE_DWORD_YWORD");
unsigned Get_Byte_2D_Table_DWord_YWord(const struct ip2d *t, unsigned x)
    __asm__("GET_BYTE_2D_TABLE_DWORD_YWORD");
unsigned Get_Word_2D_Table_DWord_YByte(const struct ip2d *t, unsigned x)
    __asm__("GET_WORD_2D_TABLE_DWORD_YBYTE");
unsigned Get_Byte_2D_Table_DWord_YByte(const struct ip2d *t, unsigned x)
    __asm__("GET_BYTE_2D_TABLE_DWORD_YBYTE");
unsigned Get_Byte_3D_Table_DWord_XByte_YByte(const struct ip3d *t, unsigned x, unsigned y)
    __asm__("GET_BYTE_3D_TABLE_DWORD_XBYTE_YBYTE");
unsigned Get_Word_3D_Table_DWord_XByte_YByte(const struct ip3d *t, unsigned x, unsigned y)
    __asm__("GET_WORD_3D_TABLE_DWORD_XBYTE_YBYTE");
unsigned Get_Byte_3D_Table_DWord_XWord_YWord(const struct ip3d *t, unsigned x, unsigned y)
    __asm__("GET_BYTE_3D_TABLE_DWORD_XWORD_YWORD");

/* sys_axis.c, sys_far.c: the axis searches without a fraction (index to
   RAM) and the table reads at those indices */
void Get_Word_Y_Axis(unsigned off, unsigned pag, unsigned x) __asm__("GET_WORD_Y_AXIS");
void Get_Byte_X_Axis(unsigned off, unsigned pag, unsigned x) __asm__("GET_BYTE_X_AXIS");
void Get_Byte_Y_Axis(unsigned off, unsigned pag, unsigned x) __asm__("GET_BYTE_Y_AXIS");
unsigned Read_Table_Indexed(unsigned off, unsigned pag) __asm__("READ_TABLE_INDEXED");
unsigned Read_Byte_Far(unsigned off, unsigned pag) __asm__("READ_BYTE_FAR");
unsigned Read_Byte_Far_Scaled(unsigned off, unsigned pag) __asm__("READ_BYTE_FAR_SCALED");
unsigned Read_Word_Far(unsigned off, unsigned pag) __asm__("READ_WORD_FAR");

/* sys_mul.c */
int MulDiv_S16_c(int a, unsigned b, int c) __asm__("MULDIV_S16_C");
int MulDiv_Round_S16(unsigned a, int b, unsigned c) __asm__("MULDIV_ROUND_S16");
unsigned long Div_U32_U16_Round32(unsigned long n, unsigned d) __asm__("DIV_U32_U16_ROUND32");
int Clamp_S16_SignedLimit(int a, int lim) __asm__("CLAMP_S16_SIGNEDLIMIT");
unsigned Min_U16(unsigned a, unsigned b) __asm__("MIN_U16");
int Clamp_S16(int v, int lo, int hi) __asm__("CLAMP_S16");
unsigned Ramp_Down_U16(unsigned a, unsigned b, unsigned step) __asm__("RAMP_DOWN_U16");
int Ramp_Toward_S16(int a, int b, unsigned step) __asm__("RAMP_TOWARD_S16");
unsigned Clamp_U16(unsigned v, unsigned lo, unsigned hi) __asm__("CLAMP_U16");
unsigned Max_U16(unsigned a, unsigned b) __asm__("MAX_U16");
int Min_S16(int a, int b) __asm__("MIN_S16");
int Clamp_S16_3arg(int v, int lo, int hi) __asm__("CLAMP_S16_3ARG");
unsigned Clamp_U16_v2(unsigned v, unsigned lo, unsigned hi) __asm__("CLAMP_U16_V2");
unsigned Ramp_Toward_U16(unsigned a, unsigned b, unsigned step) __asm__("RAMP_TOWARD_U16");
int Max_S16(int a, int b) __asm__("MAX_S16");
int Mul_S16_Q9_Sat(int a, unsigned b) __asm__("MUL_S16_Q9_SAT");
unsigned Ramp_S16_Q5(unsigned a, unsigned b, unsigned c) __asm__("RAMP_S16_Q5");
unsigned SignByBit7_fe0f(unsigned a, unsigned b) __asm__("SIGNBYBIT7_FE0F");
int Mul_Q14_Sat_S16(int a, int b) __asm__("MUL_Q14_SAT_S16");
int MulDiv_S16_Sat(int a, unsigned b, unsigned c) __asm__("MULDIV_S16_SAT");
int Mul_Q15_Sat_Signed(int a, unsigned b) __asm__("MUL_Q15_SAT_SIGNED");
unsigned Mul_S16_Q7_Sat(unsigned a, unsigned b) __asm__("MUL_S16_Q7_SAT");
unsigned Read_MulDiv_MD(unsigned a, unsigned b) __asm__("READ_MULDIV_MD");
long Mul_S16_S32(int a, unsigned b) __asm__("MUL_S16_S32");
unsigned Mul_U16_Hi(unsigned a, unsigned b) __asm__("MUL_U16_HI");
int Mul_S16_Sat16(int a, unsigned b) __asm__("MUL_S16_SAT16");
unsigned Mul_Q15_Sat(unsigned a, unsigned b) __asm__("MUL_Q15_SAT");
unsigned Mul_U16_SatByte(unsigned a, unsigned b) __asm__("MUL_U16_SATBYTE");
int Mul_S16_Q15_Round(int a, int b) __asm__("MUL_S16_Q15_ROUND");
unsigned Mul_Shift_U16_Sat32(unsigned a, unsigned b, unsigned s) __asm__("MUL_SHIFT_U16_SAT32");
int Mul_S16_Hi(int a, unsigned b) __asm__("MUL_S16_HI");
int Mul_S16_Q23(int a, int b) __asm__("MUL_S16_Q23");
unsigned Mul_U16_Sat16(unsigned a, unsigned b) __asm__("MUL_U16_SAT16");
long MulDiv_S16_PSW(long x, unsigned c) __asm__("MULDIV_S16_PSW");
unsigned Mul_S8_Q7_Sat(unsigned a, unsigned b) __asm__("MUL_S8_Q7_SAT");
unsigned Ret_Const_fe0f(unsigned a, unsigned b) __asm__("RET_CONST_FE0F");
int MulDiv_S16_Sat_v2(int a, int b, int c) __asm__("MULDIV_S16_SAT_V2");
unsigned Mul_Frac_U16_Sat(unsigned a, unsigned b) __asm__("MUL_FRAC_U16_SAT");
int Mul_S16_Hi_EAA0(int a, unsigned b) __asm__("MUL_S16_HI_EAA0");
unsigned Mul_Frac_Sat_x2(unsigned a, unsigned b) __asm__("MUL_FRAC_SAT_X2");
int Read_MD_Signed(int a, unsigned b) __asm__("READ_MD_SIGNED");
unsigned long MulAdd_U32_Sat(unsigned long x, unsigned c) __asm__("MULADD_U32_SAT");
int Shl3_Sat_S16(int a) __asm__("SHL3_SAT_S16");
unsigned ArgMax_U16_Arr(const unsigned *p, unsigned n) __asm__("ARGMAX_U16_ARR");
unsigned Mul_Shift_U16_Sat(unsigned a, unsigned b, unsigned s) __asm__("MUL_SHIFT_U16_SAT");
int Max0_S16(int a) __asm__("MAX0_S16");
unsigned long Lsr_U32(unsigned long x, unsigned s) __asm__("LSR_U32");
int Mul_Shift_S16(int a, unsigned b, unsigned s) __asm__("MUL_SHIFT_S16");
int Sat_Sel_S16(unsigned lo, unsigned hi) __asm__("SAT_SEL_S16");
unsigned Sat_U16_IfOvf(unsigned lo, unsigned hi) __asm__("SAT_U16_IFOVF");
unsigned Abs_S16(int a) __asm__("ABS_S16");
unsigned Sel_Ovf_U16(unsigned a, unsigned b) __asm__("SEL_OVF_U16");
unsigned Sat_S8(int a) __asm__("SAT_S8");
unsigned Lsr_U32_Ovf(unsigned long x, unsigned s) __asm__("LSR_U32_OVF");
int Shl6_Sat_S16(int a) __asm__("SHL6_SAT_S16");
unsigned Sat_HiByte_ff(unsigned a) __asm__("SAT_HIBYTE_FF");
long Asr_S32(long x, unsigned s) __asm__("ASR_S32");
int SatNeg_To_7fff(int a) __asm__("SATNEG_TO_7FFF");
int Abs_S16_Safe(int a) __asm__("ABS_S16_SAFE");
unsigned Sat_Sub_S16_v2(unsigned a, unsigned b) __asm__("SAT_SUB_S16_V2");
unsigned Sub_Floor0_S16(unsigned a, unsigned b) __asm__("SUB_FLOOR0_S16");
int Sat_Sub_S16(int a, int b) __asm__("SAT_SUB_S16");
unsigned Abs_Diff_S16(int a, int b) __asm__("ABS_DIFF_S16");
unsigned sub_r12_13_ret_r4(unsigned a, unsigned b) __asm__("SUB_R12_13_RET_R4");
unsigned Abs_Diff_U16(unsigned a, unsigned b) __asm__("ABS_DIFF_U16");
unsigned sub_r12_r13_rets_r4(unsigned a, unsigned b) __asm__("SUB_R12_R13_RETS_R4");
unsigned Sat_Sub_S8(unsigned a, unsigned b) __asm__("SAT_SUB_S8");
unsigned subtract_r12_r13_negate_if_not_rets_r4(unsigned a, unsigned b) __asm__("SUBTRACT_R12_R13_NEGATE_IF_NOT_RETS_R4");
long Sat_Sub_S32(long a, long b) __asm__("SAT_SUB_S32");
int Sat_Sub_S16_Min(int a, int b) __asm__("SAT_SUB_S16_MIN");

#endif
