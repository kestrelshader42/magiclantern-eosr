/* Runs in the camera: page Debug, "Cine self-test, long". The rows that only this one has (cine_selftest.h): Canon's own pages and buttons, the quick row,
 * playback, and long clips.
 *
 * A finger is simulated: the test hands the quick row the events that Canon's program would have for it. What only a real finger or eye can show is not
 * part of it: whether the display feels the touch, and the picture in the viewfinder. */
#include "dryos.h"
#include "menu.h"
#include "property.h"
#include "lens.h"
#include "tasks.h"
#include "cine_ml.h"
#include "cine_waveform.h"
#include "cine_markers.h"
#include "cine_menu.h"
#include "cine_menu_hooks.h"
#include "cine_menu_settings.h"
#include "cine_panel.h"
#include "cine_quick.h"
#include "cine_testkit.h"
#include "cine_selftest.h"

#define DIAGRAM(type, size, gain, left) (CINE_CHOICE_MAKE(type, size, gain, left) | CINE_SCALE)

/* ---- Canon's pages ---- */

/* The diagram goes with the live view and comes back by itself */
static void row_canons_pages(int unused)
{
    static const struct { int key; const char *name; int (*there)(void); } pages[] =
        { { CINE_KEY_PLAY, "PLAY", cine_selftest_is_playback }, { CINE_KEY_MENU, "MENU", cine_selftest_is_canon_menu } };
    if (!cine_selftest_row_begin())
        return;
    for (int i = 0; i < COUNT(pages); i++)
    {
        if (!cine_selftest_button_press(pages[i].key, pages[i].name, pages[i].there, 4000))
            return;
        if (!cine_selftest_wait_until(cine_selftest_diagram_is_gone, 3000, ""))
            cine_selftest_bad("%s: the diagram stays.", pages[i].name);
        cine_selftest_pause(1500, "");
        if (!cine_selftest_button_press(pages[i].key, pages[i].name, cine_selftest_live_view_is_free, 6000) || !cine_selftest_tools_watch(1000,
                "Back in the live view"))
            return;
    }
}

static uint32_t page_before;

/* Has INFO brought another of Canon's pages since press_info() pressed it? */
static int info_page_has_changed(void)       { return cine_canon.read(CANON_INFO_PAGE) != page_before; }

/* The next page of displays. 0: not checked */
static int press_info(void)
{
    cine_selftest_page_keep();
    page_before = cine_canon.read(CANON_INFO_PAGE);
    return cine_selftest_button_press(CINE_KEY_INFO, "INFO", info_page_has_changed, 1500);
}

/* Is Canon's own histogram on the display? */
static int canon_histogram_is_shown(void)       { return cine_canon_histogram_state_read() == CINE_HISTOGRAM_SHOWN; }

/* Has our diagram sent Canon's own histogram away? */
static int canon_histogram_is_hidden(void)        { return cine_canon_histogram_state_read() == CINE_HISTOGRAM_HIDDEN; }

/* Is it known whether the diagram comes: it is there, or the live view is not free any more? */
static int diagram_is_settled(void) { return cine_selftest_all_is_there() || !cine_selftest_live_view_is_free(); }

static const char over_text[] = "Canon's histogram and the diagram";

#define PAGE_SIZES 3
enum { SIZE_BAD, SIZE_GOOD, SIZE_COVERED };

/* One size of the diagram. canons: Canon's histogram belongs to this page */
static int check_size(int page, int i, int canons)
{
    /* The normal size never touches it, the full screen always covers it, and 2x only the large one of Canon's two */
    enum { NEVER, SOME, ALWAYS };
    static const struct { uint32_t choice; int over; } sizes[PAGE_SIZES] =
        { { CINE_SELFTEST_LINE, NEVER }, { DIAGRAM(CINE_LINE, 1, 0, 0), SOME }, { DIAGRAM(CINE_LINE, CINE_SIZE_FULL, 0, 0), ALWAYS } };
    cine_selftest_tools_choose(sizes[i].choice, 0, 0);
    if (!cine_selftest_wait_until(diagram_is_settled, 15000, over_text))
        return cine_selftest_bad("Page %d: no diagram.", page);
    if (!cine_selftest_all_is_there())
    {
        cine_testkit_log_write("  page %d: Canon covers the picture\n", page);
        return SIZE_COVERED;
    }
    cine_selftest_pause(1000, over_text);
    const int over = sizes[i].over == SOME ? (int)cine_canon_histogram_is_covered(sizes[i].choice) : sizes[i].over == ALWAYS;
    const int good = !canons || cine_selftest_wait_until(over ? canon_histogram_is_hidden : canon_histogram_is_shown, 3000, over_text);
    cine_testkit_log_write("  page %d, size %d: Canon's histogram %s, diagram over it %d, now %s\n", page, i, canons ? "belongs to it" : "is not on it", over,
        canon_histogram_is_shown() ? "there" : cine_canon_histogram.away ? "away" : "not there");
    if (!good && !cine_selftest.ended)
        return cine_selftest_bad(over ? "Page %d: Canon's histogram stays." : "Page %d: Canon's histogram goes.", page);
    return SIZE_GOOD;
}

