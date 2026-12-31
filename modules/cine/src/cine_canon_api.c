/* The interface to Canon's program for the tools of this module. No code of Canon is in it, only which of its functions we call, with their addresses
 * from the camera's file. They stand in one table (struct cine_canon in cine_waveform.h): those of the units of the chip, for the
 * waveform, its layer on the display and the ranges of false color, and a few others. The changes in Canon's program are in cine_hooks_driver.c, the
 * task is in cine_waveform_task.c. */
#include "dryos.h"
#include "bmp.h"
#include "property.h"
#include "lens.h"
#include "tasks.h"
#include "cine_ml.h"
#include "cine_waveform.h"
#include "cine_menu_canon_api.h"
#include "cine_menu_hooks.h"
#include "cine_hooks.h"

#define CORE_0 0

/* ---- Canon's functions ---- */

/* Reads a word of the camera's memory, for .read. */
static uint32_t canon_read(uint32_t address)
{
    return *(const volatile uint32_t *)address;
}

/* Writes a word of the camera's memory, for .write. */
static void canon_write(uint32_t address, uint32_t value)
{
    *(volatile uint32_t *)address = value;
}

/* Where the processor sees a place of memory window 2, not cached. low: the address inside of the window, as the unit gets it. */
static volatile uint32_t *map_window(uint32_t low)
{
    return (volatile uint32_t *)(CINE_WINDOW_2 + low);
}

/* Magic Lantern's live view picture, as its own diagrams use it (vram.h) */
static const volatile uint32_t *live_view_picture(uint32_t *width, uint32_t *height)
{
    const struct vram_info *picture = get_yuv422_vram();
    if (!picture || !picture->vram || picture->pitch != 2 * picture->width || picture->width < 64 || picture->height < 64)
        return 0;
    *width = picture->width;
    *height = picture->height;
    return (const volatile uint32_t *)picture->vram;
}

/* Is the live view there? For .live. */
static int live_view_is_on(void)
{
    return lv != 0;
}

/* Only the task of the waveform comes here. No memory: asked again after 5 s, not at each tick */
static uint8_t *cie_memory(uint32_t needed)
{
    static uint8_t *memory;
    static uint32_t refused_at;
    if (!needed)
    {
        if (memory)
            free(memory);
        memory = 0;
    }
    else if (!memory && (!refused_at || (uint32_t)get_ms_clock() - refused_at > 5000))
    {
        memory = malloc(CINE_CIE_SIDE * CINE_CIE_SIDE);
        refused_at = memory ? 0 : get_ms_clock() | 1;
    }
    return memory;
}

/* Canon's answer is the number of the timer, so 0 is not the good one: cine_timer_is_refused() */
static int post_to_canons_task(void (*function)(int, void *))
{
    const uint32_t queue = canon_read(CANON_GUI_TIMERS);     /* Canon keeps the free timers as messages in a queue */
    uint32_t spare = 0;
    if (!queue || (queue & 1) || msg_queue_count((struct msg_queue *)queue, &spare) || spare <= CINE_TIMERS_FOR_CANON || spare > CINE_TIMERS)
        return 1;
    return CtrlSrv_SetTimerAfter(10, function, function, 0);
}

const struct cine_canon cine_canon =
{
    .read    = canon_read,
    .write   = canon_write,
    .map     = map_window,
    .core    = cine_core_number,
    .others_wait = (int (*)(void))CINE_FN_OTHERS_WAIT,
    .others_go   = (int (*)(void))CINE_FN_OTHERS_GO,
    .to_core = (void (*)(uint32_t))CINE_FN_TO_CORE,   /* its answer is -1 for a task without a core: never pass it on */
    .on_done = (void (*)(void (*)(uint32_t), uint32_t))CINE_FN_ON_DONE,
    .area    = (void (*)(const uint32_t *))CINE_FN_AREA,
    .levels  = (void (*)(const uint32_t *))CINE_FN_LEVELS,
    .matrix  = (void (*)(uint32_t, const uint32_t *))CINE_FN_MATRIX,
    .spot    = (void (*)(uint32_t, const uint32_t *))CINE_FN_SPOT,
    .line    = (void (*)(uint32_t))CINE_FN_LINE,
    .start   = (void (*)(const uint32_t *))CINE_FN_START,
    .colour  = (int (*)(const uint32_t *))CINE_FN_COLOUR,
    .opacity = (int (*)(uint32_t, uint32_t))CINE_FN_OPACITY,
    .show    = (int (*)(const uint32_t *))CINE_FN_SHOW,
    .hide    = { (void *)DISP_LayerOffPanel, (void *)DISP_LayerOffEvf },
    .unhide  = { (void *)DISP_LayerOnPanel, (void *)DISP_LayerOnEvf },
    .picture = live_view_picture,
    .counts  = cie_memory,
    .still_line = cine_picture_lines_copy,
    .live    = live_view_is_on,
    .histogram_show = (void (*)(uint32_t))CINE_FN_HISTOGRAM,
    .in_canons_task = post_to_canons_task,
    .level_unit = (uint32_t (*)(uint32_t, uint32_t, uint32_t))CINE_FN_LEVEL_UNIT,
    .range   = (uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))CINE_FN_RANGE,
    .range_on = (uint32_t (*)(uint32_t, uint32_t, uint32_t))CINE_FN_RANGE_ON,
    .range_colour = (uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))CINE_FN_RANGE_COLOUR,
};

static uint32_t copy_known;

/* Is Canon's program the one for which this module was written? Everything that calls or changes something in it asks this before. It counts the
 * check sums only at the first call and keeps the answer, because later our own changes are in the program.
 * Returns 1: yes. 0: no, and no diagram, color or marker is possible. */
uint32_t cine_canon_is_known(void)
{
    static uint32_t answer;
    if (!answer)
    {
        static const struct cine_region copies[] = CINE_PLAYBACK_REGIONS;
        cine_menu_program_is_known();      /* asked now too, for the same reason */
        copy_known = cine_regions_are_known(copies, COUNT(copies));
        answer = cine_program_is_known() ? 1 : 2;
    }
    return answer == 1;
}

/* Are Canon's functions for the diagrams in playback the known ones too? 0: only these diagrams are missing, everything else works. */
uint32_t cine_playback_is_known(void)
{
    return cine_canon_is_known() && copy_known;
}
