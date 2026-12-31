/* For the sources that call Canon's program and change it (cine_canon_api.c, cine_menu_canon_api.c, cine_dialog_canon_api.c): small stand-ins for the headers of Magic
 * Lantern that they include, whose own are left out. The source is compiled as C, as for the camera, behind this file (door_*.c); the test in C++ includes this file
 * too. The assembler of the hooks is left out: it is for the camera's processor. */
#ifndef CINE_FAKE_ML_HEADERS_H
#define CINE_FAKE_ML_HEADERS_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define _dryos_h_
#define _bmp_h_
#define _big_gui_h_
#define _menu_h_
#define _property_h_
#define _lens_h_
#define _tasks_h_
#define _patch_h_
#define _dryos_dialog_h_

#ifdef __cplusplus
extern "C" {
#endif
struct vram_info { uint8_t *vram; int pitch, width, height; };
struct patch
{
    uint8_t *addr;
    union { uint8_t *old_values; uint32_t old_value; };
    union { uint8_t *new_values; uint32_t new_value; };
    uint32_t size;
    const char *description;
    uint8_t is_instruction;
};
#define E_PATCH_CPU1_SUSPEND_FAIL 0x200     /* as in src/patch.h, included by door_ml_patch_mmu.c */
struct function_hook_patch { uint32_t patch_addr; uint8_t orig_content[8]; uint32_t target_function_addr; const char *description; };
struct event;
struct menu_entry { const char *name; };
extern int CURRENT_GUI_MODE, PLAY_OR_QR_MODE, RECORDING, lv;
#define CURRENT_GUI_MODE CURRENT_GUI_MODE       /* cine_ml.h asks whether there is one */
struct vram_info *get_yuv422_vram(void);
int is_movie_mode(void), gui_menu_shown(void), get_ms_clock(void);
uint32_t cine_core_number(void), cli(void);
void sei(uint32_t before), msleep(int ms);
int convert_f_patch_to_patch(struct function_hook_patch *in, struct patch *out, uint8_t *code);
uint32_t task_create_with_stack(const char *name, uint32_t priority, void *stack, uint32_t stack_size, void *entry, void *arg);
/* Functions of Canon's under the names that Magic Lantern gives them in stubs.S */
struct dialog;
struct msg_queue;
int32_t msg_queue_count(struct msg_queue *queue, uint32_t *count);
void dialog_redraw(struct dialog *dialog);
void *test_malloc(size_t bytes);
void test_free(void *memory);
#ifdef __cplusplus
}
#else
#define asm(...)
#define COUNT(x) ((int)(sizeof(x) / sizeof((x)[0])))
#define malloc test_malloc
#define free test_free
#endif

#endif
