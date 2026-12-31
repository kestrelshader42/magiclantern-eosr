/* The interface to Canon's program for our pages in its menu (cine_menu.h): which of its functions we call, with their addresses from the camera's
 * file, and the two hooks. No code of Canon is in it but the four instructions that each hook takes the place of and runs itself.
 * cine_hooks_driver.c puts the changes in, together with its own. */
#include "dryos.h"
#include "dialog.h"
#include "menu.h"
#include "bmp.h"
#include "property.h"
#include "lens.h"
#include "cine_ml.h"
#include "cine_waveform.h"
#include "cine_menu.h"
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

/* Taken when a page is opened for the first time, and kept */
uint32_t *cine_video_page_memory_take(uint32_t bytes)
{
    return malloc(bytes);
}

/* ---- the two changes ---- */

#define TEXT_OF(x) TEXT_OF_(x)
#define TEXT_OF_(x) #x

/* Canon's function that gives a text of the menu: number in r0, address of the text back in r0. Many parts of Canon's program call it, so
 * for each other text all registers are as they came */
void __attribute__((noreturn,noinline,naked,aligned(4))) cine_hook_menu_text(void)
{
    asm(
        "push.w {r0-r3, r12, lr}\n"
        "bl     cine_video_menu_text\n"
        "cbz    r0, 1f\n"
        "add    sp, #20\n"         /* our text goes back */
        "pop    {pc}\n"
        "1:\n"
        "pop.w  {r0-r3, r12, lr}\n"

        // overwritten instructions
        "push   {r4-r6, lr}\n"
        "mov    r4, r0\n"
        "movs   r1, #1\n"
        "movs   r0, #14\n"

        "ldr.w  pc, =" TEXT_OF(CANON_HOOK_MENU_TEXT_BACK) "\n"
        ".ltorg\n"
    );
}

/* Canon's function that looks up what an entry of the menu starts: number of the entry in r0, place for five words in r1, 1 back when the
 * entry is known */
void __attribute__((noreturn,noinline,naked,aligned(4))) cine_hook_menu_start(void)
{
    asm(
        "push.w {r0-r3, r12, lr}\n"
        "bl     cine_video_menu_record\n"
        "cbz    r0, 1f\n"
        "add    sp, #20\n"
        "pop    {pc}\n"
        "1:\n"
        "pop.w  {r0-r3, r12, lr}\n"

        // overwritten instructions; the third one loads the address of Canon's table from a word near by
        "push   {r4-r6, lr}\n"
        "mov    r5, r1\n"
        "ldr    r4, =" TEXT_OF(CANON_MENU_STARTS) "\n"
        "mov    r1, r0\n"

        "ldr.w  pc, =" TEXT_OF(CANON_HOOK_MENU_START_BACK) "\n"
        ".ltorg\n"
    );
}

/* ---- Canon's functions ---- */

/* Asks Canon what a finger on a tab does. function: Canon's function for it, from the touch state of the page. Returns its answer, for example
 * TAPPED. */
static uint32_t ask_canon_tab(uint32_t function, uint32_t item, uint32_t action, uint32_t *state)
{
    return ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t *))function)(item, item, action, state);
}

