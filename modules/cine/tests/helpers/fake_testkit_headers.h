/* In front of the sources of the Cine self-tests and of the Memory Check (door_cine_testkit*.c, door_cine_selftest*.c), and of their tests in C++: the little of
 * Magic Lantern that they use, in place of its own headers. fake_testkit_camera.h has the functions. */
#ifndef CINE_FAKE_CHECK_HEADERS_H
#define CINE_FAKE_CHECK_HEADERS_H

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define _dryos_h_
#define _big_gui_h_
#define _bmp_h_
#define _menu_h_
#define _dryos_gui_common_h_
#define _property_h_
#define _propvalues_h_
#define _lens_h_
#define _version_h_
#define _tasks_h_
#define _powersave_h_
#define _battery_h_
#define fio_5d3_h

enum { COLOR_BLACK, COLOR_WHITE, COLOR_RED, COLOR_GREEN1, FONT_MED = 0x10, FONT_LARGE = 0x20 };
#define FONT(font, color, ground) ((font) + (color))
#define GUIMODE_PLAY 2
#define GUIMODE_MENU 3
#define CURRENT_GUI_MODE gui_mode

#ifdef __cplusplus
extern "C" {
#endif
struct event;
struct card_file;
struct menu_entry { const char *name; void *priv, *select; void (*update)(void); const char *help, *help2; };
struct dryos_sysmem_info { uint32_t free; };
#define MENU_UPDATE_FUNC(name) void name(void)
#define MENU_SET_VALUE menu_set_value

extern int lv, RECORDING, gui_mode;
extern const char *build_version;
int get_ms_clock(void);
void msleep(int ms);
int is_movie_mode(void);
int liveview_display_idle(void);
int gui_menu_shown(void);
void gui_stop_menu(void);
void powersave_prohibit(void);
void powersave_permit(void);
void *task_create_with_stack(const char *name, uint32_t priority, void *stack, uint32_t bytes, void *entry, void *argument);
void bmp_printf(int font, int x, int y, const char *format, ...);
void redraw(void);
void NotifyBox(int ms, const char *format, ...);
struct card_file *FIO_CreateFile(const char *name);
int FIO_WriteFile(struct card_file *file, const void *from, int bytes);
void FIO_CloseFile(struct card_file *file);
uint32_t FIO_GetFileSize_direct(const char *name);
void *get_shooting_card(void);
int get_free_space_32k(const void *card);
int GetBatteryLevel(void);
int sysmem_get_info(struct dryos_sysmem_info *info);
void menu_add(const char *page, struct menu_entry *entries, int count);
void menu_set_value(const char *format, ...);
uint32_t cli(void);
void sei(uint32_t before);
void *check_malloc(size_t bytes);
void check_free(void *memory);
int canons_vsnprintf(char *to, size_t size, const char *format, va_list values);
int ml_snprintf(char *to, size_t size, const char *format, ...);
#ifdef __cplusplus
}
#else
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define FILE struct card_file
#define TASK_LOOP for (int turns = 0; turns < 2; turns++)
#define malloc check_malloc
#define free(memory) check_free(memory)
#define vsnprintf canons_vsnprintf
#define snprintf ml_snprintf
#endif

#endif
