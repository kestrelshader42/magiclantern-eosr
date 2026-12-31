/* Runs in the camera: page Debug, "Cine self-test" and "Cine self-test, long". Do the tools of the page Cine work on this camera? This file has what the rows
 * need, the rows for both and those of the short one (cine_selftest.h). The unit tests, for a PC, are in the folder tests.
 *
 * After SET there is nothing to do: the test presses the buttons itself, as Magic Lantern does it everywhere. Any button of the user stops it. Movie mode,
 * size and exposure stay as they are, the settings of the page Cine are put back, and the clips of the test stay on the card. */
#include "dryos.h"
#include "bmp.h"
#include "menu.h"
#include "property.h"
#include "lens.h"
#include "tasks.h"
#include "battery.h"           /* GetBatteryLevel(), 0: not known yet */
#include "cine_ml.h"
#include "cine_waveform.h"
#include "cine_markers.h"
#include "cine_menu.h"
#include "cine_menu_hooks.h"
#include "cine_menu_settings.h"
#include "cine_quick.h"
#include "cine_testkit.h"
#include "cine_selftest.h"

/* ---- the camera ---- */

/* Is the live picture of a movie there, with nothing over it? Most rows need that. */
int cine_selftest_live_view_is_free(void)            { return cine_testkit_view_is_fine(); }

/* Is the camera in playback? */
int cine_selftest_is_playback(void)     { return CURRENT_GUI_MODE == GUIMODE_PLAY; }

/* Is Canon's menu open, and not Magic Lantern's? */
int cine_selftest_is_canon_menu(void)         { return CURRENT_GUI_MODE == GUIMODE_MENU && !gui_menu_shown(); }

/* Is no stop of the live view under way? A stop opens Canon's menu for a moment. */
int cine_selftest_no_stop_is_pending(void)         { return !lv_stop_pending(); }

/* REC is the same button for start and stop, so a second one goes only while there is surely no clip */
static int may_press_again(int key) { return key != CINE_KEY_REC || (!cine_canon.read(CINE_CLIP) && !RECORDING && !cine_camera_is_busy()); }

/* Presses a button for the user and waits until it has done its work. After two tries without effect it asks the user to press it.
 * key: Canon's number of the button. name: its name for the user. good: 1 when the button has worked. ms: how long one try may take.
 * Returns 1: it has worked. 0: not, and the row is "not checked"; or the test ends. */
int cine_selftest_button_press(int key, const char *name, int (*good)(void), int ms)
{
    char text[48];
    snprintf(text, sizeof(text), "Button %s", name);
    for (int i = 0; i < 2; i++)
    {
        if (may_press_again(key) && !cine_selftest.ended && !good())
        {
            cine_selftest_rec_at = key == CINE_KEY_REC ? get_ms_clock() : cine_selftest_rec_at;
            cine_testkit_button_press(key, 100);
        }
        if (cine_selftest_wait_until(good, ms, text))
            return 1;
    }
    if (cine_selftest.ended)
        return 0;
    cine_testkit_log_write("  the button %s does nothing, mode %x\n", name, CURRENT_GUI_MODE);
    snprintf(text, sizeof(text), "Please press %s once", name);
    cine_selftest.asked = 1;
    const int rec_too = key == CINE_KEY_REC ? CINE_REC_TOO : 0;
    cine_testkit_key_policy_set(CINE_KEYS_ASKED | rec_too);
    const int done = cine_selftest_wait_until(good, 20000, text);
    cine_selftest_rec_at = key == CINE_KEY_REC ? get_ms_clock() : cine_selftest_rec_at;
    cine_testkit_key_policy_set(CINE_KEYS_FREE | rec_too);     /* a second press for the same text is no wish to stop */
    if (done)
        cine_selftest_pause(1000, "");
    cine_testkit_key_policy_set(0);
    return done || cine_selftest_not_checked("The button %s had no effect.", name);
}

static uint32_t opening_before;

/* Has a new live view opened since cine_selftest_live_view_reopen() began? */
static int opening_is_answered(void)           { return cine_opening.answered != opening_before; }

/* Is the waveform unit open, but not counting yet? */
static int unit_is_ready(void)             { return cine_waveform_state.state == CINE_READY; }

/* Is the unit closed, and the live picture there? */
static int unit_is_closed(void)             { return !cine_unit_is_open() && cine_selftest_live_view_is_free(); }

/* Stops the live view for a moment, so that Canon opens it anew and asks us about the unit. Returns 1: it is back. 0: not, and the row knows why. */
int cine_selftest_live_view_reopen(void)
{
    static const char text[] = "The live view stops for a moment";
    opening_before = cine_opening.answered;
    if (!cine_selftest_wait_until(cine_selftest_no_stop_is_pending, 10000, text) || !cine_testkit_live_view_stop())
        return cine_selftest_not_checked("The live view could not be stopped.");
    if (cine_selftest_wait_until(opening_is_answered, 20000, text) && cine_selftest_wait_until(cine_selftest_live_view_is_free, 10000, text))
        return 1;
    return cine_selftest_live_view_is_free() ? cine_selftest_bad("The live view came back without a word of the opening.")
        : cine_selftest_not_checked("The live view did not come back in time.");
}

/* ---- diagram, false color and markers ---- */

static struct { uint32_t choice; int colors, markers; } want;

