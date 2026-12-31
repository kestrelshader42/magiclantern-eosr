/* The interface to Canon's program for our windows (cine_dialog.h) and the quick row (cine_quick.h). No code of Canon is in it, only which of its
 * functions we call, with their addresses from the camera's file, and the look whether its
 * program is the one that they know. */
#include "dryos.h"
#include "dialog.h"
#include "menu.h"
#include "bmp.h"
#include "property.h"
#include "lens.h"
#include "cine_ml.h"
#include "cine_waveform.h"
#include "cine_menu_canon_api.h"
#include "cine_menu_hooks.h"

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

/* Are the eight bytes at this address in Canon's program those that we know? 1: yes. */
static uint32_t bytes_are_same(uint32_t address, const uint8_t bytes[8])
{
    return !memcmp((const void *)address, bytes, 8);
}

/* Asked once before the first change of all, and kept: afterwards the program has our changes in it */
uint32_t cine_menu_program_is_known(void)
{
    static const struct cine_region regions[] = CINE_MENU_REGIONS;
    static const uint8_t text[8] = { 0x70, 0xB5, 0x04, 0x46, 0x01, 0x21, 0x0E, 0x20 }, start[8] = { 0x70, 0xB5, 0x0D, 0x46, 0x59, 0x4C, 0x01, 0x46 };
    static uint32_t answer;
    if (!answer)
        answer = bytes_are_same(CANON_HOOK_MENU_TEXT, text) && bytes_are_same(CANON_HOOK_MENU_START, start) && canon_read(CANON_DIALOGS) == CANON_DIALOG_COUNT
            && cine_regions_are_known(regions, COUNT(regions)) ? 1 : 2;
    return answer == 1;
}

const struct live_dialog_api cine_live_dialog_api =
{
    .read      = canon_read,
    .write     = canon_write,
    .count     = (void *)msg_queue_count,    /* Magic Lantern's own names for functions of Canon, with other types */
    .timer     = (void *)CtrlSrv_SetTimerAfter,      /* odd means error */
    .create    = (uint32_t (*)(uint32_t, uint32_t, live_dialog_handler, uint32_t, uint32_t))CANON_DIALOG_CREATE,
    .pass_keys = (void (*)(uint32_t, uint32_t))CANON_DIALOG_PASS_KEYS,
    .place     = (void (*)(uint32_t, uint32_t))CANON_DIALOG_PLACE,
    .show      = (void *)dialog_redraw,     /* it only shows a new dialog; dialog_refresh draws what has changed in one */
    .draw      = (void *)dialog_refresh,
    .destroy   = (void (*)(uint32_t))CANON_DIALOG_DELETE,
};

/* Is it a movie mode, without Magic Lantern's menu over the picture? For .movie. */
static uint32_t movie_is_free(void)
{
    return is_movie_mode() && !gui_menu_shown();
}

/* Is it a photo mode, without Magic Lantern's menu over the picture? For .photo. */
static uint32_t photo_is_free(void)
{
    return !is_movie_mode() && !gui_menu_shown();
}

const struct quick_row_api cine_quick_row_api =
{
    .read   = canon_read,
    .active = cine_menu_program_is_known,
    .movie  = movie_is_free,
    .photo  = photo_is_free,
    .post   = gui_enqueue_message,
    .handle = cine_event_deliver,
};