/* Canon's histogram goes when our diagram lies over it, only then, and comes back after it. 0: bad, 1: the page does not have it, 2: it has */
static int check_page(void)
{
    const int page = cine_canon.read(CANON_INFO_PAGE);
    cine_selftest_tools_choose(0, 0, 0);
    if (!cine_selftest_wait_until(cine_selftest_diagram_is_gone, 3000, over_text))
        return cine_selftest_bad("Page %d: the diagram stays.", page);
    const int canons = cine_selftest_wait_until(canon_histogram_is_shown, 2500, over_text);
    for (int i = 0; i < PAGE_SIZES && !cine_selftest.ended; i++)
    {
        const int size = check_size(page, i, canons);
        if (size != SIZE_GOOD)
            return size == SIZE_COVERED;
    }
    cine_selftest_tools_choose(0, 0, 0);
    if (canons && !cine_selftest_wait_until(canon_histogram_is_shown, 6000, over_text))
        return cine_selftest_bad("Page %d: Canon's histogram is not back.", page);
    return 1 + canons;
}

/* Row "INFO, Canon's histogram": goes through all of Canon's INFO pages and looks on each whether Smart Hide does the right thing. Without a page
 * that has Canon's histogram the row is "not checked". */
static void row_info(int unused)
{
    if (!cine_selftest_row_begin())
        return;
    const uint32_t first = cine_canon.read(CANON_INFO_PAGE);
    int seen = 0, pages = 0;
    do
    {
        const int page = check_page();
        seen += page == 2;
        pages++;
    }
    while (cine_selftest.verdict == CINE_ROW_GOOD && !cine_selftest.ended && press_info() && cine_canon.read(CANON_INFO_PAGE) != first && pages < 8);
    cine_testkit_log_write("  %d pages, %d with Canon's histogram\n", pages, seen);
    cine_selftest_page_restore();
    if (!seen && cine_selftest.verdict == CINE_ROW_GOOD)
        cine_selftest_not_checked("No page of INFO has Canon's histogram.");
}

#ifdef CONFIG_CINE_MENU

/* Is our entry in Canon's menu, and the live view free again? */
static int entry_is_ready(void)        { return cine_menu_is_hooked() && !lv_stop_pending() && cine_selftest_live_view_is_free(); }

/* Is a page of the Canon-style menu open? */
static int canon_style_page_is_open(void)          { return cine_video_page_is_open(); }

/* Are all of its pages closed? */
static int canon_style_page_is_closed(void)        { return !cine_video_page_is_open(); }

/* As the button Menu of the quick row does it: Canon's menu by its own button, then our page in it */
static void row_menu(int unused)
{
    static const char text[] = "The Canon-style menu";
    if (!cine_selftest_row_begin())
        return;
    cine_selftest_settings_keep();
    *cine_page_extra_setting_find(CINE_OTHER_ENTRY) = 1;
    cine_menu_want(1, 1);
    if (!cine_selftest_wait_until(entry_is_ready, 20000, text))
    {
        cine_selftest_bad("No entry in Canon's menu. %s", cine_reason_text(cine_menu_status()));
        return;
    }
    cine_selftest_pause(500, text);
    cine_testkit_own_key_expect(CINE_KEY_MENU);
    cine_quick_menu_open();
    const int opened = cine_selftest_wait_until(canon_style_page_is_open, 8000, text), in_menu = cine_selftest_is_canon_menu();
    if (opened)
    {
        cine_selftest_pause(2000, text);
        if (!cine_video_page_is_open())
            cine_selftest_bad("The page did not stay open.");
        else if (cine_selftest_button_press(CINE_KEY_MENU, "MENU", canon_style_page_is_closed, 3000))
            cine_selftest_pause(500, text);
    }
    else
    {
        cine_quick_menu_state.wanted = 0;            /* it does not open any more, */
        for (int i = 0; i < 150 && cine_quick_menu_is_busy(); i++)     /* and the button is let go before its row is switched off */
            msleep(20);
        if (in_menu)
            cine_selftest_bad("The page did not open.");
        else
            cine_selftest_not_checked("Canon's menu did not open.");
    }
    if (cine_selftest_is_canon_menu())
        cine_selftest_button_press(CINE_KEY_MENU, "MENU", cine_selftest_live_view_is_free, 4000);
    cine_selftest_settings_restore();
    if (cine_selftest.verdict == CINE_ROW_GOOD)
        cine_selftest_tools_watch(1000, "Back in the live view");
}
#endif

/* ---- the quick row, by a finger and by a button that is held ---- */

/* In 720 x 480 steps. 1: it is ours, Canon would not get it */
enum { FINGER_DOWN = 0xBF, FINGER_UP, FINGER_MOVES };

/* Hands the quick row the event of a finger, as Canon has it for a real one. code: FINGER_DOWN, FINGER_MOVES or FINGER_UP. x, y: where. */
static int send_finger(uint32_t code, uint32_t x, uint32_t y)
{
    static uint32_t record[5], outer[3], slot[4];
    record[0] = code - FINGER_DOWN;
    record[2] = 1;
    record[4] = (x * CANON_TOUCH_WIDTH + 360) / 720 | (y * CANON_TOUCH_HEIGHT + 240) / 480 << 16;
    outer[1] = (uint32_t)(uintptr_t)record;
    slot[1] = code;
    slot[2] = (uint32_t)(uintptr_t)outer;
    slot[3] = sizeof(outer);
    /* Canon's task for buttons calls the same function for a real finger: not in the middle of this one */
    const uint32_t before = cli();
    const int ours = cine_quick_touch_claim(slot);
    sei(before);
    return ours;
}

/* On the screen is what the state says: a tap on what stood there before would hit another button */
static int row_is_settled(void)        { return cine_quick_row_state.live.dialog && cine_quick_row_state.live.posted == cine_quick_row_state.live.served; }

