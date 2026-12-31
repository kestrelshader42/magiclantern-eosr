/* The task of the camera's own waveform, of false color and of the markers: what is wanted, when Canon's program is changed for it, and one step of
 * each of them at every tick. See cine_waveform.h.
 *
 * A change is made when a setting asks for it. On from the beginning are the entry in Canon's menu, and the quick row with its button, which want
 * the diagrams, false color and the markers ready for a clip. The live view has to be off for a change, so the changes are made while Magic Lantern's
 * or Canon's menu is open. For a tool that is switched on, also during one short stop (lv_stop_request). Afterwards they stay; switched off, the
 * hook answers "no" and Canon's program does what it always does. */
#include "dryos.h"
#include "bmp.h"
#include "property.h"
#include "lens.h"
#include "tasks.h"
#include "cine_ml.h"
#include "cine_waveform.h"
#include "cine_markers.h"
#include "cine_testkit.h"
#include "cine_menu.h"
#include "cine_menu_hooks.h"
#include "cine_quick.h"
#include "cine_log.h"
#include "cine_hooks.h"

/* ---- on and off ---- */

static volatile uint32_t changed;       /* both changes for the waveform are in Canon's program */
static volatile uint32_t change_why;    /* or why not: enum cine_why */

/* Is this change in Canon's program wanted but not made yet? One that was refused does not count, it is not tried again by itself. i:
 * CINE_HOOK_... */
static uint32_t hook_is_missing(uint32_t i)
{
    return cine_hooks[i].wanted && !cine_hooks[i].in && !cine_hooks[i].why;
}

/* Together with the change for the waveform those for false color and markers are made too. So they can be switched on later, in a clip as
 * well, and the marks of Spot and Select Line are there from the beginning */
static uint32_t hook_is_due(uint32_t i, uint32_t waveform)
{
    return hook_is_missing(i) || (waveform && (i == CINE_HOOK_COLOURS || i == CINE_HOOK_MARKERS) && !cine_hooks[i].in && !cine_hooks[i].why);
}

static volatile uint32_t level, choice;
static volatile uint32_t drawn;         /* the choice is a diagram that the processor draws: it needs neither the unit nor a new live view */
static volatile uint32_t shows;         /* a diagram of any kind is wanted: also over a picture in playback */
static volatile uint32_t hide_canons;   /* Canon's own histogram goes while a diagram is there */
static volatile uint32_t patient;       /* the unit only has to be ready, for a diagram that is switched on in a clip: no stop for that */
static uint32_t wish;                   /* number of the last live view before it was switched on */
static uint32_t hindered;               /* what the last live view had in the way */
static uint32_t held_off, held_since;   /* a menu holds the live view off, since this ms */
static uint32_t stops;                  /* stops of the live view that were asked for since the wish */
static volatile uint32_t other_way;     /* this live view does not pass the unit: movies with two pictures from the chip, 8K for example */

#define STOPPED_MS 500      /* the live view has been off so long before Canon's program is changed */
#define STOPS_MOST 3        /* a stop can be lost, when Canon does not go into its menu. Then once more after a pause */
#define STOP_PAUSE_MS 5000
#define AFTER_CLIP_MS 5000  /* Canon opens its live view again after a clip */

/* Has a menu held the live view off for STOPPED_MS? Only then Canon's program may be changed, because nothing of the old live view is still at
 * work. 1: yes. */
static int live_view_is_long_off(void)
{
    return held_off && (uint32_t)get_ms_clock() - held_since >= STOPPED_MS;
}

/* 1: no stop is needed, or not any more. The next live view opens the unit, or says why not */
static int stop_is_done(void)
{
    if (!level || !is_movie_mode() || change_why || other_way)
        return 1;
    return changed && (cine_unit_is_open() || (live_view_is_long_off() && !hook_is_due(CINE_HOOK_COLOURS, 1) && !hook_is_due(CINE_HOOK_MARKERS, 1)));
}

