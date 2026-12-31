/* The made-up camera for test_cine_micro.py: what cine.c takes from Magic Lantern, for a PC. Its memory and its behavior are in fake_camera.c */
#ifndef _fake_camera_h_
#define _fake_camera_h_
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

struct config_var { int *value; };
struct config_var *module_get_config_var(const char *name);
struct patch { uint8_t *addr; uint32_t old_value, new_value, size; const char *description; uint8_t is_instruction; };
#define MAX_PATCHES 64
int mmu_reserve_pages_for_patches(const struct patch *patches, uint32_t count);
int stop_cpu1_for_patches(const struct patch *patches, uint32_t count, uint32_t timeout_us, int *stopped);
void let_cpu1_go_on_after_patches(void);
int unpatch_memory(uintptr_t addr);
struct mmu_L2_page_info { uint8_t *phys_mem[16], *L2_table; uint32_t virt_page_mapped, in_use; };
extern struct mmu_config
{
    uint32_t max_L2_tables;
    struct mmu_L2_page_info *L2_tables;
    uint32_t max_64k_pages_remapped;
    uint8_t *phys_mem_pages;
    uint32_t runtime_64k_pages;
} global_mmu_conf;
extern uint32_t patch_max_irqoff_us, mmu_patch_max_irqoff_us;
int GetFreeMemForMalloc(void), GetSizeOfMaxRegion(int *size);
extern int num_patches, lv, recording, video_mode_fps;
#define RECORDING recording
#define CURRENT_GUI_MODE (*(volatile int *)word_at(CINE_GUI_MODE))
#define streq(a, b) (!strcmp(a, b))
uint32_t *word_at(uint32_t address);

extern struct mmu_release_stats { uint32_t pages_released, blocks_freed; } mmu_release_stats;
void NotifyBox(int ms, const char *fmt, ...), NotifyBoxHide(void);
uint32_t cli(void);
void sei(uint32_t before), msleep(int ms);
uint64_t get_us_clock(void);
int get_ms_clock(void), is_movie_mode(void), gui_menu_shown(void), liveview_display_idle(void), GetFreeMemForAllocateMemory(void);
int lv_stop_request(const char *what, int (*done)(void), int max_ms), lv_stop_pending(void);
int module_get_next_loaded(int module);
const char *module_get_name(int module);
FILE *FIO_CreateFileOrAppend(const char *name);
int FIO_WriteFile(FILE *f, const void *from, int bytes), FIO_CloseFile(FILE *f), FIO_RemoveFile(const char *name);
int FIO_GetFileSize(const char *name, uint32_t *size);
#endif
