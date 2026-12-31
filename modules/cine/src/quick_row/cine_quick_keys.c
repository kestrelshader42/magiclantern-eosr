/* No hardware: works with Canon's functions and memory.
 * The keys of the quick row (cine_quick.h).
 *
 * SET and the joystick come from the hook for Canon's events (cine_quick_touch.c), before Canon sees them; the dials come to the dialog of the row. Both only
 * put them into a list, each its own because they are two tasks of Canon's, and the worker does the work. What is ours, Canon does not get.
 *
 * Whose press it is gets decided once, at its first event, and holds until it is let go, also when the row has closed or something of Canon's has come
 * over it. A push of the joystick is one press, however many directions it goes through. With a full list a new press goes to Canon, so the camera is
 * never without its keys, whatever our worker does. A release can get lost: then the next SET, or the joystick pressed in, begins anew. A direction can
 * belong to the same push still, so it begins anew only when Canon has emptied its list of events since, which is how it loses keys. Accepted: when the
 * release of the pressed joystick gets lost without that, the next direction counts as SET, once.
 *
 * The depth-of-field button is only looked at; Canon does with it what it always does. */
#include "cine_quick.h"

struct quick_keys_state cine_quick_keys_state;
/* The other task sees what was written before this point first */
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)

/* ---- Canon's numbers ---- */
/* Events of class 0, as the hook sees them */
#define SET_PRESSED QUICK_CODE_SET
#define SET_FREE (QUICK_CODE_SET + 1u)
#define MENU_PRESSED QUICK_CODE_MENU /* Canon's, except while a diagram moves */
#define MENU_FREE (QUICK_CODE_MENU + 1u)
#define STICK_FREE 118u    /* once after every push, whatever it was */
#define STICK_FIRST 119u   /* eight directions: up, up right, up left, right, left, down right, down left, down. A held one repeats */
#define STICK_PRESSED 127u /* only from the middle, so it is always a new push */
#define KIND 3u            /* bits of the third word: 0 a new one, 1 a repeat, 2 a long one */

enum { NOBODY, CANONS, OURS };                       /* of "owner" */
enum { STICK, SET, MENU };                           /* the keys that have an owner */
enum { PUSH_OVER, PUSH_NEW, PUSH_MOVED, PUSH_PRESSED }; /* of "push". OVER: nothing of it counts any more */
#define BEGINS 0x100u    /* in the list: the first event of a push */
#define EVENT_OF_DIAL 0xFFFFu /* in the list of the dials: the event */
#define KEYS_BEFORE 16u  /* in the list of the dials, above the event: how many keys had come before it, so that the worker keeps the order */
#define FOR_RELEASES 3u  /* places that no press and no direction takes: one for the release of each key */

/* ---- the lists ---- */

/* 1: it is in the list. "keep": so many places have to stay free */
static uint32_t add_key(struct quick_key_list *list, uint32_t event, uint32_t keep)
{
    const uint32_t at = list->put;
    if (at - list->got >= QUICK_LIST - keep)
        return 0u;
    list->events[at % QUICK_LIST] = event;
    BARRIER(); /* the event before its number */
    list->put = at + 1u;
    return 1u;
}

/* The caller has seen that there is one, and nobody else takes any out */
static uint32_t take_key(struct quick_key_list *list)
{
    const uint32_t at = list->got;
    const uint32_t event = list->events[at % QUICK_LIST];
    BARRIER(); /* read before the place is free again */
    list->got = at + 1u;
    return event;
}

/* The row wants a new press now */
static uint32_t press_is_wanted(void)
{
    const uint32_t recording = cine_quick_row_api.read(CINE_CLIP);
    return !cine_quick_touch_state.menu && (!recording || recording == CINE_CLIP_RECORDS) && cine_quick_row_needs_keys();
}

/* ---- the hook, on the task that hands out Canon's events ---- */

/* Is this event of SET, MENU or the joystick for the row in the viewfinder? If so it goes into the list for the worker, and Canon must not get it.
 * The hook asks this for each key, on the task that hands out Canon's events.
 * slot: the four words of the event. Whoever has the press gets its release too. MENU is ours only while the diagram can be moved.
 * Returns 1: ours. 0: Canon's. */