/* Whoever has stopped the live view, a menu or lv_stop_request(): the changes are made then */
static void change_while_stopped(void)
{
    if (!cine_hooks_live_view_is_held())
        held_off = 0;
    else if (!held_off)
    {
        held_since = get_ms_clock();
        held_off = 1;
    }
    if (!live_view_is_long_off())
        return;
    if (!changed && !change_why && level && is_movie_mode())
    {
        const uint32_t why = cine_hooks_waveform_apply();
        if (why == CINE_NEXT_LIVE_VIEW)
            held_off = 0;
        else
            change_why = why;
        changed = why == CINE_FINE;
    }
    for (uint32_t i = 0; i < CINE_HOOKS && held_off; i++)
    {
        if (!hook_is_due(i, level && is_movie_mode() && !change_why))
            continue;
        const uint32_t why = cine_hooks_hook_apply(i);
        if (why == CINE_NEXT_LIVE_VIEW)
            held_off = 0;
        else
            cine_hooks[i].why = why;
        cine_hooks[i].in = why == CINE_FINE;
    }
}

/* Are the changes for false color and markers made, or not wanted? lv_stop_request() asks this to see whether the live view may come back. */
static int hooks_are_done(void)
{
    return !hook_is_missing(CINE_HOOK_COLOURS) && !hook_is_missing(CINE_HOOK_MARKERS);
}

/* After a start with one of them on: the live view is there already. Once for each wish, at most three times when a stop is lost */
static uint32_t hook_stops;

/* Stops the live view for a moment when false color or markers wait for their change in Canon's program. Not during a clip, and not while the
 * camera writes. */
static void stop_for_hooks(void)
{
    static uint32_t last;
    if (hooks_are_done() || !lv || RECORDING || cine_camera_is_busy() || lv_stop_pending() || hook_stops >= STOPS_MOST)
        return;
    if (hook_stops && get_ms_clock() - last < STOP_PAUSE_MS)
        return;
    last = get_ms_clock();
    hook_stops += lv_stop_request("markers", hooks_are_done, 3000);
}

/* 1, once: a live view that began with a clip, or just after it while the camera still wrote, got no unit, and now nothing is in the way */
static uint32_t note_clip_end(void)
{
    static uint32_t clip_at, number;    /* the last moment of a clip or of writing in ms, and the last live view before it */
    if (RECORDING || cine_camera_is_busy())
    {
        clip_at = get_ms_clock() | 1;
        number = cine_opening.answered;
    }
    else if (clip_at && (uint32_t)get_ms_clock() - clip_at > AFTER_CLIP_MS)
        clip_at = 0;
    else if (clip_at && level && changed && cine_opening.answered - number <= 1u && cine_opening.answered != wish && cine_opening.answered != cine_opening.given
        && cine_opening.why == CINE_BUSY)
    {
        clip_at = 0;
        return 1;
    }
    return 0;
}

/* The unit opens only with a live view that begins after the wish */
static void stop_for_unit(void)
{
    static uint32_t last;
    if (note_clip_end())     /* the waveform comes back by itself */
    {
        wish = cine_opening.answered;
        stops = 0;
    }
    if (!level || patient || !lv || !is_movie_mode() || RECORDING || stop_is_done() || stops >= STOPS_MOST || lv_stop_pending())
        return;
    if (changed && cine_opening.answered != wish)
        return;     /* this live view was asked and said no: another stop would change nothing */
    if (stops && get_ms_clock() - last < STOP_PAUSE_MS)
        return;
    last = get_ms_clock();
    stops += lv_stop_request("waveform", stop_is_done, 3000);
}

/* A new wish: what the live view said while the unit was off, or only had to be ready, is old. Now the live view may be stopped for it */
static void begin_wish(void)
{
    wish = cine_opening.answered;
    hindered = change_why = CINE_FINE;
    for (uint32_t i = CINE_HOOK_COLOURS; i <= CINE_HOOK_MARKERS; i++)
        if (!cine_hooks[i].in)
            cine_hooks[i].why = CINE_FINE;
    stops = 0;
}

static uint32_t no_memory;

/* Says which diagram the user wants. The page Cine passes this on at each tick, and the tests use it too. It only notes the wish: the task goes
 * there step by step, and cine_waveform_status() says how far it is.
 * new_level: CINE_WANT_OFF, CINE_WANT_ONLY_OPEN or CINE_WANT_SHOW, also with CINE_READY_FOR_CLIP. new_choice: the diagram, made with
 * CINE_CHOICE_MAKE(). no_histogram: Canon's own histogram goes while the diagram covers it.
 * As long as the memory of the maps is not known to be free, every wish counts as off. */
