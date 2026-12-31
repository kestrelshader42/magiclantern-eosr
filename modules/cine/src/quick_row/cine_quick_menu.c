/* No hardware: works with Canon's functions and memory.
 * The button Menu of the quick row (cine_quick.h). Nothing of ours opens over a live picture, so it goes the user's way: Canon's key MENU, and when
 * Canon's menu stands, Magic Lantern's first page in it, as SET on its entry opens it. The page is opened on Canon's GUI task, with one of Canon's timers, and that
 * task asks once more whether it is still wanted. When something does not come in time, nothing opens, and Canon's menu is there as always. */
#include "cine_quick.h"
#include "cine_menu.h"

struct quick_menu_state cine_quick_menu_state;

#define KEY_MENU QUICK_CODE_MENU /* pressed; the next number: let go */
#define KEY_TICKS 5u      /* held for 0.1 s */
#define MENU_STEADY 15u   /* Canon's menu stands without a change for 0.3 s */
#define MOST_TICKS 100u   /* 2 s, then nothing opens any more */

/* Canon's menu is on the screen, its live picture is gone, and there is no recording */
static uint32_t canon_menu_is_open(void)
{
    return cine_quick_row_api.read(CINE_GUI_MODE) == CANON_GUI_MODE_IS_MENU && !cine_quick_row_api.read(CANON_LIVE_VIEW_DIALOG) &&
           !cine_quick_row_api.read(CINE_CLIP);
}

/* ---- on Canon's GUI task ---- */

/* Opens the first page of the Canon-style menu, if it is still wanted and Canon's menu still stands. Canon's timer calls this. request: the number
 * that the worker gave. */
static void open_cine_page(uint32_t time, uint32_t request)
{
    (void)time;
    if (!cine_live_request_claim(&cine_quick_menu_state.request, request))
        return;
    if (cine_quick_menu_state.wanted && canon_menu_is_open() && !cine_video_page_is_open()) /* open already: the user was faster */
        cine_video_page_open();
    cine_live_request_answer(&cine_quick_menu_state.request, LIVE_FINE, request);
}

/* Canon has thrown the timer away without running it: the worker gets the answer "not wanted". */
static void cancel_menu_request(uint32_t time, uint32_t request)
{
    (void)time;
    cine_live_dialog_cancel(&cine_quick_menu_state.request, request);
}

/* ---- on the worker ---- */

/* Opens the Canon-style menu from the live view: for the button Menu, and for the row on the page Cine. It presses Canon's key MENU, the rest is
 * done by cine_quick_menu_tick(). While an older request is still at work it does nothing. */
void cine_quick_menu_open(void)
{
    if (cine_quick_menu_state.ticks || cine_quick_menu_state.request.posted != cine_quick_menu_state.request.served) /* the last one is still at work */
        return;
    cine_quick_menu_state.ticks = 1u;
    cine_quick_menu_state.steady = cine_quick_menu_state.asked = 0u;
    cine_quick_menu_state.wanted = 1u;
    cine_quick_row_api.post(0u, KEY_MENU, 0u, 1u);
}

/* 1: the page was asked for, and Canon's GUI task has answered */
static uint32_t advance_menu_request(void)
{
    static const struct live_dialog_owner opener = {.apply = open_cine_page, .cancelled = cancel_menu_request};
    const uint32_t may_ask = cine_live_request_finish(&cine_quick_menu_state.request);
    if (cine_quick_menu_state.asked)
        return cine_quick_menu_state.request.posted == cine_quick_menu_state.request.served;
    cine_quick_menu_state.steady = canon_menu_is_open() ? cine_quick_menu_state.steady + 1u : 0u;
    if (cine_quick_menu_state.steady >= MENU_STEADY && may_ask && cine_live_request_timer_check(&cine_quick_menu_state.request)) {
        const uint32_t before = cine_quick_menu_state.request.posted;
        cine_live_request_post(&cine_quick_menu_state.request, &opener);
        cine_quick_menu_state.asked = cine_quick_menu_state.request.posted != before;
    }
    return 0u;
}

/* Is the way into the menu still at work? Then cine_quick_menu_tick() has to go on, also when the quick row is off: a key is held for Canon, or its GUI
 * task has not answered. */
uint32_t cine_quick_menu_is_busy(void)
{
    return cine_quick_menu_state.ticks || cine_quick_menu_state.request.posted != cine_quick_menu_state.request.served;
}

/* One step on the way into the menu, at each tick of the worker: lets go of the key MENU, waits until Canon's menu stands, and asks for our page.
 * After two seconds it gives up, and Canon's menu stays. */
void cine_quick_menu_tick(void)
{
    if (!cine_quick_menu_state.ticks) {
        (void)cine_live_request_finish(&cine_quick_menu_state.request); /* an answer that comes late */
        return;
    }
    if (++cine_quick_menu_state.ticks == 1u + KEY_TICKS)
        cine_quick_row_api.post(0u, KEY_MENU + 1u, 0u, 1u);
    if (advance_menu_request() || cine_quick_menu_state.ticks > MOST_TICKS)
        cine_quick_menu_state.wanted = cine_quick_menu_state.ticks = 0u;
}