/* Is the quick row, or its symbol, on the display as the state says, and not the panel? */
static int row_is_drawn(void)          { return row_is_settled() && !(cine_quick_row_state.live.drawn[1] & CINE_PANEL_WORD)
    && (cine_quick_row_state.live.drawn[1] & LOOK_ROW) == cine_quick_row_state.row; }

/* Is the row closed, and its symbol there for a finger? */
static int symbol_is_there(void)   { return row_is_drawn() && cine_quick_row_state.row == QUICK_CLOSED && cine_quick_touch_state.box[QUICK_AT_SYMBOL]; }

/* Is a row open, and its buttons there for a finger? */
static int open_row_is_there(void)      { return row_is_drawn() && cine_quick_row_state.row != QUICK_CLOSED && cine_quick_touch_state.box[QUICK_AT_ROW]; }

/* Is no dialog of the quick row left? */
static int nothing_is_there(void)  { return !cine_quick_row_state.live.dialog; }

/* Has the button Vector switched the vectorscope on? */
static int vectorscope_is_chosen(void)      { return *cine_page_setting_find(CINE_SET_SCOPE_REAR)
    && *cine_page_setting_find(CINE_SET_SCOPE_KIND) == CINE_KIND_VECTOR; }

/* Has the button Wave switched the waveform on? */
static int waveform_is_chosen(void)        { return *cine_page_setting_find(CINE_SET_SCOPE_REAR)
    && *cine_page_setting_find(CINE_SET_SCOPE_KIND) == CINE_KIND_WAVEFORM; }

/* Does the button Place say Free, and can a finger take hold of the diagram? */
static int diagram_is_free(void)        { return cine_quick_row_state.free && cine_quick_touch_state.box[QUICK_AT_DIAGRAM]; }

/* Does the waveform stand somewhere else than at its usual place? */
static int diagram_has_moved(void)     { return cine_waveform_state.shown && cine_waveform_state.plan.layer[CINE_LAYER_X] != cine_waveform_state.plan.home[0]; }

/* Does it stand at its usual place? */
static int diagram_is_at_home(void)        { return cine_waveform_state.shown
    && cine_waveform_state.plan.layer[CINE_LAYER_X] == cine_waveform_state.plan.home[0]; }

/* Taps on this place: a finger down, and up again after a moment. text: for the display. */
static void tap_at(uint32_t x, uint32_t y, const char *text)
{
    cine_selftest_pause(300, text);
    send_finger(FINGER_DOWN, x, y);
    cine_selftest_pause(80, text);
    send_finger(FINGER_UP, x, y);
}

/* Taps in the middle of a field. box: a QUICK_BOX. */
static void tap_box(uint32_t box, const char *text)
{
    tap_at(4 * (box & 255) + 2 * (box >> 16 & 255), 4 * (box >> 8 & 255) + 2 * (box >> 24), text);
}

#define TAPS 3      /* a tap that comes while the row is drawn anew goes nowhere: for a finger too */

/* Opens the quick row by a tap on its symbol. Returns 0: it does not open, and the row of the test is "bad". */
static int tap_symbol(const char *text)
{
    for (int i = 0; i < TAPS && !cine_selftest.ended; i++)
    {
        if (cine_selftest_wait_until(symbol_is_there, 2000, text))
            tap_box(cine_quick_touch_state.box[QUICK_AT_SYMBOL], text);
        if (cine_selftest_wait_until(open_row_is_there, 2000, text))
            return 1;
    }
    return cine_selftest_bad("The quick row does not open.");
}

/* The open row stands at the right end of its line, the places from the eighth on in a second line above */
static void tap_in_row(uint32_t button, const char *text)
{
    const uint32_t look = cine_quick_row_state.live.drawn[1], places = cine_quick_row_places_count(look), lower = MIN(places, QUICK_LINE_PLACES);
    for (uint32_t i = 0; i < places; i++)
        if (cine_quick_row_button_at(look, i) == button)
        {
            tap_at(QUICK_RIGHT - QUICK_WIDTH * ((i < lower ? lower : places) - i) + QUICK_WIDTH / 2 - 4,
                (i < lower ? QUICK_TOP : QUICK_UPPER_TOP) + QUICK_HEIGHT / 2, text);
            return;
        }
}

/* Taps on a button of the open row until it has worked, three times at most. button: enum quick_button. good: 1 when it has worked. Returns 0: it
 * does nothing, and the row of the test is "bad". */
static int tap_button(uint32_t button, int (*good)(void), const char *text)
{
    for (int tries = 0; tries < TAPS && !good(); tries++)
    {
        if (!cine_selftest_wait_until(open_row_is_there, 2000, text))
            continue;
        tap_in_row(button, text);
        cine_selftest_wait_until(good, 2000, text);
    }
    return good() || cine_selftest_bad("%s does nothing, row %d.", text, cine_quick_row_state.row);
}

