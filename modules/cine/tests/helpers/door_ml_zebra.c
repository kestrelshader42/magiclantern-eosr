/* The overlay rows, display presets and waveform buffer are private to zebra.c.
 * Give them a clean live view with one brightness and color. */
#include "dryos.h"
#include "bmp.h"
#include "menu.h"
#include "tasks.h"
#include <stdarg.h>
#include <stdio.h>
/* Cameras without a histogram row have nothing to hide. Exercise the same code on every camera. */
#ifndef FEATURE_HISTOGRAM
#define FEATURE_HISTOGRAM
#endif
#undef LV_OVERLAYS_MODE
#undef DISPLAY_IS_ON
#define DISPLAY_IS_ON 1
#define LV_OVERLAYS_MODE 3  /* Canon's screen without text */
#include "../../../../src/zebra.c"

/* The menu also links these tools. None should run when choosing or drawing the diagrams. */
extern void unexpected_call(const char *name) __attribute__((noreturn));
#define NEVER(name) \
    void unexpected_##name(void) { unexpected_call(#name); } \
    extern __typeof__(name) name __attribute__((alias("unexpected_" #name)));

NEVER(bmp_printf)
NEVER(msleep)
NEVER(menu_toggle_submenu)
NEVER(idle_wakeup_reset_counters)
NEVER(idle_globaldraw_en)
NEVER(idle_globaldraw_dis)
NEVER(canon_gui_front_buffer_disabled)
NEVER(get_ml_topbar_pos)
NEVER(get_ml_bottombar_pos)
NEVER(hist_print)
NEVER(raw_histo_update)
NEVER(falsecolor_display_palette)
NEVER(falsecolor_display)
NEVER(fake_simple_button)
NEVER(display_on)
NEVER(clrscr)
NEVER(bmp_on)

/* These two have no declaration in the headers. */
void unexpected_rect(void) { unexpected_call("lv_image_rect"); }
void unexpected_frame(void) { unexpected_call("rec_frame_size_now"); }
__asm__(".globl lv_image_rect\n.set lv_image_rect, unexpected_rect\n"
        ".globl rec_frame_size_now\n.set rec_frame_size_now, unexpected_frame\n");

int lv, lv_disp_mode, falsecolor_draw, expsim = 1;
struct font font_med, font_large;
int get_expsim(void) { return expsim; }
int streq(const char *a, const char *b) { return !strcmp(a, b); }
static int vectorscope_user;
int vectorscope_should_draw(void) { return vectorscope_user; }
void vectorscope_request_draw(int flag) { vectorscope_user = flag; }
int falsecolor_palette;
int hist_draw, hist_type, hist_warn, hist_log;
bool is_movie_mode(void) { return 0; }
void *bmp_lock;
void *AcquireRecursiveLock(void *lock, int n) { return 0; }
void *ReleaseRecursiveLock(void *lock) { return 0; }

int has_overlay_row(const char *name)
{
    for (int i = 0; i < COUNT(zebra_menus); ++i)
        if (streq(zebra_menus[i].name, name))
            return 1;
    return 0;
}

void choose_waveform(int user, int page)
{
    waveform_draw = user;
    overlay_takeover.waveform = page;
}

void choose_size(int user, int page)
{
    waveform_size = user;
    overlay_takeover.waveform_size = page;
}

void choose_vectorscope(int user, int page)
{
    vectorscope_user = user;
    overlay_takeover.vectorscope = page;
}

void choose_histogram(int user, int page)
{
    hist_draw = user;
    overlay_takeover.histogram = page;
}

void choose_false_color(int user, int page)
{
    falsecolor_draw = user;
    overlay_takeover.false_color = page;
}

int user_waveform(void) { return waveform_draw; }
int user_size(void) { return waveform_size; }
int page_waveform(void) { return overlay_takeover.waveform; }
int page_false_color(void) { return overlay_takeover.false_color; }
int waveform_fullscreen(void) { return WAVEFORM_FULLSCREEN; }
int waveform_factor(void) { return WAVEFORM_FACTOR; }

int save_preset(void)
{
    disp_mode = 1;
    update_disp_mode_bits_from_params();
    return disp_mode_a;
}

void load_preset(int bits)
{
    disp_mode = 1;
    disp_mode_a = bits;
    update_disp_mode_params_from_bits();
}

static uint32_t picture[360 * 480];
static struct vram_info live = { .vram = (uint8_t *)picture, .width = 720, .pitch = 1440, .height = 480 };
struct vram_info vram_lv = { .pitch = 1440 };
struct trans2d bm2lv = { .sx = 1024, .sy = 1024 };
int bm2lv_x_cache[BMP_W_PLUS - BMP_W_MINUS];
struct bmp_ov_loc_size os = { .x_max = 720, .x_ex = 720, .y_max = 480, .y_ex = 480 };
struct Histogram histogram;
int yuv2rgb_RV[256], yuv2rgb_GU[256], yuv2rgb_GV[256], yuv2rgb_BU[256];
int lv_dispsize = 1, shooting_mode, ml_started = 1, gui_state = GUISTATE_IDLE, idle_globaldraw_disable;
int __recording, lv_paused, mirror_down, console_visible, ext_monitor_hdmi, _ext_monitor_rca;
volatile int pc_gui_mode;
uint32_t ml_refresh_display_needed;
struct dialog *LiveViewApp_dialog = (struct dialog *)8;
int get_ms_clock(void) { return 5000; }
int lv_display_is_evf(void) { return 0; }
int hdmi_info_screen_shown(void) { return 0; }
int bmp_is_on(void) { return 1; }
int job_state_ready_to_take_pic(void) { return 1; }
int is_pure_play_movie_mode(void) { return 0; }
int get_digic_iso_gain_photo(void) { return 1024; }
int get_screen_layout(void) { return SCREENLAYOUT_3_2; }
void bzero32(void *buf, size_t len) { memset(buf, 0, len); }

void *__mem_malloc(size_t len, unsigned int flags, const char *file, unsigned int line)
{
    static uint32_t room[0x10000];
    if (len > sizeof(room))
        unexpected_call("allocation larger than the waveform buffer");
    return room;
}

struct vram_info *get_yuv422_vram(void) { return &live; }
static uint8_t screen[BMP_VRAM_SIZE + 0x10000];
uint8_t *bmp_vram(void) { return screen + 0x8000; }
int scope_starts, scope_points, scope_draws, histograms_drawn, overlay_menu_open, frames;
void vectorscope_start(void) { ++scope_starts; }
void vectorscope_addpixel(int y, int u, int v) { ++scope_points; }
void vectorscope_redraw(void) { ++scope_draws; }
void hist_draw_image(unsigned x, unsigned y) { ++histograms_drawn; }
int menu_active_and_not_hidden(void) { return overlay_menu_open; }
int gui_menu_shown(void) { return overlay_menu_open; }
void bmp_draw_rect(int color, int x, int y, int w, int h) { ++frames; }

int histogram_pixels(void) { return histogram.total_px; }

void clear_previous_picture(void)
{
    if (waveform)
        memset(waveform, 0, WAVEFORM_WIDTH * WAVEFORM_HEIGHT);
    histogram.total_px = 0;
    scope_starts = scope_points = scope_draws = histograms_drawn = frames = 0;
}

int waveform_pixels(void)
{
    int total = 0;
    for (int i = 0; waveform && i < WAVEFORM_WIDTH * WAVEFORM_HEIGHT; ++i)
        total += waveform[i];
    return total;
}

void prepare_live_view(void)
{
    global_draw = 1;
    lv = 1;
    waveform_draw = 0;
    for (size_t i = 0; i < COUNT(picture); ++i)
        picture[i] = 0x80108010;
    for (int x = BMP_W_MINUS; x < BMP_W_PLUS; ++x)
        bm2lv_x_cache[x - BMP_W_MINUS] = x;
}

void prepare_playback(void)
{
    prepare_live_view();
    lv = 0;
    gui_state = GUISTATE_PLAYMENU;
    pc_gui_mode = GUIMODE_PLAY;
}