void cine_waveform_want(uint32_t new_level, uint32_t new_choice, uint32_t no_histogram)
{
    uint32_t ready = new_level & CINE_READY_FOR_CLIP;
    new_level &= ~CINE_READY_FOR_CLIP;
    no_memory = new_level != CINE_WANT_OFF || ready ? cine_memory_why_not() : CINE_FINE;
    if (no_memory)      /* every diagram lies in this memory, also those that the processor draws */
        new_level = ready = CINE_WANT_OFF;
    choice = new_choice;
    shows = new_level == CINE_WANT_SHOW;
    hide_canons = no_histogram && new_level == CINE_WANT_SHOW;
    drawn = new_level == CINE_WANT_SHOW && CINE_CHOICE_TYPE(new_choice) >= CINE_HISTOGRAM;
    if (drawn)      /* a unit that is open stays so until the live view closes, for the way back */
        new_level = level && cine_unit_is_open() ? CINE_WANT_ONLY_OPEN : CINE_WANT_OFF;
    const uint32_t only_ready = ready && new_level != CINE_WANT_SHOW, waited = patient;
    if (only_ready)
        new_level = CINE_WANT_ONLY_OPEN;
    patient = only_ready;
    if (new_level == level && only_ready == waited)
        return;
    if (level == CINE_WANT_OFF || (waited && !only_ready && !cine_unit_is_open()))
        begin_wish();
    level = new_level;
    __atomic_store_n(&cine_opening.wanted, new_level != CINE_WANT_OFF, __ATOMIC_RELEASE);
}

static volatile uint32_t drawn_why;

/* Why is the diagram not there? For the page Cine, the log and the tests.
 * Returns enum cine_why. CINE_FINE: it is there, or nothing is in its way. */
uint32_t cine_waveform_status(void)
{
    if (no_memory)
        return no_memory;
    if (drawn)
        return !is_movie_mode() ? CINE_PHOTO : !cine_canon_is_known() ? CINE_OTHER_PROGRAM : lv ? drawn_why : CINE_FINE;
    if (!level)
        return CINE_NOT_WANTED;
    if (!is_movie_mode())
        return CINE_PHOTO;
    if (change_why)
        return change_why;
    if (hindered == CINE_OTHER_SIZE)
        return hindered;
    if (cine_opening.answered == wish && !cine_unit_is_open())
        return CINE_NEXT_LIVE_VIEW;
    if (cine_opening.answered != cine_opening.given)
        return cine_opening.why;
    return hindered ? hindered : cine_waveform_state.why;
}

static uint32_t colours_show, colours_levels;
static const struct cine_marker_settings *marker_settings;

/* Notes whether a change in Canon's program is wanted. A new wish forgets why it was refused before, so off and on again is another try. The
 * change itself waits until the live view is off.
 * i: CINE_HOOK_... wanted: 1 or 0. */
static void want_hook(uint32_t i, uint32_t wanted)
{
    if (wanted && !cine_hooks[i].wanted)
    {
        cine_hooks[i].why = CINE_FINE;
        hook_stops = 0;
    }
    cine_hooks[i].wanted = wanted;
}

/* Can false color be there in this mode of the camera? In movie mode always, for photos only when the user has asked for it. */
static uint32_t colors_are_possible(void) { return is_movie_mode() || (colours_show & CINE_IN_PHOTOS); }

/* Says whether false color is wanted. The page Cine passes this on at each tick, the tests use it too.
 * show: bit 0 rear screen, bit 1 viewfinder, and CINE_IN_PHOTOS, CINE_COLOURS_READY. levels: CINE_LEVELS_... */
void cine_false_color_want(uint32_t show, uint32_t levels)
{
    colours_show = show;
    colours_levels = levels;
    want_hook(CINE_HOOK_COLOURS, (show & (3u | CINE_COLOURS_READY)) && colors_are_possible());
}

/* Says which markers are wanted. settings: they are read again at each tick, so they have to stay where they are. 0: no markers. */
void cine_markers_want(const struct cine_marker_settings *settings)
{
    marker_settings = settings;
    want_hook(CINE_HOOK_MARKERS, settings != 0);
}