/* The settings that the rows of the quick row begin with, and the symbol. The first page of INFO without anything belongs to Magic Lantern */
static int begin_quick_row(const char *text)
{
    cine_selftest_settings_keep();      /* first: end_quick_row() changes some in any case */
    if (!cine_selftest_row_begin())
        return 0;
    if (cine_canon.read(CINE_DISPLAY))
        return cine_selftest_not_checked("Only on the rear screen. Is something at the viewfinder?");
    *cine_page_setting_find(CINE_SET_QUICK_BAR) = *cine_page_setting_find(CINE_SET_SCOPE_REAR) = 1;
    *cine_page_setting_find(CINE_SET_SCOPE_KIND) = CINE_KIND_WAVEFORM;
    *cine_page_setting_find(CINE_SET_WAVEFORM_SIZE) = *cine_page_setting_find(CINE_SET_WAVEFORM_SIDE) = 0;
    *cine_page_extra_setting_find(CINE_OTHER_PLACE_WAVEFORM) = *cine_page_extra_setting_find(CINE_OTHER_PLACE_VECTOR) = 0;
    cine_menu_want(0, 1);
    for (int i = 0; i < 4 && !cine_selftest_wait_until(symbol_is_there, 3000, text) && !cine_selftest.ended; i++)
        if (!press_info())
            return 0;
    return symbol_is_there()
        || cine_selftest_bad("The symbol does not appear, reason %d. %s", cine_quick_row_state.live.why, cine_reason_text(cine_menu_status()));
}

/* The end of each row with the quick row: closes it, looks whether it goes away, and puts settings, place and INFO page back. Also when the test ends
 * early. */
static void end_quick_row(void)
{
    cine_testkit_log_write("  quick row: %d dialogs, last answer %d, row %d\n", cine_quick_row_state.live.made, cine_quick_row_state.live.why,
        cine_quick_row_state.row);
    cine_quick_row_state.closing = 1;
    *cine_page_setting_find(CINE_SET_QUICK_BAR) = 0;
    *cine_page_setting_find(CINE_SET_QUICK_BUTTON) = CINE_BUTTON_OFF;
    int gone = 0;
    for (int i = 0; i < 200 && !(gone = nothing_is_there()); i++)      /* while the task still looks after it, also when the test ends */
        msleep(20);
    if (!gone)
        cine_selftest_bad("The quick row does not go away.");
    cine_selftest_settings_restore();
    cine_position[CINE_MOVES_WAVEFORM] = 0;
    cine_selftest_page_restore();
}

/* Moves the diagram with a finger: down in its middle, 25 small steps up and to the left, and up again. */
static void drag_diagram(void)
{
    static const char text[] = "A finger moves the diagram";
    const uint32_t box = cine_quick_touch_state.box[QUICK_AT_DIAGRAM];
    const uint32_t x = 4 * (box & 255) + 2 * (box >> 16 & 255), y = 4 * (box >> 8 & 255) + 2 * (box >> 24);
    send_finger(FINGER_DOWN, x, y);
    int i;
    for (i = 1; i <= 25 && !cine_selftest.ended; i++)
    {
        cine_selftest_pause(40, text);
        send_finger(FINGER_MOVES, x - 8 * i, y - 2 * i);
        cine_position[CINE_MOVES_WAVEFORM] = cine_position_read(0);        /* while a test runs the page does not hand it on */
    }
    send_finger(FINGER_UP, x - 8 * (i - 1), y - 2 * (i - 1));
    cine_selftest_pause(300, text);
    cine_position[CINE_MOVES_WAVEFORM] = cine_position_read(0);
}

/* Does the quick row work with a finger? Opens it, chooses Vector and Wave, frees the diagram, moves it, and puts it back. */
static void check_quick_row(void)
{
    if (!tap_symbol("Quick row") || !tap_button(QUICK_VECT, vectorscope_is_chosen, "The button Vector"))
        return;
    cine_selftest_pause(1000, "The button Vector");
    if (!tap_button(QUICK_WAVE, waveform_is_chosen, "The button Wave") || !tap_button(QUICK_LOCK, diagram_is_free, "The button Place"))
        return;
    for (int i = 0; i < TAPS && !diagram_has_moved() && !cine_selftest.ended; i++)
    {
        if (diagram_is_free())
            drag_diagram();
        cine_selftest_wait_until(diagram_has_moved, 2000, "The diagram stands elsewhere");
    }
    if (!diagram_has_moved())
    {
        cine_selftest_bad("The diagram does not move, place %x.", cine_position_read(0));
        return;
    }
    cine_testkit_log_write("  moved from %d, %d to %d, %d\n", cine_waveform_state.plan.home[0], cine_waveform_state.plan.home[1],
        cine_waveform_state.plan.layer[CINE_LAYER_X],
        cine_waveform_state.plan.layer[CINE_LAYER_Y]);
    if (!cine_selftest_tools_watch(1500, "The diagram stands elsewhere"))
        return;
    cine_position[CINE_MOVES_WAVEFORM] = 0;
    if (!cine_selftest_wait_until(diagram_is_at_home, 3000, "At its usual place again"))
        cine_selftest_bad("The diagram does not come back.");
}

/* Row "Quick row by touch". */
static void row_quick(int unused)
{
    if (begin_quick_row("Quick row"))
        check_quick_row();
    end_quick_row();
}

#define HELD_MS 1300        /* a second is enough */

/* The button SET stands in for the depth-of-field button, which only a finger can press */
static int hold_button_until(int (*good)(void), const char *text)
{
    int arrived = 0;
    for (int i = 0; i < 2 && !good() && !cine_selftest.ended; i++)
    {
        arrived |= cine_testkit_button_press(CINE_KEY_SET, HELD_MS) && cine_testkit_button_has_arrived();
        cine_selftest_wait_until(good, 2500, text);
    }
    return good() || (arrived ? cine_selftest_bad("%s: the held button does nothing.", text) : cine_selftest_not_checked("The button SET does not arrive."));
}