/* Does the processor draw this diagram, and not the unit? */
static int is_drawn_type(uint32_t choice) { return CINE_CHOICE_TYPE(choice) >= CINE_HISTOGRAM; }

/* On the display in use, and of the kind that was asked for: not what the one before has left */
static int diagram_is_there(void)
{
    const uint32_t display = cine_canon.read(CINE_DISPLAY);
    if (!want.choice)
        return 1;
    if (is_drawn_type(want.choice))            /* Canon's setting makes three colors of a histogram: the next number */
        return cine_drawn.shown && cine_drawn.display == display && CINE_CHOICE_TYPE(cine_drawn.choice) - CINE_CHOICE_TYPE(want.choice) <= 1u;
    return cine_waveform_state.shown && cine_waveform_state.choice == want.choice && cine_waveform_state.maps >= 3
        && cine_waveform_state.plan.layer[CINE_LAYER_DISPLAY] == display;
}

/* Is false color seen, or not asked for? */
static int colors_are_there(void)       { return !want.colors || cine_false_color.shown; }

/* Are the markers there, or not asked for? */
static int markers_are_there(void)      { return !want.markers || (cine_markers.why == MARKERS_SEEN && cine_markers.boxes); }

/* Is everything there now that cine_selftest_tools_choose() has asked for? */
static int all_is_there(void)          { return diagram_is_there() && colors_are_there() && markers_are_there(); }

/* The same for the rows in the other files. */
int cine_selftest_all_is_there(void)           { return all_is_there(); }

/* Is no diagram on the display, and does the unit count nothing? */
int cine_selftest_diagram_is_gone(void)
{
    return !cine_waveform_state.shown && !cine_drawn.shown && cine_waveform_state.state != CINE_COUNTING && cine_waveform_state.state != CINE_STOPPING;
}

/* Are there no markers in the list for Canon? */
int cine_selftest_markers_are_gone(void)    { return !cine_markers.boxes; }
/* A display that is off keeps its ranges until it is on again: nobody sees them, and they are taken out then */
int cine_selftest_colors_are_gone(void)
{
    const uint32_t display = cine_canon.read(CINE_DISPLAY) & 1u;
    return !cine_false_color.shown && (!cine_false_color.used[display] || cine_false_color.dark[display]);
}

/* Switches a set of markers on, without touching the user's settings. set: 1 center, lines and grid; 2 mask and safe area; 3 two frames; 0 none. */
static void choose_markers(int set)
{
    static struct cine_marker_settings s;
    if (!set)
    {
        cine_markers_want(0);
        return;
    }
    for (uint32_t i = 0; i < MARKERS_COMMON; i++)
        s.common[i] = cine_markers_plan_limits(MARKER_USERS, i).start;
    for (uint32_t u = 0; u < MARKER_USERS; u++)
        for (uint32_t i = 0; i < MARKER_SETTINGS; i++)
            s.user[u][i] = cine_markers_plan_limits(u, i).start;
    s.common[MARKERS_SHOW] = 3;
    if (set == 1)
    {
        s.common[MARKERS_CENTER] = MARKER_RED;
        s.common[MARKERS_HORIZONTAL] = MARKER_YELLOW;
        s.common[MARKERS_VERTICAL] = MARKER_BLUE;
        s.common[MARKERS_GRID] = MARKER_WHITE;
    }
    else if (set == 2)
    {
        s.common[MARKERS_ASPECT] = MARKER_MASK_75;
        s.common[MARKERS_SAFE] = MARKER_GREEN;
        s.common[MARKERS_BASIS] = 1;
    }
    else
    {
        s.user[0][MARKER_COLOUR] = MARKER_GREEN;
        s.user[0][MARKER_WIDTH] = 960;
        s.user[0][MARKER_HEIGHT] = 540;
        s.user[1][MARKER_COLOUR] = MARKER_YELLOW;
        s.user[1][MARKER_SIZE_BY] = MARKER_AREA_MAGNIFIED;
        s.user[1][MARKER_AREA] = MARKER_OF_1;
        s.user[1][MARKER_MAGNIFICATION] = 50;
        s.user[1][MARKER_PLACE_BY] = MARKER_ON_1;
    }
    cine_markers_want(&s);
}

static uint32_t kept_open;                  /* CINE_READY_FOR_CLIP or 0 */

/* Keeps the unit and the changes in Canon's program ready for a clip, because the live view cannot be stopped in it. on: 0, not any more. */
void cine_selftest_unit_keep_open(int on) { kept_open = on ? CINE_READY_FOR_CLIP : 0; }

/* Says which tools have to be on the display from now on, and asks for them. The page Cine does that otherwise, but it says nothing while a test
 * runs.
 * choice: the diagram, 0 none. colors: 1, false color. markers: 0 none, 1 to 3 a set of choose_markers(). */
void cine_selftest_tools_choose(uint32_t choice, int colors, int markers)
{
    want.choice = choice;
    want.colors = colors;
    want.markers = markers;
    cine_waveform_want((choice ? CINE_WANT_SHOW : CINE_WANT_OFF) | kept_open, choice, 1);
    cine_false_color_want((colors ? 3 : 0) | (kept_open ? CINE_COLOURS_READY : 0), CINE_LEVELS_AUTO);
    choose_markers(markers);
}

/* Is this reason outside of our tools, like photo mode, heat or a cable? Then the row is "not checked" and not "bad".
 * why: enum cine_why. Returns the words for the user, or 0: no. */