/* What stands in the way of a change in Canon's program? i: CINE_HOOK_... CINE_FINE: it is made, or not wanted. CINE_NEXT_LIVE_VIEW: it waits
 * until the live view is off. Otherwise why it was refused. */
static uint32_t hook_status(uint32_t i)
{
    return cine_hooks[i].why ? cine_hooks[i].why : cine_hooks[i].in || !cine_hooks[i].wanted ? CINE_FINE : CINE_NEXT_LIVE_VIEW;
}

/* Why is false color not there? For the page Cine, the log and the self-test. CINE_FINE: nothing is in its way. */
uint32_t cine_false_color_status(void)
{
    if (!colors_are_possible())
        return CINE_PHOTO;
    const uint32_t why = hook_status(CINE_HOOK_COLOURS);
    return why || !cine_hooks[CINE_HOOK_COLOURS].in || !lv ? why : cine_false_color.why;
}

/* Why are the markers not there? For the page Cine, the log and the self-test. CINE_FINE: nothing is in their way. */
uint32_t cine_markers_status(void)
{
    return hook_status(CINE_HOOK_MARKERS);
}

/* ---- the entry in Canon's menu, and the quick row ---- */

static uint32_t row_there;

/* Says whether our entry in Canon's menu and the quick row are wanted.
 * entry: the entry in Canon's menu, which needs two changes in Canon's program. row: the quick row, a button or a page of ours is in use, so the
 * task has to look after them. Without row there is no entry either. When Canon's menu program is not the known one, both stay off. */
void cine_menu_want(uint32_t entry, uint32_t row)
{
    row_there = row && cine_canon_is_known() && cine_menu_program_is_known();
    want_hook(CINE_HOOK_MENU_TEXT, CINE_HAS_MENU && entry && row_there);
    want_hook(CINE_HOOK_MENU_START, CINE_HAS_MENU && entry && row_there);
}

/* Does Canon's menu have our entry now? 1: both changes are made. That can take until a menu was open for the first time. */
uint32_t cine_menu_is_hooked(void)
{
    return cine_hooks[CINE_HOOK_MENU_TEXT].in && cine_hooks[CINE_HOOK_MENU_START].in;
}

/* Why is our entry not in Canon's menu? For the page Cine and the self-test. CINE_FINE: nothing is in its way. */
uint32_t cine_menu_status(void)
{
    if (!cine_canon_is_known() || !cine_menu_program_is_known())
        return CINE_OTHER_PROGRAM;
    return hook_status(CINE_HOOK_MENU_TEXT) ? hook_status(CINE_HOOK_MENU_TEXT) : hook_status(CINE_HOOK_MENU_START);
}

/* Copies all that this file knows into one record, so cine_log.c can write a line when something has changed. to: gets it. */
void cine_waveform_report(struct cine_told *to)
{
    *to = (struct cine_told)
    {
        .level = level, .choice = choice, .ready = patient, .drawn = drawn,
        .changed = changed, .change_why = change_why, .stops = stops,
        .refused = cine_refused.step, .address = cine_refused.address, .error = cine_refused.error,
        .menu = cine_menu_program_is_known(),
        .playback = cine_playback_is_known(),
    };
    for (uint32_t i = 0; i < CINE_HOOKS; i++)
    {
        to->wanted[i] = cine_hooks[i].wanted;
        to->in[i] = cine_hooks[i].in;
        to->why[i] = cine_hooks[i].why;
    }
}

/* One step of the waveform unit, and a look whether this live view passes the unit at all. Only after the changes in Canon's program are made.
 * camera: what Magic Lantern knows about the camera. why: what is in the way of a diagram now, CINE_FINE for nothing. */
static void advance_unit(const struct cine_camera *camera, uint32_t why)
{
    cine_waveform_tick(level == CINE_WANT_SHOW && why == CINE_FINE, choice);
    other_way = cine_view_other_way_check(why == CINE_FINE);
    if (camera->live && why != CINE_COVERED)
        hindered = other_way ? CINE_OTHER_SIZE : why;
}

