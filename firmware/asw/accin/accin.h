/*
 * The functions of asw/accin/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_ACCIN_ACCIN_H
#define ASW_ACCIN_ACCIN_H

/* accin_aj.c */
_Bool AccInDelay_SetIfLonger(unsigned v) __asm__("ACCINDELAY_SETIFLONGER");

#endif
