/* No hardware: works with Canon's functions and memory.
 * Which finger on the rear screen is ours (cine_quick.h).
 *
 * Canon's task for its GUI events takes the touches one after the other, and the hook sees each of them first. A contact is all from a finger going down
 * to the last one going up; whoever has its beginning, we or Canon, has all of it, a second and a third finger too. So Canon gets a touch whole or not
 * at all, with one exception: when a finger's release is lost, or a finger rests while two others come and go, up to two touches can go the wrong way.
 * The reason: Canon can lose a release, and then a finger seems to be down that is not. So one that is silent is believed for one more contact only.
 * The hook never waits. It sees the keys too, and hands those on to cine_quick_hold.c, which may give Canon one press before its release,
 * and to cine_quick_keys.c. */
#include "cine_quick.h"

struct quick_touch_state cine_quick_touch_state;
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)

/* Canon's codes for touches. One finger: down, up, moved and three more; two fingers: from 0xC7 on */
#define TOUCH_FIRST 0xBFu
#define TOUCH_LAST 0xCFu
enum { ONE_DOWN = 0xBF, ONE_UP = 0xC0, ONE_MOVED = 0xC1, TWO_DOWN = 0xC7, TWO_UP = 0xC8 };
/* An event of one finger leads to 12 bytes {0, record}, and the record is {code - 0xBF, .., number of the finger, .., x and y}. All of ours counts in 720 x 480 steps; the camera
 * may count in points of its rear screen, so they are turned into these steps: CANON_TOUCH_WIDTH and _HEIGHT */
#define OUTER_BYTES 12u
#define RECORD_BYTES 20u
/* A tap: at most so far from where it began, and shorter than a second */
#define TAP_STEPS 28u
#define TAP_TICKS 50u

enum { NO_CONTACT, ONE_FINGER, MORE_FINGERS, ENDING }; /* of "phase". ENDING: all are up, the next one that comes begins anew */
struct finger {
    uint32_t number, x, y;
};

/* Reads a word of Canon's memory. */
static uint32_t word(uint32_t address)
{
    return cine_quick_row_api.read(address);
}

/* Canon uses its records in turn, so one that was used again for something else is refused */
static uint32_t read_finger(const volatile uint32_t *slot, uint32_t code, struct finger *f)
{
    const uint32_t outer = slot[2];
    if (slot[3] != OUTER_BYTES || !cine_pointer_is_valid(outer, OUTER_BYTES) || word(outer))
        return 0u;
    const uint32_t record = word(outer + 4u);
    if (!cine_pointer_is_valid(record, RECORD_BYTES) || word(record) != code - TOUCH_FIRST)
        return 0u;
    const uint32_t point = word(record + 16u);
    f->number = word(record + 8u);
    f->x = (point & 0xFFFFu) * CANON_STEPS_WIDE / CANON_TOUCH_WIDTH;
    f->y = (point >> 16) * CANON_STEPS_HIGH / CANON_TOUCH_HEIGHT;
    return f->x < CANON_STEPS_WIDE && f->y < CANON_STEPS_HIGH;
}

/* Is the finger in this field? box: a QUICK_BOX. 0 has no point inside. */
static uint32_t is_inside(uint32_t box, const struct finger *f)
{
    return f->x - 4u * (box & 255u) < 4u * (box >> 16 & 255u) && f->y - 4u * (box >> 8 & 255u) < 4u * (box >> 24); /* before it: a large number */
}

/* The bit that stands for this finger in "down". */
static uint32_t finger_bit(const struct finger *f)
{
    return 1u << (f->number & 15u);
}
/* Fingers whose number Canon did not say, or that could not be read: one bit for each, 4 at the most */
#define UNKNOWN_FIRST 0x10000u
#define UNKNOWN_FINGERS 0xF0000u

/* One more finger is down, but nobody knows its number. Returns "down" with a bit for it, at most four. */
static uint32_t add_unknown_finger(uint32_t down)
{
    return down | (((down | (UNKNOWN_FIRST - 1u)) + 1u) & UNKNOWN_FINGERS); /* the lowest bit that is free */
}

/* An event of a finger, so it is down. One that moves without a beginning is one whose beginning could not be read: from now on it has its number.
 * bit: 0 when this event cannot be read either */
