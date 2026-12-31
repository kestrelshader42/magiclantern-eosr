/* The gain and the points before the grid is drawn are private to the vectorscope. */
#include "dryos.h"
#include "bmp.h"
#include "menu.h"
#include "tasks.h"
#include <stdarg.h>
#include <stdio.h>
#include "../../../../src/vectorscope.c"

struct overlay_takeover overlay_takeover = { -1, -1, -1, -1, -1, -1 };
struct bmp_ov_loc_size os;
int y_times_BMPPITCH_cache[BMP_H_PLUS - BMP_H_MINUS];
uint32_t ml_refresh_display_needed;
static uint8_t screen[BMP_VRAM_SIZE + 0x10000];
uint8_t *bmp_vram(void) { return screen + 0x8000; }
void bzero32(void *at, size_t bytes) { memset(at, 0, bytes); }

void *__mem_malloc(size_t bytes, unsigned int flags, const char *name, unsigned int line)
{
    static uint8_t memory[256 * 256];
    return bytes <= sizeof(memory) ? memory : NULL;
}

void *bmp_lock;
static int locks;
void *AcquireRecursiveLock(void *lock, int n)
{
    ++locks;
    return lock;
}

void *ReleaseRecursiveLock(void *lock)
{
    --locks;
    return lock;
}

int screen_locks(void) { return locks; }

void prepare_screen(void)
{
    for (int y = BMP_H_MINUS; y < BMP_H_PLUS; ++y)
        y_times_BMPPITCH_cache[y - BMP_H_MINUS] = y * BMPPITCH;
}

int screen_has_ink(void)
{
    for (size_t i = 0; i < sizeof(screen); ++i)
        if (screen[i])
            return 1;
    return 0;
}

void page_visibility(int show) { overlay_takeover.vectorscope = show; }
void page_gain(int gain) { overlay_takeover.vectorscope_gain = gain; }
void user_gain(int gain) { vectorscope_gain = gain; }
int saved_gain(void) { return vectorscope_gain; }

int count_points(int *right, int *down)
{
    int count = 0;
    for (int y = 0; y < 256; ++y)
        for (int x = 0; x < 256; ++x)
            if (vectorscope[y * 256 + x])
            {
                ++count;
                *right = x - 128;
                *down = y - 128;
            }
    return count;
}

int red_at_right(int distance)
{
    return vectorscope[128 * 256 + 128 + distance] == 255 - COLOR_RED;
}