const char *cine_selftest_outside_reason(uint32_t why)
{
    static const uint8_t outside[] =
    {
        CINE_PHOTO, CINE_CABLE, CINE_HOT, CINE_CANON_ERROR, CINE_MAGNIFIED, CINE_COVERED, CINE_CLIP_FIRST, CINE_OTHER_PICTURE,
        CINE_OTHER_SIZE, CINE_HDR, CINE_NO_POWER, CINE_OTHER_COLORS,
    };
    for (int i = 0; i < COUNT(outside); i++)
        if (why == outside[i])
            return why == CINE_CLIP_FIRST ? "The card is too slow for this movie mode." : cine_reason_text(why);
    return 0;
}

/* Is something outside of our tools in the way just now? Returns the words for the user, or 0: nothing. */
static const char *reason_from_outside(void)
{
    const struct cine_camera camera = { .movie = is_movie_mode(), .live = lv != 0, .idle = lv && liveview_display_idle() };
    const uint32_t why[] = { cine_view_check(&camera), want.choice ? cine_waveform_status() : 0, want.colors ? cine_false_color_status() : 0 };
    for (int i = 0; i < COUNT(why); i++)
        if (cine_selftest_outside_reason(why[i]))
            return cine_selftest_outside_reason(why[i]);
    /* Canon counts, but its numbers do not change: a dark picture that stands still */
    return want.choice && is_drawn_type(want.choice) && cine_drawn.why == CINE_NO_COUNT && cine_drawn.table ? "The picture is too dark and still to count." : 0;
}

/* Writes the whole state into the log when a tool does not come: unit, live view, displays, and how the last opening was answered. */
static void log_state(void)
{
    const struct cine_waveform_state *s = &cine_waveform_state;
    const struct cine_opening *o = &cine_opening;
    const uint32_t *w = o->log;
    cine_testkit_log_write("  state %d, open %d, shown %d %d, reason %d %d %d, live view %d, mode %x, over it %d, display %d, picture %d x %d\n", s->state,
        cine_unit_is_open(), s->shown,
        cine_drawn.shown, cine_waveform_status(), cine_false_color_status(), cine_markers_status(), lv, CURRENT_GUI_MODE, cine_canon.read(CINE_OVER),
            cine_canon.read(CINE_DISPLAY), s->width, s->height);
    cine_testkit_log_write("  opening %d: %s, condition %d, value %x, mode %d, picture %d x %d, kind %x %x %x %x, power %d %d %d %d\n", o->answered,
        o->answered == o->given ? "yes" : "no",
        o->condition, o->value, w[CINE_LOG_MODE], w[CINE_LOG_WIDTH], w[CINE_LOG_HEIGHT], w[CINE_LOG_P10], w[CINE_LOG_P14], w[CINE_LOG_P18], w[CINE_LOG_P1C],
        w[CINE_LOG_POWER], w[CINE_LOG_POWER + 1], w[CINE_LOG_POWER + 2], w[CINE_LOG_POWER + 3]);
}

/* It did not come, or did not stay. What has covered the picture can be seen a moment later than what it has covered */
static int report_missing(const char *text, int came)
{
    const int diagram = !diagram_is_there(), colors = !colors_are_there(), markers = !markers_are_there();
    const uint32_t status = diagram ? cine_waveform_status() : colors ? cine_false_color_status() : cine_markers_status();
    cine_selftest_pause(300, text);
    const char *const outside = reason_from_outside();
    log_state();
    if (outside)
        return cine_selftest_not_checked("%s: %s", text, outside);
    return cine_selftest_bad("%s:%s%s%s %s. %s", text, diagram ? " diagram" : "", colors ? " false color" : "", markers ? " markers" : "", came ? "went away"
        : "not there",
        cine_reason_text(status));
}

#define COMES_MS 20000      /* so long it may take: Canon has to open its live view anew, */
#define COMES_IN_CLIP_MS 6000   /* but not in a clip */
#define AWAY_MS 1500        /* so long it may be away: Canon redraws its own things now and then, */
#define AWAY_OFTEN 3        /* and so often */
#define GAP_MS 200          /* what is shorter is not seen as away */
#define PICTURES_LEAST 20   /* for fewer the first and the last one decide how many maps there are */

struct counts { uint32_t maps, pictures; };

/* How many maps the unit has finished so far, and how many live pictures there were. */
static struct counts read_counts(void) { return (struct counts){ cine_waveform_state.done, cine_waveform_state.passed }; }

struct watch
{
    int came;                   /* so often it came, 0: not yet */
    int there_at, seen_at;      /* this time: since when, and seen last */
    int longest, stood;         /* the longest gap, and how long it stood there in all, in ms */
    struct counts from, to;     /* this time */
    uint32_t drawn;             /* maps of the processor before it came */
};

/* Adds the time for which all was there just now, with its maps and pictures, to the sums of this watch. */
static void add_to_counts(struct watch *w)
{
    w->stood += w->seen_at - w->there_at;
    cine_selftest.maps += w->to.maps - w->from.maps;
    cine_selftest.pictures += w->to.pictures - w->from.pictures;
}

