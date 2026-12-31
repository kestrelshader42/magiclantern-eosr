/* No hardware: works with Canon's functions and memory.
 * A key of Canon's as the button of the quick row (cine_quick.h): held for a second it opens and closes the row, pressed shortly it does what it always does.
 *
 * The depth-of-field button has a level that can be read, so Canon keeps it (cine_quick_keys.c). Another key comes as two events, pressed and let go, and
 * Canon would act on the first one. So the hook for the events of the GUI (cine_quick_touch.c) keeps the press, and at the release it is known what it was:
 *
 *   short   the hook calls Canon's function for events with the press, and then the release goes on as always. So Canon's function comes at the release
 *   long    the worker has opened or closed the row, and Canon gets neither of the two
 *
 * Whose press it is gets decided once, when the key goes down, and holds until it is let go, whatever has opened meanwhile. Canon gets a press only when
 * at the release all is as it was at the press: the live picture of a movie, the same button chosen, no clip begun or ended. Nothing is sent through
 * Canon's list of events, so nothing of ours can get lost there or come too late. When a release gets lost, the next press begins anew.
 *
 * The press goes through the hook once more, so with the row in the viewfinder open a short SET is a key of the row (cine_quick_keys.c). */
#include "cine_quick.h"

struct quick_hold_state cine_quick_hold_state;
/* The other task sees what was written before this point first */
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)
#define LONG 50u   /* ticks: one second, as for the depth-of-field button */
#define WAITS 1u   /* lowest bit of "press": it is not known yet whether it is long or short. Above it stands the number of the press */
#define KIND 3u    /* bits of the third word of an event: 0 a new press, 1 a repeat, 2 a long one */
enum { NOBODY, CANONS, OURS }; /* of "owner" */

/* The press that Canon gets back, as its own events are */
static const uint32_t presses[QUICK_HOLD_KEYS][4] = {{0u, QUICK_CODE_SET, 0u, 1u}, {0u, QUICK_CODE_MAGNIFY, 0u, 1u}};

/* Hook and worker: 1 for the one of them that decides about this press. It is one step, so never both */
static uint32_t claim_press(uint32_t press)
{
    return (press & WAITS) && __atomic_compare_exchange_n(&cine_quick_hold_state.press, &press, press & ~WAITS, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

/* ---- the hook, on the task that hands out Canon's events ---- */

/* 1: this key is the button now, over the live picture of a movie. While Canon empties its list of events it drops every key, so that is not our time */
static uint32_t is_button_now(uint32_t code, uint32_t recording)
{
    const uint32_t display = cine_quick_row_api.read(CANON_GUI_DISPLAY);
    return cine_quick_hold_state.code == code && !cine_quick_touch_state.menu && (!recording || recording == CINE_CLIP_RECORDS)
        && cine_quick_row_api.read(CANON_GUI_QUEUE) == cine_quick_row_api.read(CANON_GUI_QUEUE + 8u) &&
           display <= 1u && cine_live_dialog_picture_is_free(display);
}

/* A key goes down: is it the button of the quick row? Then its press is kept back until it is known whether it is long or short.
 * code: Canon's number of the press. Returns OURS or CANONS. */
static uint32_t begin_press(uint32_t code)
{
    const uint32_t recording = cine_quick_row_api.read(CINE_CLIP);
    if (!is_button_now(code, recording))
        return CANONS;
    cine_quick_hold_state.key = code;
    cine_quick_hold_state.recording = recording;
    cine_quick_hold_state.began = cine_quick_touch_state.ticks;
    BARRIER(); /* the worker sees these three first */
    cine_quick_hold_state.press = (cine_quick_hold_state.press | WAITS) + 2u;
    return OURS;
}

/* 1: Canon must not get this release */
static uint32_t take_release(uint32_t at)
{
    const uint32_t owner = cine_quick_hold_state.owner[at], code = presses[at][1], recording = cine_quick_row_api.read(CINE_CLIP);
    cine_quick_hold_state.owner[at] = NOBODY;
    if (owner != OURS)
        return 0u;
    if (cine_quick_hold_state.key != code || !claim_press(cine_quick_hold_state.press)) /* another button was chosen and pressed meanwhile; or it was long */
        return 1u;
    if (recording != cine_quick_hold_state.recording || !is_button_now(code, recording))
        return 1u;
    cine_quick_row_api.handle(presses[at]);
    return 0u;
}

/* The number of a release is that of its press + 1 */
uint32_t cine_quick_hold_event_claim(const volatile uint32_t *slot)
{
    const uint32_t code = slot[1], press = code & ~1u, at = press == QUICK_CODE_MAGNIFY;
    if (press != presses[at][1] || slot == presses[at]) /* no such key; or the press that Canon gets back */
        return 0u;
    if (code & 1u)
        return take_release(at);
    if (!(slot[2] & KIND))
        cine_quick_hold_state.owner[at] = begin_press(code);
    return cine_quick_hold_state.owner[at] == OURS;
}

/* ---- the worker ---- */

/* Has the key been held for a second? The worker asks this once in each tick, and does for it what the button is chosen to do. Each press answers
 * yes only once.
 * code: Canon's number for the press of the key that is the button now, 0 for none. Returns 1: yes, and Canon does not get this press. */
uint32_t cine_quick_hold_tick(uint32_t code)
{
    cine_quick_hold_state.code = code;
    const uint32_t press = cine_quick_hold_state.press;
    BARRIER(); /* what belongs to it is not older */
    /* Something of Canon's has come over the picture, another button was chosen, or a clip begins or ends: then it means nothing any more */
    const uint32_t over = cine_quick_hold_state.key != code || cine_quick_hold_state.recording != cine_quick_row_api.read(CINE_CLIP);
    return (over || cine_quick_touch_state.ticks - cine_quick_hold_state.began >= LONG) && claim_press(press) && !over;
}
