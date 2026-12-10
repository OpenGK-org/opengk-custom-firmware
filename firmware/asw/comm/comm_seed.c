/*
 * CCP GET_SEED (12H) and UNLOCK (13H). CCP_GetSeed_0x12: the response
 * object of the command (cmd[2] -> +4) framed 0FAFFH, the request's 8
 * bytes from cmd + 5 copied to its data at +7, then 0E7FFH; no seed is
 * generated (as in the assembly). CCP_Unlock_0x13: with the CAN interrupt masked
 * (XP1IC.6), the key (cmd[6..7]) goes into the list whose head the
 * command's descriptor holds (cmd[2] -> +8): a list whose words are the
 * next node's address. An empty list takes the key as its first node,
 * and the response object (cmd[2] -> +4) is framed 0FAFFH, the 8 bytes
 * from key + 3 copied to its data at +7, its words +2/+4 from key + 0CH/
 * 0EH when the byte at key + 2 is 1, then 0E7FFH. Otherwise the list is
 * walked to its end or to the key and the key stored there. The key is
 * never checked against the seed: any key unlocks (as in the assembly).
 *
 * Both far; their callers read RL4 (0) or nothing (tools/callers.py). Replaces
 * comm_seed.a66.
 */
#include <c166.h>
#include <reg167.h>
#include "asw/comm/comm.h"

unsigned char CCP_GetSeed_0x12(unsigned char *cmd)
{
    volatile unsigned *obj = (volatile unsigned *)*(unsigned *)(*(unsigned *)(cmd + 2) + 4);  /* a CAN message object */

    *obj = 0xFAFF;
    Move_xFF_items__from_PTR_R12_to_PTR_R13((unsigned char *)obj + 7, cmd + 5, 8);
    *obj = 0xE7FF;
    return 0;
}

unsigned char CCP_Unlock_0x13(unsigned char *cmd)
{
    unsigned desc = *(unsigned *)(cmd + 2);
    unsigned *p = *(unsigned **)(desc + 8);
    unsigned key = *(unsigned *)(cmd + 6);

    _putbit(0, XP1IC, 6);
    if (*p != 0) {
        while (*p != 0 && *p != key)
            p = (unsigned *)*p;
        *p = key;
        _putbit(1, XP1IC, 6);
    } else {
        volatile unsigned *obj;                         /* a CAN message object */
        const unsigned char *k = (const unsigned char *)key;

        *p = key;
        _putbit(1, XP1IC, 6);
        obj = (volatile unsigned *)*(unsigned *)(*(unsigned *)(cmd + 2) + 4);
        *obj = 0xFAFF;
        Move_xFF_items__from_PTR_R12_to_PTR_R13((unsigned char *)obj + 7, k + 3, 8);
        if (k[2] == 1) {
            obj[1] = *(const unsigned *)(k + 0x0C);
            obj[2] = *(const unsigned *)(k + 0x0E);
        }
        *obj = 0xE7FF;
    }
    return 0;
}