/* It is there. 0: it came and went too often */
static int note_presence(struct watch *w)
{
    const int gap = w->came ? cine_selftest_ms_since(w->seen_at) : 0;
    if (!w->came || gap > GAP_MS)       /* the numbers are for a diagram that stands there: they begin anew */
    {
        add_to_counts(w);
        if (++w->came > 1 + AWAY_OFTEN)
            return 0;
        w->drawn = w->came > 1 ? w->drawn : cine_drawn.maps;
        w->there_at = get_ms_clock();
        w->from = read_counts();
        cine_waveform_state.shortest = cine_waveform_state.longest = 0;
    }
    w->longest = MAX(w->longest, gap);
    w->seen_at = get_ms_clock();
    w->to = read_counts();
    return 1;
}

/* Has something been missing for too long? It may take longer to come for the first time than to come back. */
static int is_away_too_long(const struct watch *w)
{
    return cine_selftest_ms_since(w->seen_at) > (w->came ? AWAY_MS : cine_selftest_clip_is_recording() ? COMES_IN_CLIP_MS : COMES_MS);
}

/* It stood there. Was it at work too? */
static int judge_watch(const struct watch *w, const char *text)
{
    const int hardware = want.choice && !is_drawn_type(want.choice);
    const uint32_t drawn = cine_drawn.maps - w->drawn;
    if (cine_selftest_has_clip_hint())
        ;                                   /* the long clip has a line for each minute */
    else if (hardware)
        cine_testkit_log_write("  %s: %d maps, %d live pictures in %d ms, %d to %d us from map to map, away for %d ms, picture %d x %d\n", text,
            cine_selftest.maps, cine_selftest.pictures, w->stood,
            cine_waveform_state.shortest, cine_waveform_state.longest, w->longest, cine_waveform_state.width, cine_waveform_state.height);
    else if (want.choice)
        cine_testkit_log_write("  %s: drawn %d times in %d ms, %d points, away for %d ms\n", text, drawn, w->stood, cine_drawn.points, w->longest);
    if (hardware && w->stood >= 1000 && cine_selftest.pictures * 100 < (uint32_t)w->stood)
        return cine_selftest_not_checked("%s: only %d live pictures in %d ms.", text, cine_selftest.pictures, w->stood);
    if (hardware && cine_selftest.pictures >= PICTURES_LEAST && (cine_selftest.maps + w->came) * 10 < cine_selftest.pictures * 9)
        return cine_selftest_bad("%s: only %d maps for %d live pictures.", text, cine_selftest.maps, cine_selftest.pictures);
    if (want.choice && !hardware && w->stood >= 3000 && !drawn)     /* Canon's numbers did not change: that can be the picture */
        return cine_selftest_not_checked("%s: always the same. The picture may stand still.", text);
    return 1;
}

/* Do the tools come, stay, and work? The heart of most rows.
 * ms: how long all of them have to be there. text: what is tested, for the display and the reason.
 * Returns 1: yes. 0: no, and the row knows why; or the test ends. When the user skips the rest of the long clip with SET, the watch ends with 1. */
int cine_selftest_tools_watch(int ms, const char *text)
{
    const int start = get_ms_clock();
    struct watch w = { .there_at = start, .seen_at = start };
    cine_selftest.maps = cine_selftest.pictures = 0;
    while (!cine_selftest.until || cine_selftest_ms_since(cine_selftest.until) < 0)
    {
        if (!all_is_there())
        {
            if (is_away_too_long(&w))
                return report_missing(text, w.came);
        }
        else if (!note_presence(&w))
            return reason_from_outside() ? cine_selftest_not_checked("%s: %s", text, reason_from_outside()) : cine_selftest_bad("%s: it comes and goes.", text);
        else if (cine_selftest_ms_since(w.there_at) >= ms)
            break;
        if (!cine_selftest_tick(text) || (cine_selftest_has_clip_hint() && cine_testkit_set_was_pressed()))
            return !cine_selftest.ended;
        if (kept_open && cine_canon.read(CINE_CLIP) && !cine_selftest_clip_is_recording())
            return 0;                       /* the clip is over: the row says why */
    }
    if (!w.came)                            /* the time was over before */
        return cine_selftest_ms_since(start) >= COMES_IN_CLIP_MS ? report_missing(text, 0) : cine_selftest_not_checked("%s: too little time to see it.", text);
    add_to_counts(&w);
    return judge_watch(&w, text);
}

/* Begins a row: waits for the live view and shows a small waveform. Returns 1: it is there. 0: not, and the row knows why. */
int cine_selftest_row_begin(void)
{
    static const char text[] = "Waiting for the live view";
    kept_open = 0;
    if (!cine_selftest_wait_until(cine_selftest_live_view_is_free, 20000, text) || !cine_selftest_wait_until(cine_selftest_no_stop_is_pending, 10000, text))
        return cine_selftest_not_checked("The live view is not free.");
    cine_selftest_tools_choose(CINE_SELFTEST_LINE, 0, 0);
    return cine_selftest_tools_watch(500, "Waveform");
}

/* ---- settings of the page Cine ---- */

static int kept[CINE_SETTINGS + CINE_OTHERS], are_kept;

/* Where is setting number i kept? First those of enum cine_setting, then CINE_OTHER_... */
static int *setting_at(int i) { return i < CINE_SETTINGS ? cine_page_setting_find(i) : cine_page_extra_setting_find(i - CINE_SETTINGS); }

/* Keeps all settings of the page Cine before a row changes some. From now on the settings file gets the kept values, so nothing of the test is
 * saved. A second call changes nothing. */
void cine_selftest_settings_keep(void)
{
    for (int i = 0; i < COUNT(kept) && !are_kept; i++)
    {
        kept[i] = *setting_at(i);
        cine_page_config_redirect(setting_at(i), kept + i);
    }
    are_kept = 1;
}

