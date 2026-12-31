/* In place of the entry in Canon's menu, which cine_micro does not have: its two changes in Canon's program are never made */
#ifndef _cine_menu_hooks_h_
#define _cine_menu_hooks_h_
#define cine_hook_menu_text 0
#define cine_hook_menu_start 0
static inline uint32_t cine_menu_program_is_known(void) { return 0; }
#endif
