/* modules/cine/src/quick_row/cine_quick_items.c as in a build without the Canon-style menu and the Memory Check, for test_cine_left_out.cc */
#undef CONFIG_CINE_MENU
#undef CONFIG_CINE_MEMORY_CHECK
#define CINE_MEMORY_PROVEN        /* or there is no such build */
#include "../../src/quick_row/cine_quick_items.c"