/* Puts the user's settings back, if they were kept, and wants no quick row and no entry in Canon's menu any more. */
void cine_selftest_settings_restore(void)
{
    cine_menu_want(0, 0);
    for (int i = 0; i < COUNT(kept) && are_kept; i++)
    {
        *setting_at(i) = kept[i];
        cine_page_config_redirect(kept + i, setting_at(i));
    }
    are_kept = 0;
}

/* A sum over all of them: the same before and after */
uint32_t cine_selftest_settings_sum(void)
{
    uint32_t sum = 0;
    for (int i = 0; i < COUNT(kept); i++)
        sum = sum * 31 + *setting_at(i);
    return sum;
}

/* ---- Canon's pages of displays ---- */

static struct page { uint32_t page; int kept; } live_pages[2], still_page;      /* the live view has one for each display */

/* Notes which of Canon's INFO pages the user has, in playback or on this display, before the test presses INFO. Only the first call counts. */
void cine_selftest_page_keep(void)
{
    const int still = cine_selftest_is_playback();
    struct page *const p = still ? &still_page : &live_pages[cine_canon.read(CINE_DISPLAY) & 1u];
    if (!p->kept)
        p->page = cine_canon.read(still ? CINE_PLAYBACK_PAGE : CANON_INFO_PAGE);
    p->kept = 1;
}

/* Presses INFO until the user's page is there again. Returns 1: all pages that were noted are back. 0: one is still missing, for example that of
 * the other display. */
int cine_selftest_page_restore(void)
{
    const int still = cine_selftest_is_playback();
    struct page *const p = still ? &still_page : &live_pages[cine_canon.read(CINE_DISPLAY) & 1u];
    const uint32_t address = still ? CINE_PLAYBACK_PAGE : CANON_INFO_PAGE;
    for (int i = 0; i < 8 && p->kept && (still ? cine_selftest_is_playback() : cine_selftest_live_view_is_free()) && cine_canon.read(address) != p->page; i++)
    {
        cine_testkit_button_press(CINE_KEY_INFO, 100);
        msleep(500);
    }
    if (p->kept && (still ? cine_selftest_is_playback() : cine_selftest_live_view_is_free()) && cine_canon.read(address) == p->page)
        p->kept = 0;
    return !live_pages[0].kept && !live_pages[1].kept && !still_page.kept;
}

/* At the end. The page of playback can only be changed there; for the other display somebody has to look into the viewfinder, or away from it */
int cine_selftest_all_pages_restore(void)
{
    for (int i = 0; i < 20 && !cine_selftest_page_restore(); i++)
    {
        if (still_page.kept && cine_selftest_live_view_is_free())
        {
            cine_testkit_button_press(CINE_KEY_PLAY, 100);
            for (int n = 0; n < 40 && !cine_selftest_is_playback(); n++)
                msleep(100);
            msleep(1000);
            cine_selftest_page_restore();
            if (cine_selftest_is_playback())
                cine_testkit_button_press(CINE_KEY_PLAY, 100);
            for (int n = 0; n < 60 && !cine_selftest_live_view_is_free(); n++)
                msleep(100);
        }
        msleep(500);
    }
    if (cine_selftest_page_restore())
        return 1;
    cine_testkit_log_write("  the page of INFO is another one than before: %d, %d\n", cine_canon.read(CANON_INFO_PAGE), cine_canon.read(CINE_PLAYBACK_PAGE));
    live_pages[0].kept = live_pages[1].kept = still_page.kept = 0;
    return 0;
}

/* ---- the way back: after a row that was not good, and at the end ---- */

/* The way back after a row that was not good, and at the end: all tools off, the settings back, the clip ended, playback and Canon's menu closed.
 * Then it waits until the live picture is there without a diagram, about ten seconds at most. */
void cine_selftest_all_restore(void)
{
    kept_open = 0;
    cine_selftest_clip_hint_set(0);
    cine_selftest.until = 0;
    cine_testkit_set_button_define(CINE_SET_USUAL);
    cine_selftest_tools_choose(0, 0, 0);
    cine_quick_row_state.closing = 1;
    cine_selftest_settings_restore();
    cine_selftest_clip_stop();
    for (int i = 0; i < 3 && (cine_selftest_is_playback() || cine_selftest_is_canon_menu()); i++)
    {
        for (int n = 0; n < 20 && lv_stop_pending(); n++)      /* a stop of the live view shows Canon's menu too, and ends by itself */
            msleep(100);
        if (cine_selftest_is_playback() || cine_selftest_is_canon_menu())
            cine_testkit_button_press(cine_selftest_is_playback() ? CINE_KEY_PLAY : CINE_KEY_MENU, 100);
        for (int n = 0; n < 40 && !cine_selftest_live_view_is_free(); n++)
            msleep(100);
    }
    for (int n = 0; n < 100 && !(cine_selftest_live_view_is_free() && cine_selftest_diagram_is_gone() && cine_selftest_no_stop_is_pending()); n++)
        msleep(100);
}

/* ---- the rows for both ---- */

/* Row "Conditions": movie mode, no clip, the log can be written, the memory of the maps is free, and the live picture is there. When not, the row
 * says what is missing. */