uint32_t cine_quick_keys_event_claim(const volatile uint32_t *slot)
{
    const uint32_t code = slot[1], is_new = !(slot[2] & KIND);
    const uint32_t key = code == SET_PRESSED || code == SET_FREE ? SET : code == MENU_PRESSED || code == MENU_FREE ? MENU : STICK;
    if (key == STICK && code - STICK_FREE > STICK_PRESSED - STICK_FREE)
        return 0u;
    uint32_t *const owner = &cine_quick_keys_state.owner[key];
    if (code == SET_FREE || code == MENU_FREE || code == STICK_FREE) {
        const uint32_t ours = *owner == OURS;
        *owner = NOBODY;
        if (ours)
            (void)add_key(&cine_quick_keys_state.keys, code, 0u); /* it has its place, unless the row has closed and nobody empties the list */
        return ours;
    }
    const uint32_t emptied = cine_quick_row_api.read(CANON_GUI_QUEUE);
    if (is_new && (code == SET_PRESSED || code == MENU_PRESSED || code == STICK_PRESSED || *owner == NOBODY
            || (*owner == OURS && emptied != cine_quick_keys_state.emptied))) {
        if (key == STICK)
            cine_quick_keys_state.emptied = emptied;
        *owner = press_is_wanted() && (key != MENU || cine_quick_row_can_move_diagram())
            && add_key(&cine_quick_keys_state.keys, code | BEGINS, FOR_RELEASES) ? OURS : CANONS;
    } else if (*owner == NOBODY) {
        *owner = CANONS; /* its beginning was lost */
    } else if (*owner == OURS) {
        (void)add_key(&cine_quick_keys_state.keys, code, FOR_RELEASES); /* without room another direction is left out, and that changes nothing */
    }
    return *owner == OURS;
}

/* ---- the dialog of the row, on Canon's task for dialogs ---- */

/* Is this event a step of a dial for the open row? If so it goes into the list for the worker. Canon's task for dialogs asks this for each event
 * of our dialog. Returns 1: ours. 0: no dial, or the row does not take it. */
uint32_t cine_quick_keys_dial_claim(uint32_t event)
{
    if (live_dial_direction(event) == LIVE_DIAL_NONE)
        return 0u;
    return press_is_wanted() && add_key(&cine_quick_keys_state.dials, cine_quick_keys_state.keys.put << KEYS_BEFORE | event, 0u);
}

/* ---- the worker ---- */

/* Forgets all keys that have come so far. The row opens with this, so that nothing from before presses a button. */
void cine_quick_keys_clear(void)
{
    cine_quick_keys_state.keys.got = cine_quick_keys_state.keys.put;
    cine_quick_keys_state.dials.got = cine_quick_keys_state.dials.put;
    cine_quick_keys_state.push = PUSH_OVER;
    cine_quick_keys_state.set_down = cine_quick_keys_state.waited = 0u;
}

/* Is SET held down since the row is open? For the buttons that go on by themselves. */
uint32_t cine_quick_keys_set_is_down(void)
{
    return cine_quick_keys_state.set_down;
}

/* A push goes through several directions, and a held one comes again and again: the first one to the left or right counts, once. A slanted one counts
 * as its left or right part, up and down do nothing. In a list of lines up and down are the steps, and a slanted one counts as its upper or
 * lower part. A diagram moves in all four, as long as the joystick is held. When it was pressed in, all of it is one SET, at the release. */
static uint32_t take_stick(uint32_t code, uint32_t what_for)
{
    enum { NO = QUICK_KEY_PART, L = QUICK_KEY_LEFT, R = QUICK_KEY_RIGHT, U = QUICK_KEY_UP, D = QUICK_KEY_DOWN };
    static const uint8_t keys[][STICK_PRESSED - STICK_FIRST] = {
        [QUICK_KEYS_ROW] = {NO, R, L, R, L, R, L, NO}, [QUICK_KEYS_LIST] = {L, L, L, R, L, R, R, R}, [QUICK_KEYS_MOVE] = {U, R, L, R, L, R, L, D}};
    const uint32_t push = cine_quick_keys_state.push;
    if (code == STICK_FREE) {
        cine_quick_keys_state.push = PUSH_OVER;
        return push == PUSH_PRESSED ? QUICK_KEY_SET : QUICK_KEY_PART;
    }
    if (push != PUSH_NEW && (push != PUSH_MOVED || what_for != QUICK_KEYS_MOVE))
        return QUICK_KEY_PART;
    if (code == STICK_PRESSED) {
        cine_quick_keys_state.push = PUSH_PRESSED;
        return QUICK_KEY_PART;
    }
    const uint32_t key = keys[what_for][code - STICK_FIRST];
    if (key != QUICK_KEY_PART)
        cine_quick_keys_state.push = PUSH_MOVED;
    return key;
}

/* 1: no key is there now. Or SET or the pressed joystick has just been let go, and the worker has not seen that before: it acts on it one tick later, so a step
 * of a dial that was put into the other list at the same moment is seen too, and done first. SET presses the button to which the dial has gone */