/* Is there something that is looked at 50 times in a second? 5 times are enough to see a new wish */
static int needs_quick_ticks(uint32_t drawn_before)
{
    return level || drawn || drawn_before || shows || row_there || cine_testkit_running || cine_quick_menu_is_busy() || cine_playback.shown
        || cine_playback.phase || cine_canon_histogram.away || cine_waveform_state.state != CINE_CLOSED || cine_false_color.busy
        || cine_hooks[CINE_HOOK_COLOURS].wanted || cine_hooks[CINE_HOOK_MARKERS].wanted;
}

/* One step of false color and of the markers, each only when its change in Canon's program is made. They go on when they are switched off, so that
 * they can clean up. */
static void advance_colors_and_markers(const struct cine_camera *camera)
{
    static const struct cine_marker_settings none;    /* all off */
    if (cine_hooks[CINE_HOOK_COLOURS].in)
        cine_false_color_tick(camera, colours_show, colours_levels);
    if (cine_hooks[CINE_HOOK_MARKERS].in)
        cine_markers_tick(camera, marker_settings ? marker_settings : &none);
}

/* The diagram over the live picture, and Canon's own histogram behind it. 1: a drawn one is there, or still has to be taken off */
static uint32_t advance_diagram(const struct cine_camera *camera)
{
    const uint32_t why = cine_view_check(camera);
    cine_drawn_tick(drawn && why == CINE_FINE, choice);
    drawn_why = why ? why : cine_drawn.why;
    const uint32_t still_drawn = drawn || cine_drawn.shown;
    if (!still_drawn)
        cine_canon.counts(0);
    if (changed)
        advance_unit(camera, why);
    cine_canon_histogram_tick(hide_canons && cine_canon_histogram_is_covered(choice), cine_waveform_state.shown || cine_drawn.shown,
        why == CINE_FINE && (drawn || level == CINE_WANT_SHOW) && cine_waveform_status() == CINE_FINE);
    return still_drawn;
}

/* Our task: everything of the module that is not done in a task of Canon's happens here, one step at each tick. The order matters: first the page
 * says what is wanted, then Canon's program is changed or the live view stopped for it, then each tool makes its step. */
static void waveform_task(void *unused)
{
    uint32_t drawn_before = 0;  /* one more step after the end, to take the diagram off */
    TASK_LOOP
    {
        msleep(needs_quick_ticks(drawn_before) ? 20 : 200);
        cine_page_tick();
        if (row_there || cine_quick_menu_is_busy())     /* a key that is held for Canon is let go in any case */
        {
            cine_video_page_tick();
            cine_quick_row_tick();
        }

        change_while_stopped();
        stop_for_unit();
        stop_for_hooks();
        cine_log_tick();

        const struct cine_camera camera =
        {
            .movie = is_movie_mode(),
            .live = lv != 0,
            .idle = lv && liveview_display_idle(),
        };
        advance_colors_and_markers(&camera);
        if ((shows || cine_playback.shown || cine_playback.phase) && cine_playback_is_known())
            cine_playback_tick(shows && !gui_menu_shown(), choice);
        if ((changed || drawn || drawn_before || cine_canon_histogram.away) && cine_canon_is_known())
            drawn_before = advance_diagram(&camera);
    }
}

/* The stack is ours: while the live view is on, Canon's memory for the stacks of tasks has hardly a piece of this size left */
#define STACK_MARK 0x19980218u      /* as DryOS marks a stack that nobody has used */
static uint32_t stack[0x2000 / 4] __attribute__((aligned(8)));

/* How many bytes of the task's stack were never used? For the log of the self-test, to see whether the stack is large enough. */
uint32_t cine_waveform_stack_left(void)
{
    uint32_t words = 0;
    while (words < sizeof(stack) / 4 && stack[words] == STACK_MARK)
        words++;
    return 4 * words;
}

/* Starts our task, once, when the module is loaded. Returns 0: Canon has refused it, and the module does not start. */
uint32_t cine_waveform_start(void)
{
    for (uint32_t i = 0; i < sizeof(stack) / 4; i++)
        stack[i] = STACK_MARK;
    const uint32_t task = (uint32_t)task_create_with_stack("cinewf_task", 0x1a, stack, sizeof(stack), waveform_task, 0);
    return task && !(task & 1);     /* odd: an error of Canon's */
}