void cine_selftest_row_conditions(int unused)
{
    const char *const why = cine_testkit_check_ready();
    const uint32_t memory = cine_memory_why_not();
    struct dryos_sysmem_info info;
    sysmem_get_info(&info);
    cine_testkit_log_write("  display %d, battery %d%s, room for clips %d MB, stack left %d, %d, memory left %d KB\n", cine_canon.read(CINE_DISPLAY),
        GetBatteryLevel(), "%",
        cine_selftest_free_space_mb(), cine_waveform_stack_left(), cine_testkit_stack_left(), info.free / 1024);
    if (why)
        cine_selftest_not_checked("%s", why);
    else if (memory)
        cine_selftest_not_checked("%s", cine_reason_text(memory));
    else if (!cine_selftest_wait_until(cine_selftest_live_view_is_free, 15000, "Waiting for the live view"))
        cine_selftest_not_checked("%s", reason_from_outside() ? reason_from_outside() : "The live view is not free.");
}

/* The unit opens without an address: it counts nothing and writes nothing. And it closes with the live view */
void cine_selftest_row_open_close(int unused)
{
    static const char text[] = "The unit alone";
    cine_selftest_tools_choose(0, 0, 0);
    if (cine_unit_is_open() && !cine_selftest_live_view_reopen())
        return;
    opening_before = cine_opening.answered;
    cine_waveform_want(CINE_WANT_ONLY_OPEN, CINE_SELFTEST_LINE, 0);
    if (!cine_selftest_wait_until(opening_is_answered, COMES_MS, "Canon's menu opens for a moment"))
    {
        log_state();
        if (reason_from_outside())
            cine_selftest_not_checked("%s", reason_from_outside());
        else
            cine_selftest_bad("No answer in time.");
        return;
    }
    log_state();
    if (cine_opening.answered != cine_opening.given)
    {
        if (cine_selftest_outside_reason(cine_opening.why))
            cine_selftest_not_checked("%s", cine_selftest_outside_reason(cine_opening.why));
        else
            cine_selftest_bad("%s", cine_reason_text(cine_opening.why));
        return;
    }
    if (!cine_selftest_wait_until(unit_is_ready, 5000, text))
    {
        cine_selftest_bad("The unit was not left alone.");
        return;
    }
    const uint32_t done = cine_waveform_state.done, pictures = cine_waveform_state.pictures;
    cine_selftest_pause(1500, text);
    if (cine_waveform_state.done != done)
        cine_selftest_bad("The unit counted without being asked.");
    cine_testkit_log_write("  %d live pictures in 1.5 s\n", cine_waveform_state.pictures - pictures);
    cine_selftest_tools_choose(0, 0, 0);
    if (cine_selftest_live_view_reopen() && !cine_selftest_wait_until(unit_is_closed, 5000, text))
        cine_selftest_bad("The unit does not close.");
}

#define DIAGRAM(type, size, gain, left) (CINE_CHOICE_MAKE(type, size, gain, left) | CINE_SCALE)
/* place: for Select Line */
struct diagram { const char *name; uint32_t choice, place; };
static const struct diagram diagrams[][8] =
{
    { { "Waveform",                 CINE_SELFTEST_LINE, 0 } },
    { { "Vectorscope",              DIAGRAM(CINE_VECTOR, 0, 0, 0), 0 } },
    {
        { "Line, right",            CINE_SELFTEST_LINE, 0 },
        { "Line, left, 2x, gain",   DIAGRAM(CINE_LINE, 1, 1, 1), 0 },
        { "RGB, right, 2x",         DIAGRAM(CINE_RGB, 1, 0, 0), 0 },
        { "RGB, left, gain",        DIAGRAM(CINE_RGB, 0, 1, 1), 0 },
        { "YPbPr, right, 2x, gain", DIAGRAM(CINE_YPBPR, 1, 1, 0), 0 },
        { "YPbPr, left",            DIAGRAM(CINE_YPBPR, 0, 0, 1), 0 },
        { "Vectorscope, right",     DIAGRAM(CINE_VECTOR, 0, 0, 0), 0 },
        { "Vectorscope, left, 2x",  DIAGRAM(CINE_VECTOR, 0, 1, 1), 0 },
    },
    {
        { "Line+Spot",              DIAGRAM(CINE_LINE, 1, 0, 0) | CINE_SPOT, 0 },
        { "Select Line",            DIAGRAM(CINE_SELECT, 1, 0, 0), 10000 },
        { "Select Line, moved",     DIAGRAM(CINE_SELECT, 1, 0, 0), 50000 },
        { "Gain 2x from 50%",       DIAGRAM(CINE_LINE, 1, 1, 0) | CINE_Y(4), 0 },
        { "Gain 4x from 75%",       DIAGRAM(CINE_LINE, 1, 2, 0) | CINE_Y(6), 0 },
        { "Opacity 20%",            DIAGRAM(CINE_LINE, 1, 0, 0) | CINE_OPACITY(5), 0 },
        { "Vectorscope, spot",      DIAGRAM(CINE_VECTOR, 0, 0, 0) | CINE_SPOT | CINE_CIRCLE, 0 },
    },
    {
        { "Line, full",             DIAGRAM(CINE_LINE, CINE_SIZE_FULL, 0, 0), 0 },
        { "RGB, full",              DIAGRAM(CINE_RGB, CINE_SIZE_FULL, 0, 0), 0 },
        { "Vectorscope, full",      DIAGRAM(CINE_VECTOR, CINE_SIZE_FULL, 1, 0), 0 },
        { "Vectorscope, 2x size",   DIAGRAM(CINE_VECTOR, 1, 0, 0), 0 },
        { "Attack, strong",         DIAGRAM(CINE_LINE, 1, 0, 0) | CINE_ATTACK(2), 0 },
        { "Persistence, long",      DIAGRAM(CINE_LINE, 1, 0, 0) | CINE_FADE(2), 0 },
        { "Both, RGB",              DIAGRAM(CINE_RGB, 1, 0, 0) | CINE_ATTACK(1) | CINE_FADE(1), 0 },
        { "Lines, cd/m2",           DIAGRAM(CINE_LINE, 1, 0, 0) | CINE_LIGHT | CINE_ZEBRA | CINE_CLIPPING, 0 },
    },
};