/* Is the quick row closed? */
static int row_is_closed(void)     { return cine_quick_row_state.row == QUICK_CLOSED; }

/* Row "Quick row, held button": a held button opens the row, and held again it closes it. */
static void row_held(int unused)
{
    static const char text[] = "Quick row by the held button";
    if (begin_quick_row(text))
    {
        *cine_page_setting_find(CINE_SET_QUICK_BUTTON) = CINE_BUTTON_SET;
        *cine_page_setting_find(CINE_SET_BUTTON_SWITCHES) = CINE_SWITCHES_BAR;
        cine_selftest_pause(500, text);
        if (hold_button_until(open_row_is_there, text))
        {
            cine_selftest_pause(1000, text);
            hold_button_until(row_is_closed, text);
        }
    }
    end_quick_row();
}

/* ---- the diagrams over the last photo or clip on the card ---- */

static uint32_t still_choice;

/* Is the diagram that was asked for there, over the picture in playback? */
static int still_diagram_is_there(void)    { return cine_playback.shown && cine_playback.wanted == still_choice; }

/* Is it known whether it comes: it is there, or playback was closed? */
static int still_diagram_is_settled(void)  { return still_diagram_is_there() || !cine_selftest_is_playback(); }

/* Is something outside of our tools the reason that there is no diagram in playback? Returns the words for the user, or 0: no. */
static const char *why_no_still_diagram(void)
{
    return !cine_selftest_is_playback() ? "Playback was closed." : !cine_canon.read(CINE_PLAYBACK_PICTURES) ? "No photo or clip on the card."
        : cine_canon.read(CINE_PLAYBACK_ENLARGED) || cine_canon.read(CINE_PLAYBACK_DIALOG) || cine_canon.read(CINE_PLAYBACK_WAITS)
            ? "Canon shows something else in playback."
        : cine_selftest_outside_reason(cine_playback.why);
}

/* Row "Diagrams in playback": goes into playback, shows five kinds of diagrams over the last photo or clip, and comes back to the live view. */
static void row_playback(int unused)
{
    static const struct { int type; const char *name; } kinds[] =
        { { CINE_LINE, "Waveform" }, { CINE_VECTOR, "Vectorscope" }, { CINE_RGB, "RGB" }, { CINE_HISTOGRAM, "Histogram" }, { CINE_CIE, "CIE diagram" } };
    if (!cine_selftest_row_begin() || !cine_selftest_button_press(CINE_KEY_PLAY, "PLAY", cine_selftest_is_playback, 4000))
        return;
    cine_selftest_pause(1500, "");
    for (int i = 0; i < 4 && cine_canon.read(CINE_PLAYBACK_PAGE) == 2 && !cine_selftest.ended; i++)     /* Canon's own histogram is there */
    {
        cine_selftest_page_keep();
        cine_testkit_button_press(CINE_KEY_INFO, 100);
        cine_selftest_pause(400, "");
    }
    for (int i = 0; i < COUNT(kinds) && !cine_selftest.ended; i++)
    {
        still_choice = DIAGRAM(kinds[i].type, 0, 0, 0);
        cine_selftest_tools_choose(still_choice, 0, 0);
        cine_selftest_wait_until(still_diagram_is_settled, 6000, "");
        const int there = still_diagram_is_there();
        const char *const outside = there ? 0 : why_no_still_diagram();
        cine_testkit_log_write("  %s: %s, %s, picture %d x %d, longest tick %d us\n", kinds[i].name, there ? "there" : "not there",
            cine_reason_text(cine_playback.why),
            cine_playback.picture.width, cine_playback.picture.height, cine_playback.longest);
        if (outside)
            cine_selftest_not_checked("%s in playback: %s", kinds[i].name, outside);
        else if (!there)
            cine_selftest_bad("%s does not come in playback: %s", kinds[i].name, cine_reason_text(cine_playback.why));
        if (!cine_selftest_is_playback())
            break;
        cine_selftest_pause(1000, "");
    }
    cine_selftest_page_restore();                 /* also when the test ends */
    cine_selftest_tools_choose(CINE_SELFTEST_LINE, 0, 0);
    if (cine_selftest_is_playback() && !cine_selftest_button_press(CINE_KEY_PLAY, "PLAY", cine_selftest_live_view_is_free, 6000))
        return;
    if (cine_selftest_tools_watch(1000, "Back in the live view") && cine_playback.shown)
        cine_selftest_bad("The diagram of playback stays.");
}

/* ---- clips ---- */

/* When Canon has ended the clip, what came of it is no fault of ours */
static void excuse_ended_clip(void)
{
    if (cine_selftest_clip_is_recording())
        return;
    cine_selftest.verdict = CINE_ROW_GOOD;
    cine_selftest_clip_end_check();
}

/* Is the panel with the settings on the display, and ready for a finger? */
static int panel_is_there(void)    { return row_is_settled() && cine_quick_row_state.row == QUICK_PANEL
    && (cine_quick_row_state.live.drawn[1] & CINE_PANEL_WORD) && cine_quick_touch_state.box[QUICK_AT_PANEL]; }

/* Is the panel closed? */
static int panel_is_gone(void)     { return cine_quick_row_state.row != QUICK_PANEL; }
static uint32_t changes_before;

/* Has the tap changed a setting, and does the panel show the new value? */
static int panel_has_changed(void)  { return panel_is_there() && cine_settings_changes != changes_before
    && cine_quick_row_state.live.drawn[3] == cine_settings_changes; }

