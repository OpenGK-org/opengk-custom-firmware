/*
 * The functions of asw/conf/ that other modules call. One section per defining
 * module; the definition's own comment says what each one does.
 */
#ifndef ASW_CONF_CONF_H
#define ASW_CONF_CONF_H

/* conf_ls.c */
void Reset_LS_State_Group_1(void) __asm__("RESET_LS_STATE_GROUP_1");
void Reset_LS_State_Group_2(void) __asm__("RESET_LS_STATE_GROUP_2");
void Reset_LS_State_Group_3(void) __asm__("RESET_LS_STATE_GROUP_3");

#endif
