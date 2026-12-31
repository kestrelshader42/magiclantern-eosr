/* Takes Canon's own histogram out of the live view while a diagram of the page Cine lies over it or is on its way there, and gives it back when the
 * diagram goes, does not come or stands somewhere else.
 *
 * Canon shows and hides the histogram with one function of its own, in its task for the menus, each time a menu opens. We call the same
 * function in the same task. No setting of Canon's changes, and Canon goes on counting. */
#include "cine_waveform.h"

struct cine_canon_histogram cine_canon_histogram;

#define TICKS_BACK 10u      /* so long without a diagram before it comes back: one that only changes its kind does not make it flash */
#define TICKS_WAIT 150u     /* so long a diagram may be on its way, and then it is believed again only when it is seen */
#define TICKS_LOST 250u     /* Canon has not called us back */
#define TICKS_PAUSE 50u     /* Canon had no free timer */

enum { NO_DIALOG = CINE_HISTOGRAM_NONE, HIDDEN = CINE_HISTOGRAM_HIDDEN, SHOWN = CINE_HISTOGRAM_SHOWN };

/* 1: a dialog of Canon's or its window can be here */
static uint32_t may_be_dialog(uint32_t pointer)
{
    return cine_pointer_is_valid(pointer, 8u);
}

/* Canon's dialog begins with a word that all dialogs have; behind it its window, which says whether it is on the screen */
struct cine_histogram_words cine_canon_histogram_read(void)
{
    struct cine_histogram_words w = { .dialog = cine_canon.read(CINE_HISTOGRAM_DIALOG) };
    w.mark = may_be_dialog(w.dialog) ? cine_canon.read(w.dialog) : 0;
    w.window = w.mark && w.mark == cine_canon.read(CINE_DIALOG_TAG) ? cine_canon.read(w.dialog + 4u) : 0;
    w.state = !may_be_dialog(w.window) ? NO_DIALOG : cine_canon.read(w.window + 4u) ? SHOWN : HIDDEN;
    return w;
}

/* Is Canon's own histogram on the screen now?
 * Returns CINE_HISTOGRAM_NONE: there is none, because there is no live view or the INFO page has no histogram. CINE_HISTOGRAM_HIDDEN: Canon has
 * made it, but it is not seen. CINE_HISTOGRAM_SHOWN: it is seen. */
uint32_t cine_canon_histogram_state_read(void)
{
    return cine_canon_histogram_read().state;
}

/* ---- does a diagram lie over it? ---- */

/* Where Canon draws it, in Canon's own units: left, top, width, height for brightness, height for red, green and blue. Large and small. The third
 * one: the camera is held upright. The rear screen has 720 x 480 units, the viewfinder 720 x 540. The same numbers in each firmware read so far */
#define UNITS_WIDE 720u
#define UNITS_REAR 480u
#define UNITS_FINDER 540u
static const uint16_t places[3][2][5] = {
    { { 364, 4, 260, 176, 176 }, { 492, 4, 132, 90, 126 } },
    { { 410, 67, 258, 172, 172 }, { 538, 67, 130, 86, 122 } },
    { { 218, 49, 258, 172, 172 }, { 346, 49, 130, 86, 122 } },
};

/* Left, top, right and bottom in points of the display. By Canon's settings, not by what is drawn: so the answer is the same while it is hidden.
 * When they cannot be read, it is the large one */
static void canon_histogram_box(uint32_t display, uint32_t box[4])
{
    const uint32_t settings = cine_canon.read(CINE_CANON_SETTINGS), known = cine_pointer_is_valid(settings, CINE_CANON_SETTINGS_HISTOGRAM_SIZE + 4u);
    const uint32_t small = known && cine_canon.read(settings + CINE_CANON_SETTINGS_HISTOGRAM_SIZE) == 1u, rgb = known
        && cine_canon.read(settings + CINE_CANON_SETTINGS_HISTOGRAM) == 1u;
    /* 0 level; on its one side or the other */
    const uint32_t posture = display ? cine_canon.read(CINE_POSTURE) : 0, upright = posture == 1u || posture == 2u;
    const uint16_t *const p = places[display + upright][small];
    const uint32_t x = p[0], y = p[1], w = p[2], h = p[3u + rgb];
    const uint32_t units[4] = {
        upright ? posture == 1u ? y : UNITS_WIDE - y - h : x, upright ? posture == 1u ? UNITS_FINDER - x - w : x : y,
        upright ? h : w, upright ? w : h,
    };
    const uint32_t wide = display ? CINE_FINDER_WIDTH : CINE_REAR_WIDTH, high = display ? CINE_FINDER_HEIGHT : CINE_REAR_HEIGHT;
    const uint32_t units_high = display ? UNITS_FINDER : UNITS_REAR;
    box[0] = units[0] * wide / UNITS_WIDE;
    box[1] = units[1] * high / units_high;
    box[2] = ((units[0] + units[2]) * wide + UNITS_WIDE - 1u) / UNITS_WIDE;
    box[3] = ((units[1] + units[3]) * high + units_high - 1u) / units_high;
}

/* Would our diagram cover Canon's own histogram on the display in use? Smart Hide asks this before it takes Canon's histogram away. When the place
 * is not known, the answer is yes.
 * choice: the diagram with its size, its side and its displays, as the page Cine stores it. A diagram that the user has moved counts where it
 * stands.
 * Returns 1: they overlap. 0: no diagram on this display, or both have room. */
