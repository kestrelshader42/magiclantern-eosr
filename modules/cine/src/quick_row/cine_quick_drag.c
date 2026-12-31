/* Only calculation: no hardware, nothing of Canon's is read or called.
 * The diagram follows a finger on the rear screen while the button Place of the quick row says Free (cine_quick.h). Worker task.
 *
 * cine_quick_touch.c says where the finger came down and where it is now. This file turns that into a place for the diagram, and cine_waveform_plan.c keeps it
 * inside the picture. A new place counts from the next map on, so nothing begins anew and Canon gets no call more. When Canon loses the release of
 * a finger, the diagram stays where it is: it moves only when the finger does, and the next contact ends this one. */
#include "cine_waveform.h"
#include "cine_quick.h"
#include "cine_menu.h"
#include "cine_menu_settings.h"

struct quick_drag_state cine_quick_drag_state;
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)
#define PAUSE 5u  /* ticks between two places: ten in a second */
#define NO_TAP 8  /* so many steps (cine_dialog.h) a finger must go before the diagram does */
#define QUARTERS_WIDE (CANON_STEPS_WIDE / 4u)
#define QUARTERS_HIGH (CANON_STEPS_HIGH / 4u)

/* The steps that the diagram on the rear screen covers at least in part. A finger counts in 720 x 480 steps, a diagram in points of the screen */
uint32_t cine_quick_drag_diagram_box(void)
{
    const struct cine_plan *const plan = cine_displayed_plan();
    if (!plan || plan->layer[CINE_LAYER_DISPLAY])
        return 0u;
    uint32_t size[2];
    cine_plan_size(plan, size);
    const uint32_t left = plan->layer[CINE_LAYER_X], top = plan->layer[CINE_LAYER_Y];
    const uint32_t x = left * QUARTERS_WIDE / CINE_REAR_WIDTH, y = top * QUARTERS_HIGH / CINE_REAR_HEIGHT;
    const uint32_t end_x = ((left + size[0]) * QUARTERS_WIDE + CINE_REAR_WIDTH - 1u) / CINE_REAR_WIDTH;
    const uint32_t end_y = ((top + size[1]) * QUARTERS_HIGH + CINE_REAR_HEIGHT - 1u) / CINE_REAR_HEIGHT;
    return x | y << 8 | (end_x - x) << 16 | (end_y - y) << 24; /* QUICK_BOX, whose numbers are quarters too */
}

/* 1: a diagram that has more than one place is on the rear screen */
static uint32_t diagram_is_movable(void)
{
    return cine_quick_drag_diagram_box() && cine_displayed_plan()->moves != CINE_MOVES_NOT;
}

/* Where can a finger take hold of the diagram on the rear screen? Returns a QUICK_BOX, or 0: there is no diagram, or it has only one place. */
uint32_t cine_quick_drag_box(void)
{
    return diagram_is_movable() ? cine_quick_drag_diagram_box() : 0u;
}

/* Was this contact a drag and not a tap? Returns 1 also for an older contact, about which nothing is known any more. */
uint32_t cine_quick_drag_has_moved(uint32_t contact)
{
    return contact != cine_quick_drag_state.contact || cine_quick_drag_state.moved;
}

/* A finger came down: does it hold the diagram? If so, keeps which diagram it is and where its middle was. Returns 1: yes. */
static uint32_t begin_drag(uint32_t contact)
{
    if (QUICK_CONTACT_AREA(contact) != QUICK_AT_DIAGRAM || !diagram_is_movable())
        return 0u;
    const struct cine_plan *const plan = cine_displayed_plan();
    uint32_t size[2];
    cine_plan_size(plan, size);
    cine_quick_drag_state.vector = plan->moves == CINE_MOVES_VECTOR;
    cine_quick_drag_state.x = (int32_t)(plan->layer[CINE_LAYER_X] + size[0] / 2u);
    cine_quick_drag_state.y = (int32_t)(plan->layer[CINE_LAYER_Y] + size[1] / 2u);
    cine_quick_drag_state.pause = 0u;
    return 1u;
}