static uint32_t check_none_or_not_yet(void)
{
    const uint32_t at = cine_quick_keys_state.keys.got;
    if (at == cine_quick_keys_state.keys.put)
        return 1u; /* a release that comes from here on is one that the next tick sees for the first time */
    BARRIER();
    const uint32_t code = cine_quick_keys_state.keys.events[at % QUICK_LIST];
    cine_quick_keys_state.waited = !cine_quick_keys_state.waited && (code == SET_FREE || (code == STICK_FREE && cine_quick_keys_state.push == PUSH_PRESSED));
    return cine_quick_keys_state.waited;
}

/* 1: a step of a dial is the next one, no key came before it that is still in the list */
static uint32_t dial_is_next(void)
{
    const uint32_t at = cine_quick_keys_state.dials.got;
    if (at == cine_quick_keys_state.dials.put)
        return 0u;
    BARRIER();
    return (uint16_t)(cine_quick_keys_state.keys.got - (cine_quick_keys_state.dials.events[at % QUICK_LIST] >> KEYS_BEFORE)) < 0x8000u;
}

/* Which key does a step of a dial stand for? event: Canon's number of the step. what_for: enum quick_keys_for. For a diagram the main dial goes to
 * the sides and the others up and down. Otherwise each dial goes left and right. */
static uint32_t dial_key(uint32_t event, uint32_t what_for)
{
    const uint32_t forward = live_dial_direction(event) == LIVE_DIAL_FORWARD;
    if (what_for == QUICK_KEYS_MOVE && (event & ~1u) != LIVE_DIAL_MAIN)
        return forward ? QUICK_KEY_DOWN : QUICK_KEY_UP;
    return forward ? QUICK_KEY_RIGHT : QUICK_KEY_LEFT;
}

/* Takes the next key out of the lists, in the order in which they came. The worker calls this in each tick until it gives QUICK_KEY_NONE.
 * what_for: enum quick_keys_for, what a direction means now. Returns enum quick_key. QUICK_KEY_PART: something came, but it does nothing by
 * itself. SET counts at its release. */
uint32_t cine_quick_keys_next_take(uint32_t what_for)
{
    if (dial_is_next())
        return dial_key(take_key(&cine_quick_keys_state.dials) & EVENT_OF_DIAL, what_for);
    if (check_none_or_not_yet())
        return QUICK_KEY_NONE;
    const uint32_t event = take_key(&cine_quick_keys_state.keys), code = event & ~BEGINS;
    if (code == SET_PRESSED) {
        cine_quick_keys_state.set_down = 1u;
        return QUICK_KEY_PART;
    }
    if (code == SET_FREE) { /* at the release; not when its press was for the row before */
        const uint32_t down = cine_quick_keys_state.set_down;
        cine_quick_keys_state.set_down = 0u;
        return down ? QUICK_KEY_SET : QUICK_KEY_PART;
    }
    if (code == MENU_PRESSED || code == MENU_FREE)
        return code == MENU_PRESSED ? QUICK_KEY_MENU : QUICK_KEY_PART;
    if (event & BEGINS)
        cine_quick_keys_state.push = PUSH_NEW;
    return take_stick(code, what_for);
}

/* ---- the depth-of-field button ---- */
#define LONG 50u         /* ticks: one second */
#define TOO_LONG 500u    /* 10 s without a release: it hangs, or the word is not what we think */
#define BUTTON_WORD 0xE0u /* the word in Canon's record whose highest byte is the button */
enum { BUTTON_FREE, BUTTON_DOWN, BUTTON_UNKNOWN };

/* Is the depth-of-field button down now? Read from Canon's own record of the button. Returns BUTTON_FREE, BUTTON_DOWN, or BUTTON_UNKNOWN: the
 * record is not there yet, or has another value. */
static uint32_t read_button_level(void)
{
    const uint32_t record = cine_quick_row_api.read(CANON_DOF_BUTTON);
    if (!cine_pointer_is_valid(record, BUTTON_WORD + 4u)) /* 0 for a while after the start */
        return BUTTON_UNKNOWN;
    const uint32_t level = cine_quick_row_api.read(record + BUTTON_WORD) >> 24;
    return level < BUTTON_UNKNOWN ? level : BUTTON_UNKNOWN;
}

/* A press counts only when the button was seen free before, so one that is held at the start does nothing. It counts at the second, not at the
 * release, and once. */
uint32_t cine_quick_keys_long_press_check(void)
{
    const uint32_t level = read_button_level();
    if (level != BUTTON_DOWN || !cine_quick_keys_state.button_free) {
        cine_quick_keys_state.button_free = level == BUTTON_FREE;
        cine_quick_keys_state.button_down = 0u;
        return 0u;
    }
    if (++cine_quick_keys_state.button_down == TOO_LONG)
        cine_quick_keys_state.button_free = 0u;
    return cine_quick_keys_state.button_down == LONG;
}