static void note_down(uint32_t code, uint32_t bit)
{
    const uint32_t unknown = code > ONE_UP && bit && !(cine_quick_touch_state.down & bit) ? cine_quick_touch_state.down & UNKNOWN_FINGERS : 0u,
        one = unknown & (0u - unknown);
    if (one) {
        cine_quick_touch_state.down = (cine_quick_touch_state.down & ~one) | bit;
        cine_quick_touch_state.doubted &= ~one;
    }
    cine_quick_touch_state.doubted &= ~bit;
}

/* A finger went up, "bit" when it is known which one. The others are still down, but not one that was silent since the last time this was asked */
static uint32_t note_up(uint32_t bit)
{
    /* its beginning could not be read, or nobody knows which one it is: an unknown one, else the first finger last */
    if (!(cine_quick_touch_state.down & bit)) {
        const uint32_t unknown = cine_quick_touch_state.down & UNKNOWN_FINGERS & ~cine_quick_touch_state.doubted,
            others = cine_quick_touch_state.down & ~(1u << (cine_quick_touch_state.finger & 15u));
        const uint32_t from = unknown ? unknown : others ? others : cine_quick_touch_state.down;
        bit = from & (0u - from);
    }
    cine_quick_touch_state.down &= ~bit & ~cine_quick_touch_state.doubted;
    cine_quick_touch_state.doubted = cine_quick_touch_state.down;
    return cine_quick_touch_state.down ? MORE_FINGERS : ENDING;
}

/* A new contact. f: 0 when it begins with two fingers or nobody knows where: then it is Canon's */
static void begin_contact(const struct finger *f)
{
    uint32_t number = QUICK_CONTACT_NUMBER(cine_quick_touch_state.contact) + 1u;
    number = number > 1023u ? 1u : number; /* never 0: cine_quick_touch_tick() has 0 for "none" */
    uint32_t contact = number << 19, area = QUICK_AREAS;
    if (f) {
        contact |= f->y << 10 | f->x;
        /* Between two ticks of the worker Canon can have opened a screen of its own there */
        for (area = !cine_quick_touch_state.menu && cine_live_dialog_picture_is_free(0u) ? 0u : QUICK_AREAS; area < QUICK_AREAS; ++area) {
            cine_quick_touch_state.began_in = cine_quick_touch_state.box[area];
            if (cine_quick_touch_state.began_in && is_inside(cine_quick_touch_state.began_in, f))
                break;
        }
        cine_quick_touch_state.finger = f->number;
    }
    cine_quick_touch_state.ours = area < QUICK_AREAS;
    cine_quick_touch_state.point = contact | (cine_quick_touch_state.ours ? QUICK_FINGER_DOWN : 0u);
    BARRIER(); /* the worker sees the number of the contact, and then a point with this number */
    cine_quick_touch_state.contact = contact | (cine_quick_touch_state.ours ? area + 1u : 0u) << 29;
    cine_quick_touch_state.began = cine_quick_touch_state.ticks;
    cine_quick_touch_state.no_tap = 0u;
    cine_quick_touch_state.down = f ? finger_bit(f) : UNKNOWN_FIRST;
    cine_quick_touch_state.doubted = 0u;
}

/* Are these two places so far apart that it is no tap? a, b: both across, or both down, in steps. */
static uint32_t is_far(uint32_t a, uint32_t b)
{
    return a - b + TAP_STEPS > 2u * TAP_STEPS;
}

/* Our one finger moves or goes up; nothing happens at another event. A tap ends on the field on which it began, and the field is still there */
static void follow_contact(uint32_t code, const struct finger *f)
{
    const uint32_t contact = cine_quick_touch_state.contact;
    if (!cine_quick_touch_state.ours || cine_quick_touch_state.phase != ONE_FINGER || (code != ONE_UP && code != ONE_MOVED))
        return;
    cine_quick_touch_state.point = (code == ONE_UP ? 0u : QUICK_FINGER_DOWN) | QUICK_CONTACT_NUMBER(contact) << 19 | f->y << 10 | f->x;
    if (is_far(f->x, QUICK_CONTACT_X(contact)) || is_far(f->y, QUICK_CONTACT_Y(contact)))
        cine_quick_touch_state.no_tap = 1u;
    if (code == ONE_UP && !cine_quick_touch_state.no_tap && cine_quick_touch_state.ticks - cine_quick_touch_state.began < TAP_TICKS
            && cine_quick_touch_state.box[QUICK_CONTACT_AREA(contact)] == cine_quick_touch_state.began_in && is_inside(cine_quick_touch_state.began_in, f))
        cine_quick_touch_state.tapped = contact;
}