static uint32_t place_now;

/* Does the unit count the line that was chosen for Select Line? */
static int right_line_is_counted(void) { return cine_waveform_state.plan.line == cine_plan_line(place_now, cine_waveform_state.height); }

/* Is there a mark of Select Line or Spot for the picture? */
static int mark_is_there(void) { return cine_markers.mark; }

/* One fault does not stop the others */
void cine_selftest_row_diagrams(int set)
{
    for (int i = 0; i < COUNT(diagrams[set]) && diagrams[set][i].name && !cine_selftest.ended; i++)
    {
        const struct diagram *const d = &diagrams[set][i];
        const int select = CINE_CHOICE_TYPE(d->choice) == CINE_SELECT;
        cine_selected_line = place_now = d->place;
        cine_selftest_tools_choose(d->choice, 0, 0);
        if (!cine_selftest_tools_watch(COUNT(diagrams[set]) > 1 && diagrams[set][1].name ? 1500 : 3000, d->name))
            continue;
        if (select && !cine_selftest_wait_until(right_line_is_counted, 3000, d->name))
            cine_selftest_bad("%s: it counts line %d.", d->name, cine_waveform_state.plan.line);
        if ((select || (d->choice & CINE_SPOT)) && !cine_selftest_wait_until(mark_is_there, 3000, d->name))
            cine_selftest_bad("%s: no orange mark in the picture.", d->name);
    }
}

/* Drawn by the processor. both: with the three colors and the CIE diagram */
void cine_selftest_row_drawn(int both)
{
    static const struct diagram kinds[] = { { "Histogram", DIAGRAM(CINE_HISTOGRAM, 0, 0, 0), 0 }, { "Histogram, RGB", DIAGRAM(CINE_HISTOGRAM_RGB, 0, 0, 0), 0 },
        { "CIE diagram", DIAGRAM(CINE_CIE, 0, 0, 0), 0 } };
    for (int i = 0; i < (both ? COUNT(kinds) : 1) && !cine_selftest.ended; i++)
    {
        cine_selftest_tools_choose(kinds[i].choice, 0, 0);
        cine_selftest_tools_watch(3000, kinds[i].name);
    }
}

/* Row "False color": all colors come, and go again. levels: how many choices of the row Levels are tried, 1 to 4. */
void cine_selftest_row_colors(int levels)
{
    static const char *const names[] = { "Levels Auto", "Levels Standard", "Levels Canon Log 3", "Levels HDR PQ" };
    cine_selftest_tools_choose(0, 1, 0);
    for (int i = 0; i < levels; i++)
    {
        cine_false_color_want(3, i);
        cine_selftest_pause(300, names[i]);
        if (!cine_selftest_tools_watch(levels > 1 ? 1500 : 3000, names[i]))
            return;
        cine_testkit_log_write("  %s: %x in use, to %d, 18%s from %d\n", names[i], cine_false_color.on[cine_canon.read(CINE_DISPLAY) & 1],
            cine_false_color.now[0].to, "%", cine_false_color.now[CINE_GREEN].from);
    }
    cine_selftest_tools_choose(0, 0, 0);
    if (!cine_selftest_wait_until(cine_selftest_colors_are_gone, 5000, "False color goes"))
        cine_selftest_bad("The colors do not go away.");
}

/* Has Canon drawn our list since it was made? */
static int markers_are_drawn(void) { return cine_markers.drawn != cine_markers.drawn_before; }

/* Row "Markers": each set comes, Canon draws it, and it goes again. sets: how many, 1 to 3. */
void cine_selftest_row_markers(int sets)
{
    static const char *const names[] = { "Center, lines, grid", "Mask 75%, safe area", "Frames" };
    for (int i = 0; i < sets; i++)
    {
        cine_selftest_tools_choose(0, 0, i + 1);
        if (!cine_selftest_tools_watch(sets > 1 ? 2000 : 3000, names[i]))
            return;
        const int new_ones = cine_selftest_wait_until(markers_are_drawn, 6000, names[i]);
        cine_testkit_log_write("  %s: %d lines and areas, drawn %d times, shades %d\n", names[i], cine_markers.boxes,
            cine_markers.drawn - cine_markers.drawn_before,
            cine_markers.masks);
        if (!new_ones)
            cine_selftest_bad("%s: Canon does not draw them.", names[i]);
    }
    cine_selftest_tools_choose(0, 0, 0);
    if (!cine_selftest_wait_until(cine_selftest_markers_are_gone, 5000, "The markers go"))
        cine_selftest_bad("The markers do not go away.");
}

