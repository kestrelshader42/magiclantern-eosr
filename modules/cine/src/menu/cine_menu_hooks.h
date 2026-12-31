#ifndef _cine_menu_hooks_h_
#define _cine_menu_hooks_h_

/* Between cine_menu_canon_api.c, which has the two changes for the entry in Canon's menu, and cine_hooks_driver.c, which puts them in. */

#include <stdint.h>
#include "cine_parts.h"

#ifdef CONFIG_CINE_MENU
void cine_hook_menu_text(void) __attribute__((noreturn));
void cine_hook_menu_start(void) __attribute__((noreturn));
#else
#define cine_hook_menu_text 0       /* never wanted: cine_menu_want() */
#define cine_hook_menu_start 0
#endif
uint32_t cine_menu_program_is_known(void); /* 1: everything of Canon's that pages and quick row use is as expected (cine_dialog_canon_api.c) */
uint32_t cine_menu_is_hooked(void);      /* 1: both changes are in Canon's program */
void cine_menu_want(uint32_t entry, uint32_t row);    /* the entry in Canon's menu; the quick row, a button or a page needs the task */
uint32_t cine_menu_status(void);      /* enum cine_why */

#endif /* _cine_menu_hooks_h_ */