/* Has the finger gone so far in one direction that it is no tap any more? way: in steps. */
static uint32_t is_no_tap(int32_t way)
{
    return way > NO_TAP || way < -NO_TAP;
}

/* The way of the finger since it came down is the way of the diagram. The last place counts at once */
static void follow_finger(uint32_t point)
{
    const int32_t x = (int32_t)QUICK_CONTACT_X(point) - (int32_t)QUICK_CONTACT_X(cine_quick_drag_state.contact);
    const int32_t y = (int32_t)QUICK_CONTACT_Y(point) - (int32_t)QUICK_CONTACT_Y(cine_quick_drag_state.contact);
    cine_quick_drag_state.moved |= is_no_tap(x) || is_no_tap(y);
    if (cine_quick_drag_state.pause && (point & QUICK_FINGER_DOWN)) {
        --cine_quick_drag_state.pause;
        return;
    }
    if (!cine_quick_drag_state.moved)
        return;
    cine_quick_drag_state.pause = PAUSE - 1u;
    if (!cine_video_page_is_busy())
        cine_position_choose(cine_quick_drag_state.vector, cine_plan_position_near(cine_displayed_plan(),
            cine_quick_drag_state.x + x * (int32_t)CINE_REAR_WIDTH / (int32_t)CANON_STEPS_WIDE,
            cine_quick_drag_state.y + y * (int32_t)CINE_REAR_HEIGHT / (int32_t)CANON_STEPS_HIGH));
}

_Static_assert(CINE_MOVES_VECTOR == 1 && CINE_MOVES_FINDER == CINE_PLACE_FINDER && CINE_MOVES_NOT == CINE_PLACES, "both count the places in the same way");

/* Moves the diagram in the viewfinder one step, for a dial or the joystick. key: QUICK_KEY_LEFT to QUICK_KEY_DOWN. Nothing happens without a
 * diagram there, in Fullscreen, or while a page of the menu is open. */
void cine_quick_drag_move_by_key(uint32_t key)
{
    static const int8_t ways[][2] = {[QUICK_KEY_LEFT] = {-1, 0}, [QUICK_KEY_RIGHT] = {1, 0}, [QUICK_KEY_UP] = {0, -1}, [QUICK_KEY_DOWN] = {0, 1}};
    const struct cine_plan *const plan = cine_displayed_plan();
    if (plan && plan->layer[CINE_LAYER_DISPLAY] && plan->moves != CINE_MOVES_NOT && !cine_video_page_is_busy())
        cine_position_choose(plan->moves, cine_plan_position_move(plan, cine_position_read(plan->moves), ways[key][0], ways[key][1]));
}

/* One step of the dragging: sees a new contact, and lets the diagram follow the finger. The worker calls this at each tick.
 * free: the button Place says Free. When it does not any more, the finger lets go of the diagram. */
void cine_quick_drag_tick(uint32_t free)
{
    const uint32_t contact = cine_quick_touch_state.contact;
    BARRIER(); /* in this order: the hook writes the point first */
    const uint32_t point = cine_quick_touch_state.point;
    if (contact != cine_quick_drag_state.contact) {
        cine_quick_drag_state.contact = contact;
        cine_quick_drag_state.moved = 0u; /* also of one that moves nothing: it can be a tap */
        cine_quick_drag_state.held = free && begin_drag(contact);
    }
    if (!cine_quick_drag_state.held)
        return;
    /* locked, or another diagram: the finger has nothing in its hand any more */
    if (!free || !diagram_is_movable() || (cine_displayed_plan()->moves == CINE_MOVES_VECTOR) != cine_quick_drag_state.vector) {
        cine_quick_drag_state.held = 0u;
        return;
    }
    if (QUICK_CONTACT_NUMBER(point) != QUICK_CONTACT_NUMBER(contact))
        return; /* a new contact has just begun, and the next tick sees it whole */
    follow_finger(point);
    cine_quick_drag_state.held = point >> 31;
}
