/*
 * The functions of asw/diagcp/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_DIAGCP_DIAGCP_H
#define ASW_DIAGCP_DIAGCP_H

/* diagcp_cdn.c */
void _near DiagCP_CDN_Check(void) __asm__("DIAGCP_CDN_CHECK");
unsigned char _near DiagCP_IntrState(void) __asm__("DIAGCP_INTRSTATE");
void Log_Event_f97a(void) __asm__("LOG_EVENT_F97A");

/* diagcp_cp_2.c */
long _near Calc_DiagCP_Dtp(int dtp, unsigned n, long acc) __asm__("CALC_DIAGCP_DTP");
unsigned _near Calc_DiagCP_Scale(long x) __asm__("CALC_DIAGCP_SCALE");
void _near DiagCP_Calc_ClMmv(void) __asm__("DIAGCP_CALC_CLMMV");
unsigned _near DiagCP_Calc_Vol(unsigned ar) __asm__("DIAGCP_CALC_VOL");
unsigned char _near Lookup_DiagCP_Vol(unsigned ar) __asm__("LOOKUP_DIAGCP_VOL");

/* diagcp_fault.c */
unsigned long _near DiagCP_Calc_DtpDyw(unsigned lim) __asm__("DIAGCP_CALC_DTPDYW");
void _near DiagCP_SetFaultState(unsigned char r) __asm__("DIAGCP_SETFAULTSTATE");

/* diagcp_intr.c */
void DiagCP_State_Dispatch(void) __asm__("DIAGCP_STATE_DISPATCH");

/* diagcp_nok.c */
void DiagCP_Collect_Samples(void) __asm__("DIAGCP_COLLECT_SAMPLES");
void DiagCP_Precond(void) __asm__("DIAGCP_PRECOND");
void DiagCP_Set_Config(void) __asm__("DIAGCP_SET_CONFIG");

#endif
