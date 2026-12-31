/* modules/cine/src/menu/cine_panel_lines.c as in a build without the Canon-style menu and the Memory Check, for test_cine_left_out.cc */
#undef CONFIG_CINE_MENU
#undef CONFIG_CINE_MEMORY_CHECK
#define CINE_MEMORY_PROVEN        /* or there is no such build */
#include "../../src/menu/cine_panel_lines.c"