/* A finger on the first line that changes a setting */
static int tap_panel_line(void)
{
    const union cine_panel_view v = { .word = cine_quick_row_state.live.drawn[1] };
    const uint32_t box = cine_quick_touch_state.box[QUICK_AT_PANEL];
    for (uint32_t i = 0; i < CINE_PANEL_LINES; i++)
    {
        const struct cine_row *const row = cine_video_panel_row(v.page, v.first + i);
        const uint32_t which = row ? cine_video_panel_setting(row) : CINE_NOTHING;
        if (which == CINE_NOTHING || which == CINE_SET_SCOPE_REAR || cine_setting_allowed_count(which) > 3 || cine_video_panel_reason(row))
            continue;
        const uint32_t before = cine_setting_read(which);
        changes_before = cine_settings_changes;
        for (int n = 0; n < TAPS && panel_is_there() && cine_settings_changes == changes_before; n++)
        {
            tap_at(4 * (box & 255) + CINE_PANEL_WIDTH / 2, 4 * (box >> 8 & 255) + CINE_PANEL_PITCH * (i + 1) + CINE_PANEL_PITCH / 2, "");
            cine_selftest_wait_until(panel_has_changed, 2000, "");
        }
        cine_testkit_log_write("  panel, line %d: setting %d from %d to %d\n", i + 1, which, before, cine_setting_read(which));
        return panel_has_changed() || cine_selftest_bad("A line of the panel changes nothing.");
    }
    return cine_selftest_not_checked("The panel has no line for a tap.");
}

/* Does the panel work in a clip? Opens it with the button Menu, changes one setting, and waits until it closes by itself. */
static void check_panel(void)
{
    if (!tap_symbol("In the clip") || !tap_button(QUICK_MENU, panel_is_there, "The button Menu"))
        return;
    cine_selftest_pause(1500, "");
    if (!tap_panel_line())
        return;
    const int start = get_ms_clock();
    if (!cine_selftest_wait_until(panel_is_gone, 15000, ""))
        cine_selftest_bad("The panel does not close by itself.");
    cine_testkit_log_write("  the panel closed by itself after %d ms\n", (int)get_ms_clock() - start);
}

/* Row "Panel in a clip". */
static void row_panel(int unused)
{
    if (begin_quick_row("Panel in a clip"))
    {
        cine_selftest_unit_keep_open(1);
        cine_selftest_tools_choose(CINE_SELFTEST_LINE, 0, 0);
        if (cine_selftest_tools_watch(1000, "Before the clip") && cine_selftest_clip_start())
        {
            cine_selftest_pause(2500, "");         /* Canon may open its live view anew */
            check_panel();
            excuse_ended_clip();
        }
    }
    end_quick_row();
    cine_selftest_clip_stop();
}

/* What the held button switches: false color, then the markers; before the clip and in it */
static uint32_t held_which;

/* Is the tool that the held button switches on the display: false color, or the markers? */
static int held_tool_is_there(void)     { return held_which == CINE_SET_MARKERS ? cine_markers.why == MARKERS_SEEN && cine_markers.boxes
    : cine_false_color.shown; }

/* Is it gone? */
static int held_tool_is_gone(void)      { return held_which == CINE_SET_MARKERS ? cine_selftest_markers_are_gone() : cine_selftest_colors_are_gone(); }
static int held_before;

/* Has the held button changed the setting of this tool from on to off, or back? */
static int held_tool_has_switched(void)  { return ((*cine_page_setting_find(held_which) & 3) != 0) != held_before; }

/* Switches false color and then the markers with the held button, and looks whether each one goes and comes. presses: how often for each. Returns 0:
 * it did not work, and the row knows why. */
static int check_held_button(int presses)
{
    static const struct { uint32_t which; int switches; const char *name; } both[] =
        { { CINE_SET_FALSE_COLOR, CINE_SWITCHES_COLOUR, "False color" }, { CINE_SET_MARKERS, CINE_SWITCHES_MARKERS, "Markers" } };
    for (int i = 0; i < COUNT(both); i++)
    {
        held_which = both[i].which;
        *cine_page_setting_find(CINE_SET_BUTTON_SWITCHES) = both[i].switches;
        cine_selftest_pause(300, both[i].name);
        for (int n = 0; n < presses; n++)
        {
            held_before = (*cine_page_setting_find(held_which) & 3) != 0;
            if (!hold_button_until(held_tool_has_switched, both[i].name))
                return 0;
            /* cine_page_tick() hands the settings on; while a test runs it does not, so here */
            cine_selftest_tools_choose(CINE_SELFTEST_LINE, (*cine_page_setting_find(CINE_SET_FALSE_COLOR) & 3) != 0,
                (*cine_page_setting_find(CINE_SET_MARKERS) & 3) != 0);
            if (!cine_selftest_wait_until(held_before ? held_tool_is_gone : held_tool_is_there, 5000, both[i].name))
                return cine_selftest_bad("%s: does not %s.", both[i].name, held_before ? "go" : "come");
            cine_selftest_pause(400, both[i].name);
        }
    }
    return 1;
}

