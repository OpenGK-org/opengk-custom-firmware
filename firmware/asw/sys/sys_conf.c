/*
 * The lambda and canister purge variant coding: conf_lam (c_conf_lam 1 or
 * 2: a lambda probe, flags_fd8e bit 0) and conf_cp from c_conf_cp and the
 * probe (1: 1; 2: 1 without the probe, else 2; 3: 3 with c_conf_lam 2,
 * 2 with 1, else 1; anything else 0).
 *
 * Both far; Set_Conf_VS (cop.c) calls them and reads nothing they leave.
 * Split from sys_stack.a66, which keeps Power_Latch_End (the reset
 * after a reprogramming: the watchdog loops and SRST) and
 * App_CallFar_R5R4.
 */
#include <c166.h>
#include "zone_syms.h"
#include "bits.h"
#include "cal.h"
#include "asw/sys/sys.h"

void Calc_Conf_Lam(void)
{
    _Bool lam = c_conf_lam == 1 || c_conf_lam == 2;

    PUTFLAG(lam, conf_lam_fitted);
    ZS_U8(conf_lam) = lam;
}

void Calc_Conf_CP(void)
{
    unsigned char c;

    switch (c_conf_cp) {
    case 1:
        c = 1;
        break;
    case 2:
        c = ZS_U8(conf_lam) == 0 ? 1 : 2;
        break;
    case 3:
        c = ZS_U8(conf_lam) == 2 ? 3 : ZS_U8(conf_lam) == 1 ? 2 : 1;
        break;
    default:
        c = 0;
        break;
    }
    ZS_U8(conf_cp) = c;
}
