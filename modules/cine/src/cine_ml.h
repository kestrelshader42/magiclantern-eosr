/* What the files of this module use of Magic Lantern and of Canon's program and what has no header for modules: declared once, here */
#ifndef _cine_ml_h_
#define _cine_ml_h_

#include <stdint.h>
#include "menu.h"
#include "gui-common.h"
#include "cine_camera.h"

extern uint32_t is_cpu1_ready;                                                  /* init.c */

/* patch_mmu.c. patch.h has them for the program itself only */
struct patch;
int mmu_reserve_pages_for_patches(const struct patch *patches, uint32_t count);
int mmu_try_remap_rom_page(uint32_t addr);
int apply_patches_together(struct patch *patches, uint32_t count);

/* tweaks.c: a short stop of the live view. It is there with FEATURE_ANAMORPHIC_PREVIEW and CONFIG_LV_DISPLAY_WINDOW */
int lv_stop_request(const char * what, int (*done)(void), int max_ms);
int lv_stop_pending(void);

int liveview_display_idle(void);                                                /* zebra.c */
extern struct menu_entry zebra_menus[];                                         /* zebra.c: the first rows of the page Overlay */
extern int config_dirty;                                                        /* menu.c: 1, the settings are saved with its next look */
int handle_common_events_by_feature(struct event *event);                       /* gui-common.c. 0: Canon does not get it */

/* Canon's functions in stubs.S */
int DISP_LayerOnPanel(int id, int layer, int a, int b), DISP_LayerOffPanel(int id, int layer, int a, int b);
int DISP_LayerOnEvf(int id, int layer, int a, int b), DISP_LayerOffEvf(int id, int layer, int a, int b);
int CtrlSrv_SetTimerAfter(int delay_ms, void (*cbr)(int, void *), void (*overrun_cbr)(int, void *), void *arg);
struct dialog;
int dialog_refresh(struct dialog *dialog);
void gui_enqueue_message(uint32_t class, uint32_t code, uint32_t arg2, uint32_t arg3);

/* The program has these from the camera's consts.h, a module does not */
#ifndef CURRENT_GUI_MODE
#define CURRENT_GUI_MODE (*(const volatile int *)CINE_GUI_MODE)
#define GUIMODE_PLAY 0x2002
#define GUIMODE_MENU 0x2003
#define PLAY_MODE (gui_state == GUISTATE_PLAYMENU && CURRENT_GUI_MODE == GUIMODE_PLAY)    /* for PLAY_OR_QR_MODE in gui-common.h */
#endif

#endif