/* Row "Held button in a clip": the same before a clip and in it. */
static void row_held_in_clip(int unused)
{
    if (!cine_selftest_row_begin())
        return;
    cine_selftest_settings_keep();
    *cine_page_setting_find(CINE_SET_QUICK_BAR) = 0;
    *cine_page_setting_find(CINE_SET_QUICK_BUTTON) = CINE_BUTTON_SET;
    *cine_page_setting_find(CINE_SET_FALSE_COLOR) = *cine_page_setting_find(CINE_SET_MARKERS) = 3;
    *cine_page_extra_setting_find(CINE_OTHER_COLOUR_BEFORE) = *cine_page_extra_setting_find(CINE_OTHER_MARKERS_BEFORE) = 3;
    cine_menu_want(0, 1);
    cine_selftest_unit_keep_open(1);
    cine_selftest_tools_choose(CINE_SELFTEST_LINE, 1, 1);
    if (cine_selftest_tools_watch(1000, "Before the clip") && check_held_button(2) && cine_selftest_clip_start())
    {
        cine_selftest_pause(2500, "");
        check_held_button(3);
        excuse_ended_clip();
    }
    end_quick_row();
    cine_selftest_clip_stop();
}

/* Nothing of ours is wanted: the live view works, and the unit is not touched */
static void row_off(int unused)
{
    static const char text[] = "Waveform off";
    cine_selftest_tools_choose(0, 0, 0);
    if (!cine_selftest_wait_until(cine_selftest_diagram_is_gone, 5000, text))
    {
        cine_selftest_bad("The diagram stays.");
        return;
    }
    if (!cine_selftest_live_view_reopen())
        return;
    const uint32_t done = cine_waveform_state.done, pictures = cine_waveform_state.pictures;
    cine_selftest_pause(2000, text);
    cine_testkit_log_write("  %d live pictures, %d maps\n", cine_waveform_state.pictures - pictures, cine_waveform_state.done - done);
    if (cine_waveform_state.done != done || cine_unit_is_open())
        cine_selftest_bad("The unit is used while it is off.");
}

/* The long clip: every 20 s another diagram, false color and markers. The log has a line for each minute, so that a change in the course of time shows */
#define LONG_CLIP_MS (12 * 60 * 1000)
#define PART_MS 20000
#define PART_LEAST 8000     /* no new diagram for less, */
#define REST_LEAST 2000     /* and no new look: Canon may just redraw its own things */
#define FILE_MOST 3900      /* MB: with more Canon goes on in a second file */
#define CARD_LEAVES 200     /* MB */

struct minute { uint32_t maps, of, pictures, gap; };       /* maps of so many live pictures: only while the unit draws the diagram */
static int maps_for_1000(const struct minute *m) { return m->maps * 1000 / MAX(m->of, 1); }

/* Writes one line of the long clip into the log: how many maps came for its pictures, the longest gap, and how much memory is left. */
static void log_minute(int minute, const struct minute *m)
{
    struct dryos_sysmem_info info;
    sysmem_get_info(&info);
    cine_testkit_log_write("  minute %d: %d live pictures, %d maps of %d, longest gap %d us, Canon's memory for the clip %d%s, stack left %d, %d, memory left %d KB\n", minute, m->pictures,
        m->maps, m->of, m->gap, cine_waveform_state.clip_now, "%", cine_waveform_stack_left(), cine_testkit_stack_left(), info.free / 1024);
}

struct long_clip
{
    int ms, before;                     /* so long it is to be, and the room on the card before it, in MB */
    int good, full, minutes;            /* no fault so far, no more room, whole minutes so far */
    struct minute now, first, last;
    char hint[64];
};

/* 0: there is not enough room. rate: MB in a minute, as the clip before needed it in the same movie mode, and a quarter more: Canon spends more on a
 * picture that moves. No clip so far: a guess */
static int plan_long_clip(int before)
{
    const int rate = (cine_selftest_mb_per_minute ? cine_selftest_mb_per_minute : 500) * 5 / 4, room = MIN(before - CARD_LEAVES, FILE_MOST);
    const int ms = MIN(LONG_CLIP_MS, MAX(room, 0) * 60 / rate * 1000);
    if (ms < 60000)
        return cine_selftest_not_checked("Not enough room on the card for a long clip.");
    cine_testkit_log_write("  %d s are planned, %d MB in a minute, room for %d MB\n", ms / 1000, rate, room);
    return ms;
}

/* Switches all tools on and begins the long clip. From then on SET skips the rest. Returns 0: no clip, and the row knows why. */
static int start_long_clip(void)
{
    if (!cine_selftest_row_begin())
        return 0;
    cine_selftest_unit_keep_open(1);
    cine_selftest_tools_choose(CINE_SELFTEST_LINE, 1, 1);
    if (!cine_selftest_tools_watch(1000, "Before the clip"))
        return 0;
    cine_testkit_set_button_define(CINE_SET_IGNORED);        /* one that was meant for something before does not skip the clip */
    if (!cine_selftest_clip_start())
        return 0;
    cine_selftest_pause(2000, "");
    cine_testkit_set_button_define(CINE_SET_SKIPS);
    return 1;
}

/* Shows below the picture how old the clip is, how long it will be, and what SET does. */
static void show_long_clip(struct long_clip *c)
{
    const int s = cine_selftest_clip_ms() / 1000;
    snprintf(c->hint, sizeof(c->hint), "Long clip %d:%02d of %d:%02d   SET: skip the rest", s / 60, s % 60, c->ms / 60000, c->ms / 1000 % 60);
    cine_selftest_clip_hint_set(c->hint);
}

/* Does the clip go on: no fault, no end of the test, no SET? */
static int long_clip_goes_on(const struct long_clip *c) { return c->good && !cine_selftest.ended && !cine_testkit_set_was_pressed(); }

