/* Only calculation: no hardware, nothing of Canon's is read or called.
 * The buttons of the quick row that move the line of Select Line, and how one that is held goes on by itself (cine_quick.h). Worker task. */
#include "cine_quick.h"
#include "cine_menu.h"
#include "cine_menu_settings.h"

struct quick_line_state cine_quick_line_state;
#define HOLD 25u  /* ticks: half a second, then it goes on */
#define AGAIN 5u  /* and from there on ten steps in a second at the most */
#define TEN 10u

/* Moves Select Line to this line, but not while a page of the menu is open. */
static void choose_line(uint32_t line)
{
    if (!cine_video_page_is_busy())
        cine_line_choose(line);
}

/* The lines count from the top, so up is a smaller number. From 2160 lines on there are only even ones, and one step is two lines */
void cine_quick_line_press(uint32_t button)
{
    const struct cine_number range = cine_line_range();
    const uint32_t now = cine_line_read(), last = range.highest, step = button == QUICK_UP_10 || button == QUICK_DOWN_10 ? TEN : range.step;
    if (button == QUICK_MIDDLE && !cine_video_page_is_busy())
        cine_line_center();
    else if (button == QUICK_UP_10 || button == QUICK_UP_1)
        choose_line(now > step ? now - step : 0u);
    else if (button == QUICK_DOWN_1 || button == QUICK_DOWN_10)
        choose_line(last - now > step ? now + step : last);
}

/* Counts how long a button is held, and says when it presses itself again. Once in each tick.
 * place: 1 + the place of the button that is held, 0 for none. by: the contact of the finger, or QUICK_BY_KEY. Returns 1: it has been held long
 * enough, cine_quick_line_repeat() may come. */
uint32_t cine_quick_line_hold_count(uint32_t place, uint32_t by)
{
    if (!place || place != cine_quick_line_state.place || by != cine_quick_line_state.by) {
        if (place)
            cine_quick_line_state.again = 0u;
        cine_quick_line_state.place = place;
        cine_quick_line_state.by = by;
        cine_quick_line_state.ticks = 0u;
        return 0u;
    }
    cine_quick_line_state.ticks += cine_quick_line_state.ticks < HOLD;
    return cine_quick_line_state.ticks == HOLD;
}

/* Presses a held button once more, and sets the time until the next step. button: enum quick_button. */
void cine_quick_line_repeat(uint32_t button)
{
    cine_quick_line_press(button);
    cine_quick_line_state.ticks = HOLD - AGAIN;
    cine_quick_line_state.again = cine_quick_line_state.by;
}

/* A finger or SET was let go: did its button already go on by itself? Then the release is no press. by: the contact, or QUICK_BY_KEY. Returns 1:
 * yes, and the next question gives 0. */
uint32_t cine_quick_line_hold_end(uint32_t by)
{
    if (cine_quick_line_state.again != by)
        return 0u;
    cine_quick_line_state.again = cine_quick_line_state.ticks = 0u;
    return 1u;
}
