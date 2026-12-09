__attribute__((nomerge)) void __c166_putbit(int __value,
                                            volatile void *__operand,
                                            unsigned int __bitoffset);
unsigned __attribute__((section(".c166.near"))) BL_Routine_ComputeChecksum(void) __asm__("BL_ROUTINE_COMPUTECHECKSUM");
unsigned char BL_CheckRoutinePreconditions(unsigned idx, unsigned p2, unsigned p3)
    __asm__("BL_CHECKROUTINEPRECONDITIONS");
unsigned char BL_Routine_VerifyAndRunMTOS(void) __asm__("BL_ROUTINE_VERIFYANDRUNMTOS");
typedef void (*fn0)(void);
static int allowed(unsigned char level)
{
    return ((*(unsigned char *)(0xE65DU)) & level) && BL_CheckRoutinePreconditions((*(unsigned char *)(0xE65CU)), 1, 1) != 0;
}
void KWP_BL_SID_31_StartRoutineByAddress(void)
{
    unsigned char s;
    if (!(((*(unsigned *)(0xE548U)) == 2 && ((*(unsigned char *)(0xE7C5U)) == 0 || (*(unsigned char *)(0xE7C5U)) == 5)) || ((_Bool)((((*(volatile unsigned int *)0xFD00U)) >> (11)) & 1)))) {
        (*(unsigned char *)(0xE661U)) = 0x22;
        return;
    }
    if ((*(unsigned char **)0xE550U)[0] <= 1) {
        if (!((_Bool)((((*(volatile unsigned int *)0xFD00U)) >> (11)) & 1))) {
        }
        if (!((_Bool)((((*(volatile unsigned int *)0xFD0AU)) >> (5)) & 1))) {
            if ((*(unsigned char *)(0xE7C3U)) != 0) {
                (*(unsigned char *)(0xE661U)) = 0x22;
            } else
                ((fn0)(*(const unsigned long __attribute__((address_space(2))) *)(0x0027AUL)))();
        }
    }
    switch ((*(unsigned char **)0xE550U)[0]) {
    case 0x02:
        if (!allowed(4)) {
            return;
        }
        if (((_Bool)((((*(volatile unsigned int *)0xFD00U)) >> (11)) & 1))) {
            if (((*(unsigned *)(0xE7B6U)) & 0x108) == 0x108) {
                if (!(BL_Routine_ComputeChecksum() & 0x80))
                    (*(unsigned char *)(0xE661U)) = 0x22;
            } else
                __c166_putbit((1) ? 1 : 0, (volatile void *)&((*(volatile unsigned int *)0xFD00U)), (10));
        } else {
            (*(unsigned *)(0xE7B6U)) |= 0x84;
        }
        return;
    case 0x03:
        if (!allowed(4)) {
            (*(unsigned char *)(0xE661U)) = 0x33;
        }
        if (!allowed(2)) {
            (*(unsigned char *)(0xE661U)) = 0x33;
            s = BL_Routine_VerifyAndRunMTOS();
            if (s == 1)
                __c166_putbit((1) ? 1 : 0, (volatile void *)&((*(volatile unsigned int *)0xFD00U)), (10));
        } else if ((*(unsigned *)(0xE548U)) == 2)
        (*(unsigned char *)(0xE661U)) = 0x12;
    }
}