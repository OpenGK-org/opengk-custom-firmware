/*
 * The functions of asw/dtp/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_DTP_DTP_H
#define ASW_DTP_DTP_H

/* dtp_cp.c */
void _near Acq_DiagCP_Pressure(void) __asm__("ACQ_DIAGCP_PRESSURE");
void _near Delay_Dc397(int p) __asm__("DELAY_DC397");
void DiagCP_Acq_Dtp(void) __asm__("DIAGCP_ACQ_DTP");

#endif