/* Canon closes the unit with the live view, and the diagram comes back without a word of ours */
void cine_selftest_row_stops(int times)
{
    if (!cine_selftest_row_begin())
        return;
    uint32_t maps = 0, pictures = 0;
    for (int i = 0; i < times; i++)
    {
        char text[40];
        snprintf(text, sizeof(text), "Live view %d of %d", i + 1, times);
        if (!cine_selftest_live_view_reopen() || !cine_selftest_tools_watch(i + 1 < times ? 400 : 2000, text))
            return;
        maps += cine_selftest.maps + 1;     /* one can be on its way when the watch ends */
        pictures += cine_selftest.pictures;
    }
    if (maps * 10 < pictures * 9)
        cine_selftest_bad("After the stops only %d maps for %d live pictures.", maps, pictures);
}

/* Diagram, false color and markers in a clip, and after it */
void cine_selftest_row_clip(int how)
{
    static const struct { uint32_t choice; int markers; } changes[] =
        { { DIAGRAM(CINE_RGB, 1, 0, 0), 1 }, { DIAGRAM(CINE_VECTOR, 0, 0, 1), 3 }, { DIAGRAM(CINE_LINE, CINE_SIZE_FULL, 0, 0), 2 } };
    const int ms = 1000 * (how & CINE_CLIP_SECONDS), late = how & CINE_CLIP_LATE;
    if (!cine_selftest_row_begin())
        return;
    cine_selftest_unit_keep_open(1);
    cine_selftest_tools_choose(CINE_SELFTEST_LINE, 1, 2);
    if (!cine_selftest_tools_watch(1000, "Before the clip"))
        return;
    if (late)
    {
        cine_selftest_tools_choose(0, 0, 0);
        cine_selftest_pause(1000, "Before the clip");
    }
    if (!cine_selftest_clip_start())
        return;
    cine_selftest_pause(2000, "");                 /* Canon may open its live view anew */
    cine_selftest.until = cine_selftest_clip_clock(ms);
    if (late)
        cine_selftest_tools_choose(CINE_SELFTEST_LINE, 1, 2);
    int good = cine_selftest_tools_watch(how & CINE_CLIP_CHANGES ? 3000 : ms, "In the clip");
    for (int i = 0; i < COUNT(changes) && good && (how & CINE_CLIP_CHANGES); i++)
    {
        cine_selftest_tools_choose(changes[i].choice, 1, changes[i].markers);
        good = cine_selftest_tools_watch(i + 1 < COUNT(changes) ? ms / 4 : ms, "In the clip, another one");
    }
    cine_selftest.until = 0;
    const int over = cine_selftest_clip_end_check();
    if (!cine_selftest_clip_stop() || over || !good)
        return;
    cine_selftest_tools_watch(2000, "After the clip");
}

static const struct cine_selftest_row short_rows[] =
{
    { "Conditions",             cine_selftest_row_conditions,   0, 2 },
    { "Unit opens and closes",  cine_selftest_row_open_close,   0, 12 },
    { "Waveform",               cine_selftest_row_diagrams,     0, 6 },
    { "Vectorscope",            cine_selftest_row_diagrams,     1, 4 },
    { "Histogram",              cine_selftest_row_drawn,        0, 5 },
    { "False color",            cine_selftest_row_colors,       1, 6 },
    { "Markers",                cine_selftest_row_markers,      1, 5 },
    { "Live view off and on",   cine_selftest_row_stops,        1, 9 },
    { "Clip, 10 seconds",       cine_selftest_row_clip,         10, 25 },
};

/* What the row "Cine self-test" of the page Debug starts. The task of the tests runs it. */
static void short_test(void)
{
    cine_selftest_run("Cine self-test", "ML/LOGS/CINETEST.TXT", "Diagrams, false color, markers, one clip. Any button stops it.", short_rows,
        COUNT(short_rows));
}

/* The same for the row "Cine self-test, long". */
static void long_test(void)
{
    cine_selftest_run("Cine self-test, long", "ML/LOGS/CINELONG.TXT", "All diagrams, buttons, menus, playback, clips up to 12 minutes.",
        cine_selftest_long_rows, cine_selftest_long_count);
}

/* Shows behind the row how long the test takes. */
static MENU_UPDATE_FUNC(short_update) { MENU_SET_VALUE("%d minutes", cine_selftest_minutes(short_rows, COUNT(short_rows))); }

/* The same for the long one. */
static MENU_UPDATE_FUNC(long_update)  { MENU_SET_VALUE("%d minutes", cine_selftest_minutes(cine_selftest_long_rows, cine_selftest_long_count)); }

static struct menu_entry cine_selftest_menu[] =
{
    {
        .name   = "Cine self-test",
        .priv   = short_test,
        .select = cine_testkit_request,
        .update = short_update,
        .help   = "By itself: the most important tools of the page Cine, one clip. Movie mode.",
        .help2  = "ML/LOGS/CINETEST.TXT, and with Debug logs DEBUG.LOG",
    },
    {
        .name   = "Cine self-test, long",
        .priv   = long_test,
        .select = cine_testkit_request,
        .update = long_update,
        .help   = "By itself: all of the page Cine and clips up to 12 minutes. Movie mode.",
        .help2  = "ML/LOGS/CINELONG.TXT, and with Debug logs DEBUG.LOG",
    },
};

/* Adds both rows to the page Debug. cine_init() calls this. */
void cine_selftest_menu_add(void)
{
    menu_add("Debug", cine_selftest_menu, COUNT(cine_selftest_menu));
}
