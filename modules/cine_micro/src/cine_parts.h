#ifndef _cine_parts_h_
#define _cine_parts_h_

/* What this build of the module has. The Makefile says what each part is for, and leaves out the files of a part that is off; then the headers have empty
 * functions in their place. These numbers are for the few places where a row or a button goes with it. */

#ifdef CONFIG_CINE_MENU             /* the Canon-style menu (cine_menu.h) */
#define CINE_HAS_MENU 1
#else
#define CINE_HAS_MENU 0
#endif

#ifdef CONFIG_CINE_MEMORY_CHECK     /* the Memory Check, and that the diagrams wait for it (cine_memory.c) */
#define CINE_HAS_MEMORY_CHECK 1
#else
#define CINE_HAS_MEMORY_CHECK 0
#endif

#endif /* _cine_parts_h_ */