/* f: 0 when the record was not good */
static void take_one_finger(uint32_t code, const struct finger *f)
{
    const uint32_t down = cine_quick_touch_state.phase == ONE_FINGER || cine_quick_touch_state.phase == MORE_FINGERS,
        same = f && f->number == cine_quick_touch_state.finger,
        bit = f ? finger_bit(f) : 0u;
    /* The same finger again without having gone up: its release was lost. The number of one that went up can come again while others are down */
    if (code == ONE_DOWN && (!down || (same && (cine_quick_touch_state.down & bit)))) {
        begin_contact(f);
        cine_quick_touch_state.phase = ONE_FINGER;
        return;
    }
    if (same)
        follow_contact(code, f);
    if (code == ONE_DOWN || !f) { /* a second finger, or nobody knows how far it went: no tap any more, and it moves nothing */
        cine_quick_touch_state.no_tap = 1u;
        cine_quick_touch_state.point = cine_quick_touch_state.point & ~QUICK_FINGER_DOWN;
        cine_quick_touch_state.phase = down ? MORE_FINGERS : cine_quick_touch_state.phase;
    }
    if (code == ONE_DOWN)
        cine_quick_touch_state.down = f ? cine_quick_touch_state.down | bit : add_unknown_finger(cine_quick_touch_state.down);
    note_down(code, bit);
    if (code == ONE_UP && down)
        cine_quick_touch_state.phase = note_up(bit);
}

/* Two fingers came down or went up, or something else happened with two. Such a contact is never a tap, and it moves nothing.
 * code: Canon's number of the event. */
static void take_two_fingers(uint32_t code)
{
    if (code == TWO_DOWN) {
        if (cine_quick_touch_state.phase != ONE_FINGER && cine_quick_touch_state.phase != MORE_FINGERS)
            begin_contact(0);
        else
            cine_quick_touch_state.down = add_unknown_finger(cine_quick_touch_state.down);
        cine_quick_touch_state.phase = MORE_FINGERS;
    } else if (code == TWO_UP) {
        cine_quick_touch_state.phase = note_up(0u);
    }
    cine_quick_touch_state.no_tap = 1u;
    cine_quick_touch_state.point = cine_quick_touch_state.point & ~QUICK_FINGER_DOWN; /* it moves nothing any more */
}

/* Is this event ours: a finger on one of our fields, or a key of the row? slot: the four words of the event. Returns 1: ours, Canon must not get
 * it. */
uint32_t cine_quick_touch_claim(const volatile uint32_t *slot)
{
    const uint32_t code = slot[1];
    if (slot[0])
        return 0u;
    if (code - TOUCH_FIRST > TOUCH_LAST - TOUCH_FIRST)
        return cine_quick_hold_event_claim(slot) || cine_quick_keys_event_claim(slot);
    struct finger f;
    if (code < TWO_DOWN)
        take_one_finger(code, read_finger(slot, code, &f) ? &f : 0);
    else
        take_two_fingers(code);
    return cine_quick_touch_state.ours;
}

/* Asks for each event of the camera whether the quick row takes it. cine.c calls this first, on Canon's task that hands out the events.
 * slot: the four words of the event. menu: 1, Magic Lantern's menu is on the screen, then nothing new is ours. Returns 1: ours, nobody else gets
 * it now. */
uint32_t cine_quick_event_claim(const volatile uint32_t *slot, uint32_t menu)
{
    cine_quick_touch_state.menu = menu;
    return cine_quick_touch_claim(slot);
}

/* Is there a new tap on a field of ours? The worker asks once in each tick, and each tap is told once. Returns the contact, see
 * QUICK_CONTACT_AREA(), or 0. */
uint32_t cine_quick_touch_tick(void)
{
    const uint32_t tap = cine_quick_touch_state.tapped;
    cine_quick_touch_state.ticks = cine_quick_touch_state.ticks + 1u;
    if (tap == cine_quick_touch_state.seen)
        return 0u;
    cine_quick_touch_state.seen = tap;
    return tap;
}