const struct cine_menu_api cine_menu_api =
{
    .read       = canon_read,
    .write      = canon_write,
    .ask        = ask_canon_tab,
    .active     = cine_menu_is_hooked,
    .make       = (uint32_t (*)(uint32_t, cine_menu_event, void (*)(void)))CANON_PAGE_MAKE,
    .dialog     = (uint32_t (*)(uint32_t))CANON_PAGE_DIALOG,
    .title      = (void (*)(uint32_t, uint32_t))CANON_PAGE_TITLE,
    .menu_field = (void (*)(uint32_t, uint32_t))CANON_PAGE_MENU_FIELD,
    .touch      = (void (*)(uint32_t, uint32_t *, uint32_t, uint32_t, uint32_t, uint32_t, cine_menu_press))CANON_PAGE_TOUCH,
    .rows       = (void (*)(uint32_t, const uint16_t *, uint32_t, uint32_t))CANON_PAGE_ROWS,
    .touch_fields = (void (*)(uint32_t, const struct cine_menu_touch *, uint32_t))CANON_PAGE_TOUCH_FIELDS,
    .show       = (void (*)(uint32_t))CANON_PAGE_SHOW,
    .remove     = (void (*)(uint32_t))CANON_PAGE_REMOVE,
    .row_event  = (uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t))CANON_PAGE_ROW_EVENT,
    .list_opens = (void (*)(uint32_t))CANON_PAGE_LIST_OPENS,
    .list_closes = (void (*)(uint32_t))CANON_PAGE_LIST_CLOSES,
    .lists      = (void (*)(uint32_t, uint32_t (*)(void), uint32_t (*)(uint32_t), const struct cine_menu_list *, uint32_t))CANON_DIALOG_LISTS,
    .set        = (void (*)(uint32_t, uint32_t, const void *, uint32_t, uint32_t))CANON_DIALOG_SET,
    .get        = (void (*)(uint32_t, uint32_t, const void **, uint16_t *, uint32_t))CANON_DIALOG_GET,
    .focus      = (void (*)(uint32_t, uint16_t *))CANON_DIALOG_FOCUS,
    .value      = (void (*)(uint32_t, uint32_t, uint32_t))CANON_DIALOG_LIST_VALUE,
    .draw       = (void *)dialog_refresh,
    .grey       = (void (*)(uint32_t, uint32_t, uint32_t, uint32_t))CANON_DIALOG_LIST_GREY,
    .visible    = (void (*)(uint32_t, uint32_t, uint32_t))CANON_DIALOG_ITEM_VISIBLE,
    .title_dialog = (uint32_t (*)(uint32_t))CANON_PAGE_TITLE_DIALOG,
    .reason_make = (void (*)(uint32_t *, uint32_t, uint32_t, uint32_t))CANON_REASON_MAKE,
    .reason_open = (void (*)(uint32_t, uint32_t, uint32_t *))CANON_REASON_OPEN,
    .touch_state = (void (*)(uint32_t, uint32_t, uint32_t *, uint32_t, const struct cine_menu_touch *, uint32_t))CANON_TOUCH_STATE,
    .touch_more = (void (*)(uint32_t, const struct cine_menu_touch *, uint32_t))CANON_TOUCH_FIELDS,
    .lock       = (void (*)(void))CANON_DRAWING_LOCK,
    .hold       = (void (*)(void))CANON_DRAWING_HOLD,
    .unlock     = (void (*)(void))CANON_DRAWING_UNLOCK,
    .resume     = (void (*)(void))CANON_DRAWING_RESUME,
};

/* The same for a digit or a button of the number page. focus: the field that has the focus now. */
static uint32_t ask_canon_finger(uint32_t function, uint32_t focus, uint32_t item, uint32_t action, uint32_t *state)
{
    return ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t *))function)(focus, item, action, state);
}

/* The same for the arrows of the number page. */
static uint32_t ask_canon_arrow(uint32_t function, uint32_t action, uint32_t *state)
{
    return ((uint32_t (*)(uint32_t, uint32_t *))function)(action, state);
}

const struct cine_number_api cine_number_api =
{
    .finger      = ask_canon_finger,
    .arrow       = ask_canon_arrow,
    .frames      = (void (*)(uint32_t, uint32_t (*)[4], uint32_t))CANON_PAGE_FRAMES,
    .focus       = (void (*)(uint32_t, uint32_t))CANON_PAGE_FOCUS,
    .touch_is_on = (uint32_t (*)(void))CANON_TOUCH_IS_ON,
    .only_touch  = (void (*)(uint32_t, const struct cine_number_pair *, uint32_t))CANON_TOUCH_ONLY,
    .look        = (void (*)(uint32_t, uint32_t, uint32_t))CANON_TOUCH_LOOK,
    .move        = (void (*)(uint32_t, uint32_t, uint32_t, uint32_t))CANON_DIALOG_MOVE,
};