uint32_t cine_canon_histogram_is_covered(uint32_t choice)
{
    static const uint16_t sizes[][3] = CINE_SIZES;    /* the place of a diagram is the same for each of them */
    const uint32_t display = cine_canon.read(CINE_DISPLAY) != 0;
    if (choice & (display ? CINE_NOT_FINDER : CINE_NOT_REAR))
        return 0;
    choice &= ~(CINE_NOT_REAR | CINE_NOT_FINDER);
    if (CINE_CHOICE_TYPE(choice) == CINE_HISTOGRAM)
    {
        const uint32_t settings = cine_canon.read(CINE_CANON_SETTINGS);
        if (cine_pointer_is_valid(settings, CINE_CANON_SETTINGS_HISTOGRAM + 4u) && cine_canon.read(settings + CINE_CANON_SETTINGS_HISTOGRAM) == 1u)
            choice += CINE_HISTOGRAM_RGB - CINE_HISTOGRAM;
    }
    struct cine_plan plan;
    if (!cine_plan_make(choice, sizes[0][0], sizes[0][1], display, &plan))
        return 1;       /* not known where: it goes */
    uint32_t box[4], size[2];
    uint32_t at[2];
    cine_plan_corner(&plan, at);     /* a diagram that was moved too */
    cine_plan_size(&plan, size);
    canon_histogram_box(display, box);
    return at[0] < box[2] && at[0] + size[0] > box[0] && at[1] < box[3] && at[1] + size[1] > box[1];
}

/* ---- it goes, and comes back ---- */

/* Canon has hidden all of its live view, for a menu, and shows the histogram itself when it comes back */
static uint32_t live_view_is_shown(void)
{
    return cine_canon.read(CINE_LIVE_SHOWN) == 1u;
}

/* In Canon's task, the only one that makes, hides and deletes the dialog. It looks again: the last look can be old */
static void hide_or_show(int unused, void *unused_too)
{
    (void)unused;
    (void)unused_too;
    cine_canon_histogram.runs++;
    const uint32_t state = cine_canon_histogram_state_read(), dialog = cine_canon.read(CINE_HISTOGRAM_DIALOG);
    if (cine_canon_histogram.away && cine_canon_histogram.away != dialog)     /* Canon has deleted that one, and a new one is Canon's own affair */
        cine_canon_histogram.away = 0;
    if (cine_canon_histogram.must_go)
    {
        if (state == SHOWN)
        {
            cine_canon.histogram_show(0);
            cine_canon_histogram.away = dialog;
            cine_canon_histogram.hidden++;
            cine_canon_histogram.after = cine_canon_histogram_read().state;
        }
    }
    else if (cine_canon_histogram.away && (state != HIDDEN || live_view_is_shown()))
    {
        if (state == HIDDEN)
            cine_canon.histogram_show(1);
        cine_canon_histogram.away = 0;
    }
    cine_canon_histogram.asked = 0;
}

/* Takes Canon's histogram away while our diagram covers it, and gives it back afterwards. Our task calls this at each tick. It only decides:
 * Canon's own task does the work a moment later (hide_or_show).
 * wanted: Smart Hide is on, and the diagram would cover the histogram. there: a diagram is on the display now. coming: none yet, but nothing is in
 * its way. A diagram that is on its way for longer than TICKS_WAIT no longer counts as coming, so Canon's histogram does not stay away for
 * nothing.
 * Only one request is under way at a time. When Canon has no free timer, the next one comes after a pause. */
void cine_canon_histogram_tick(uint32_t wanted, uint32_t there, uint32_t coming)
{
    const uint32_t state = cine_canon_histogram_state_read(), live = state != NO_DIALOG && live_view_is_shown();
    cine_canon_histogram.steps++;
    if (there)
        cine_canon_histogram.waited = 0;
    else if ((coming || cine_canon_histogram.away) && live && cine_canon_histogram.waited < TICKS_WAIT && ++cine_canon_histogram.waited == TICKS_WAIT)
        cine_canon_histogram.gone = TICKS_BACK;
    cine_canon_histogram.must_go = wanted && (there || (coming && cine_canon_histogram.waited < TICKS_WAIT));
    cine_canon_histogram.gone = cine_canon_histogram.must_go ? 0 : cine_canon_histogram.gone + (cine_canon_histogram.gone < TICKS_BACK);
    if (cine_canon_histogram.asked)
    {
        if (++cine_canon_histogram.since > TICKS_LOST)
            cine_canon_histogram.asked = 0;
        return;
    }
    cine_canon_histogram.pause -= cine_canon_histogram.pause != 0;
    if (cine_canon_histogram.pause || (cine_canon_histogram.must_go ? state != SHOWN : !cine_canon_histogram.away || cine_canon_histogram.gone < TICKS_BACK
            || (state == HIDDEN && !live)))
        return;
    cine_canon_histogram.since = 0;
    cine_canon_histogram.asked = 1;
    cine_canon_histogram.answer = cine_canon.in_canons_task(hide_or_show);
    if (cine_timer_is_refused(cine_canon_histogram.answer))
    {
        cine_canon_histogram.asked = 0;
        cine_canon_histogram.pause = TICKS_PAUSE;
    }
}