/* 20 s with one diagram */
static void watch_long_clip_part(struct long_clip *c, int i)
{
    static const uint32_t choices[] = { CINE_SELFTEST_LINE, DIAGRAM(CINE_VECTOR, 0, 0, 1), DIAGRAM(CINE_RGB, 1, 0, 0), DIAGRAM(CINE_LINE, CINE_SIZE_FULL, 0, 0),
        DIAGRAM(CINE_HISTOGRAM, 0, 0, 0), DIAGRAM(CINE_YPBPR, 1, 0, 1), DIAGRAM(CINE_VECTOR, 1, 1, 0), DIAGRAM(CINE_CIE, 0, 0, 0) };
    const uint32_t choice = choices[i % COUNT(choices)];
    show_long_clip(c);
    cine_selftest_tools_choose(choice, i % 3 != 2, i % 4);
    const int end = (int)get_ms_clock() + MIN(PART_MS, c->ms - cine_selftest_clip_ms());
    while (long_clip_goes_on(c) && end - (int)get_ms_clock() > REST_LEAST)
    {
        cine_selftest.until = end;
        c->good = cine_selftest_tools_watch(PART_MS / 4, c->hint);
        cine_selftest.until = 0;
        c->now.pictures += cine_selftest.pictures;
        if (CINE_CHOICE_TYPE(choice) < CINE_HISTOGRAM)
        {
            c->now.maps += cine_selftest.maps;
            c->now.of += cine_selftest.pictures;
            c->now.gap = MAX(c->now.gap, cine_waveform_state.longest);
        }
        /* where Canon keeps this number up to date */
        c->full = cine_selftest_free_space_mb() < CARD_LEAVES / 2 || c->before - cine_selftest_free_space_mb() > FILE_MOST;
        show_long_clip(c);
    }
}

/* Ends a minute of the long clip: writes its line and counts anew. The first and the last minute are kept, so that they can be compared. */
static void end_minute(struct long_clip *c)
{
    c->minutes++;
    log_minute(c->minutes, &c->now);
    c->last = c->now;
    if (c->minutes == 1)
        c->first = c->now;
    memset(&c->now, 0, sizeof(c->now));
}

/* Row "Long clip": up to twelve minutes, shorter when the card has less room, with all tools in turns. The log shows whether something changes in the
 * course of time. */
static void row_long_clip(int unused)
{
    struct long_clip c = { .before = cine_selftest_free_space_mb(), .good = 1 };
    c.ms = plan_long_clip(c.before);
    if (!c.ms || !start_long_clip())
        return;
    for (int i = 0; long_clip_goes_on(&c) && !c.full && c.ms - cine_selftest_clip_ms() >= PART_LEAST; i++)
    {
        watch_long_clip_part(&c, i);
        if (cine_selftest_clip_ms() / 60000 > c.minutes && c.good)
            end_minute(&c);
    }
    const int skipped = cine_testkit_set_was_pressed(), over = cine_selftest_clip_end_check(), took = cine_selftest_clip_ms();
    cine_selftest_clip_hint_set(0);
    const int written = cine_selftest_clip_stop();
    cine_testkit_set_button_define(CINE_SET_USUAL);
    cine_testkit_log_write("  %d s of %d s%s\n", took / 1000, c.ms / 1000, skipped ? ", ended by SET" : c.full ? ", no more room" : "");
    if (c.minutes > 1)
        cine_testkit_log_write("  maps for 1000 live pictures: %d in minute 1, %d in minute %d\n", maps_for_1000(&c.first), maps_for_1000(&c.last), c.minutes);
    if (written && !over && c.good)
        cine_selftest_tools_watch(2000, "After the clip");
}

/* ---- all of them ---- */

const struct cine_selftest_row cine_selftest_long_rows[] =
{
    { "Conditions",                 cine_selftest_row_conditions,   0, 2 },
    { "Unit opens and closes",      cine_selftest_row_open_close,   0, 12 },
    { "Diagrams, all types",        cine_selftest_row_diagrams,     2, 25 },
    { "Spot, line, gain",           cine_selftest_row_diagrams,     3, 25 },
    { "Fullscreen, trace",          cine_selftest_row_diagrams,     4, 25 },
    { "Histogram, CIE diagram",     cine_selftest_row_drawn,        1, 20 },
    { "False color",                cine_selftest_row_colors,       4, 13 },
    { "Markers",                    cine_selftest_row_markers,      3, 10 },
    { "Playback and menu",          row_canons_pages,       0, 20 },
    { "INFO, Canon's histogram",    row_info,               0, 60 },
    { "20 stops of the live view",  cine_selftest_row_stops,        20, 70 },
#ifdef CONFIG_CINE_MENU
    { "Canon-style menu",           row_menu,               0, 20 },
#endif
    { "Quick row by touch",         row_quick,              0, 30 },
    { "Quick row, held button",     row_held,               0, 20 },
    { "Clip, 30 seconds",           cine_selftest_row_clip,         30 | CINE_CLIP_CHANGES, 50 },
    { "Clip, switched on in it",    cine_selftest_row_clip,         30 | CINE_CLIP_LATE, 50 },
    { "Panel in a clip",            row_panel,              0, 40 },
    { "Held button in a clip",      row_held_in_clip,       0, 45 },
    { "Diagrams in playback",       row_playback,           0, 25 },
    { "Waveform off",               row_off,                0, 12 },
    { "Long clip",                  row_long_clip,          0, 12 * 60 + 30 },
};
const int cine_selftest_long_count = COUNT(cine_selftest_long_rows);
