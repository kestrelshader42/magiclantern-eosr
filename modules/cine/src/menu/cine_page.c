/* Page "Cine" of the menu: the exposure and framing tools for movies in one place: diagrams, false color, markers.
 *
 * In a movie it is the diagram that the camera's own chip counts (cine_waveform.h). The chip has one unit for it, so there is one
 * diagram at a time, chosen by "WFM Function". The rows have the names and values of the assistance functions in Canon's cinema
 * cameras, as far as those have them. In photo mode the chip has no power for it, so there the same rows show Magic Lantern's own
 * waveform and vectorscope. The rows "Waveform" and "Vectorscope" of the page Overlay are hidden: two rows for one thing would
 * disagree. What those are set to stays in the settings file, but does not count meanwhile (overlay_takeover in zebra.h).
 *
 * Here are the settings, how they stay after power off, and what the page does at each tick. The rows are in cine_page_rows.c. */
#include "dryos.h"
#include "bmp.h"
#include "menu.h"
#include "config.h"
#include "property.h"
#include "lens.h"
#include "notify_box.h"
#include "zebra.h"
#include "module.h"
#include "cine_ml.h"
#include "cine_waveform.h"
#include "cine_markers.h"
#include "cine_menu.h"
#include "cine_menu_hooks.h"
#include "cine_menu_settings.h"
#include "cine_quick.h"
#include "cine_testkit.h"
#include "cine_log.h"
#include "cine_page.h"

CONFIG_INT("cine.wfm.lcd",       cine_on_lcd,            0);
CONFIG_INT("cine.wfm.vf",        cine_on_vf,             0);
CONFIG_INT("cine.wfm.function",  cine_function,          CINE_KIND_WAVEFORM);
CONFIG_INT("cine.wfm.opacity",   cine_opacity,           0);
CONFIG_INT("cine.wave.size",     cine_waveform_size,     0);
CONFIG_INT("cine.wave.left",     cine_waveform_left,     0);
CONFIG_INT("cine.wave.type",     cine_waveform_type,     0);
CONFIG_INT("cine.wave.gain",     cine_waveform_gain,     0);
CONFIG_INT("cine.wave.hdr",      cine_waveform_light,    0);
CONFIG_INT("cine.wave.y",        cine_waveform_y,        0);
CONFIG_INT("cine.wave.line",     cine_waveform_line,     540);
CONFIG_INT("cine.wave.levels",   cine_waveform_levels,   0);
CONFIG_INT("cine.vector.size",   cine_vector_size,       0);    /* of the vectorscope and the CIE diagram */
CONFIG_INT("cine.vector.left",   cine_vector_left,       0);
CONFIG_INT("cine.vector.type",   cine_vector_type,       0);
CONFIG_INT("cine.vector.gain",   cine_vector_gain,       0);
CONFIG_INT("cine.vector.lines",  cine_vector_lines,      0);
CONFIG_INT("cine.canon.histo",   cine_canons_stays,      0);
CONFIG_INT("cine.wave.scale",    cine_waveform_scale,    1);
CONFIG_INT("cine.vector.scale",  cine_vector_scale,      1);
CONFIG_INT("cine.trace.attack",  cine_trace_attack,      0);
CONFIG_INT("cine.trace.fade",    cine_trace_fade,        0);

CONFIG_INT("cine.false.show",    cine_false_show,        0);
CONFIG_INT("cine.false.levels",  cine_false_levels,      0);
CONFIG_INT("cine.false.key",     cine_false_key,         1);
CONFIG_INT("cine.false.photos",  cine_false_photos,      0);
CONFIG_INT("cine.memory.build", cine_unchanged_build, 0);     /* cine_memory.c: the build and the firmware that have seen no change. 0: none */
static CONFIG_INT("cine.false.before",  false_before,    3);    /* the displays to which the button brings it back, */
static CONFIG_INT("cine.mark.before",   markers_before,  3);    /* and the markers */
static int over_photos;                     /* it is on, and also over the live view for photos: Magic Lantern's own false color is not drawn there */

/* The Canon-style menu and the quick row (cine_menu.h, cine_quick.h) */
CONFIG_INT("cine.menu.entry",    cine_menu_entry_on,     1);
CONFIG_INT("cine.menu.color",    cine_menu_colour,       0);
CONFIG_INT("cine.quick.bar",     cine_quick_bar,         1);
CONFIG_INT("cine.quick.hint",    cine_quick_hint,        1);
CONFIG_INT("cine.quick.button",  cine_quick_button,      CINE_BUTTON_DOF);
CONFIG_INT("cine.quick.does",    cine_button_switches,   CINE_SWITCHES_BAR);
CONFIG_INT("cine.quick.tap",     cine_scope_tap,         CINE_TAP_TWICE);
static CONFIG_INT("cine.wave.place",    waveform_place,  0);    /* where a finger has put the diagram, 0: at its side */
static CONFIG_INT("cine.vector.place",  vector_place,    0);
static CONFIG_INT("cine.wave.place.evf",   waveform_finder, 0);   /* the same in the viewfinder */
static CONFIG_INT("cine.vector.place.evf", vector_finder,   0);

/* Markers, numbered as in cine_markers.h */
int cine_marker[MARKERS_COMMON] = MARKERS_START;
CONFIG_ARRAY_ELEMENT("cine.mark.show",       cine_marker, MARKERS_SHOW, 3);
CONFIG_ARRAY_ELEMENT("cine.mark.center",     cine_marker, MARKERS_CENTER, 0);
CONFIG_ARRAY_ELEMENT("cine.mark.center.t",   cine_marker, MARKERS_CENTER_TYPE, 0);
CONFIG_ARRAY_ELEMENT("cine.mark.horizontal", cine_marker, MARKERS_HORIZONTAL, 0);
CONFIG_ARRAY_ELEMENT("cine.mark.vertical",   cine_marker, MARKERS_VERTICAL, 0);
CONFIG_ARRAY_ELEMENT("cine.mark.grid",       cine_marker, MARKERS_GRID, 0);
CONFIG_ARRAY_ELEMENT("cine.mark.aspect",     cine_marker, MARKERS_ASPECT, 0);
CONFIG_ARRAY_ELEMENT("cine.mark.ratio",      cine_marker, MARKERS_RATIO, MARKER_239);
CONFIG_ARRAY_ELEMENT("cine.mark.ratio.w",    cine_marker, MARKERS_WIDE, 100);
CONFIG_ARRAY_ELEMENT("cine.mark.ratio.h",    cine_marker, MARKERS_HIGH, 100);
CONFIG_ARRAY_ELEMENT("cine.mark.safe",       cine_marker, MARKERS_SAFE, 0);
CONFIG_ARRAY_ELEMENT("cine.mark.basis",      cine_marker, MARKERS_BASIS, 0);
CONFIG_ARRAY_ELEMENT("cine.mark.percent",    cine_marker, MARKERS_PERCENT, MARKER_SIDE_95);
#define USER_CONFIG(n, size) \
    int cine_user_##n[MARKER_SETTINGS] = MARKER_USER_START(size); \
    CONFIG_ARRAY_ELEMENT("cine.user" #n ".color",   cine_user_##n, MARKER_COLOUR, 0); \
    CONFIG_ARRAY_ELEMENT("cine.user" #n ".size",    cine_user_##n, MARKER_SIZE_BY, 0); \
    CONFIG_ARRAY_ELEMENT("cine.user" #n ".area",    cine_user_##n, MARKER_AREA, 0); \
    CONFIG_ARRAY_ELEMENT("cine.user" #n ".magn",    cine_user_##n, MARKER_MAGNIFICATION, 95); \
    CONFIG_ARRAY_ELEMENT("cine.user" #n ".width",   cine_user_##n, MARKER_WIDTH, size); \
    CONFIG_ARRAY_ELEMENT("cine.user" #n ".height",  cine_user_##n, MARKER_HEIGHT, size); \
    CONFIG_ARRAY_ELEMENT("cine.user" #n ".ratio",   cine_user_##n, MARKER_RATIO, MARKER_239); \
    CONFIG_ARRAY_ELEMENT("cine.user" #n ".ratio.w", cine_user_##n, MARKER_WIDE, 100); \
    CONFIG_ARRAY_ELEMENT("cine.user" #n ".ratio.h", cine_user_##n, MARKER_HIGH, 100); \
    CONFIG_ARRAY_ELEMENT("cine.user" #n ".place",   cine_user_##n, MARKER_PLACE_BY, 0); \
    CONFIG_ARRAY_ELEMENT("cine.user" #n ".x",       cine_user_##n, MARKER_X, 0); \
    CONFIG_ARRAY_ELEMENT("cine.user" #n ".y",       cine_user_##n, MARKER_Y, 0); \
    CONFIG_ARRAY_ELEMENT("cine.user" #n ".left",    cine_user_##n, MARKER_LEFT, 0); \
    CONFIG_ARRAY_ELEMENT("cine.user" #n ".top",     cine_user_##n, MARKER_TOP, 0)
USER_CONFIG(1, 100);
USER_CONFIG(2, 100);
USER_CONFIG(3, 1000);

/* The rows of the page Overlay for the same tools go: Waveform and Vectorscope always, the other two while those of the page count */
static void hide_old_rows(void)
{
    static int before = -1;
    const int now = is_movie_mode() ? 2 : over_photos;
    if (now == before)
        return;
    before = now;
    for (struct menu_entry *row = zebra_menus; row; row = row->next)
        if (streq(row->name, "Waveform") || streq(row->name, "Vectorscope"))
            row->shidden = 1;
        else if (streq(row->name, "False color"))
            row->shidden = now != 0;
        else if (streq(row->name, "Histogram"))
            row->shidden = now == 2;
}

/* ---- the same settings for the Canon-style menu and the quick row: cine_menu_settings.h ---- */

/* Where is this setting kept? which: enum cine_setting. The numbers in memory are as Magic Lantern's menu writes them, so a row with "On" and
 * "Off" has 1 for On; cine_setting_read() turns that round. */
int *cine_page_setting_find(uint32_t which)
{
    static int *const settings[CINE_SETTINGS] =
    {
        [CINE_SET_SCOPE_REAR]         = &cine_on_lcd,
        [CINE_SET_SCOPE_FINDER]       = &cine_on_vf,
        [CINE_SET_SCOPE_OPACITY]      = &cine_opacity,
        [CINE_SET_SCOPE_KIND]         = &cine_function,
        [CINE_SET_WAVEFORM_SIZE]      = &cine_waveform_size,
        [CINE_SET_WAVEFORM_SIDE]      = &cine_waveform_left,
        [CINE_SET_WAVEFORM_TYPE]      = &cine_waveform_type,
        [CINE_SET_WAVEFORM_GAIN]      = &cine_waveform_gain,
        [CINE_SET_WAVEFORM_HDR_SCALE] = &cine_waveform_light,
        [CINE_SET_WAVEFORM_LEVEL]     = &cine_waveform_y,
        [CINE_SET_WAVEFORM_LINES]     = &cine_waveform_levels,
        [CINE_SET_WAVEFORM_SCALE]     = &cine_waveform_scale,
        [CINE_SET_VECTOR_SIZE]        = &cine_vector_size,
        [CINE_SET_VECTOR_SIDE]        = &cine_vector_left,
        [CINE_SET_VECTOR_TYPE]        = &cine_vector_type,
        [CINE_SET_VECTOR_GAIN]        = &cine_vector_gain,
        [CINE_SET_VECTOR_LINES]       = &cine_vector_lines,
        [CINE_SET_VECTOR_SCALE]       = &cine_vector_scale,
        [CINE_SET_CANON_HISTOGRAM]    = &cine_canons_stays,
        [CINE_SET_TRACE_ATTACK]       = &cine_trace_attack,
        [CINE_SET_TRACE_PERSISTENCE]  = &cine_trace_fade,
        [CINE_SET_FALSE_COLOR]        = &cine_false_show,
        [CINE_SET_COLOUR_LEVELS]      = &cine_false_levels,
        [CINE_SET_COLOUR_KEY]         = &cine_false_key,
        [CINE_SET_QUICK_BUTTON]       = &cine_quick_button,
        [CINE_SET_BUTTON_SWITCHES]    = &cine_button_switches,
        [CINE_SET_SCOPE_TAP]          = &cine_scope_tap,
        [CINE_SET_QUICK_BAR]          = &cine_quick_bar,
        [CINE_SET_QUICK_HINT]         = &cine_quick_hint,
        [CINE_SET_MENU_COLOUR]        = &cine_menu_colour,
        [CINE_SET_MARKERS]            = &cine_marker[MARKERS_SHOW],
        [CINE_SET_MARKER_CENTER]      = &cine_marker[MARKERS_CENTER],
        [CINE_SET_MARKER_CENTER_TYPE] = &cine_marker[MARKERS_CENTER_TYPE],
        [CINE_SET_MARKER_HORIZONTAL]  = &cine_marker[MARKERS_HORIZONTAL],
        [CINE_SET_MARKER_VERTICAL]    = &cine_marker[MARKERS_VERTICAL],
        [CINE_SET_MARKER_GRID]        = &cine_marker[MARKERS_GRID],
        [CINE_SET_MARKER_ASPECT]      = &cine_marker[MARKERS_ASPECT],
        [CINE_SET_MARKER_RATIO]       = &cine_marker[MARKERS_RATIO],
        [CINE_SET_MARKER_SAFE]        = &cine_marker[MARKERS_SAFE],
        [CINE_SET_MARKER_SAFE_BASIS]  = &cine_marker[MARKERS_BASIS],
        [CINE_SET_MARKER_SAFE_PERCENT] = &cine_marker[MARKERS_PERCENT],
#define USER_SETTINGS(n) \
        [CINE_SET_USER_COLOUR + CINE_SET_OF_USER * (n - 1)] = &cine_user_##n[MARKER_COLOUR], \
        [CINE_SET_USER_SIZE   + CINE_SET_OF_USER * (n - 1)] = &cine_user_##n[MARKER_SIZE_BY], \
        [CINE_SET_USER_AREA   + CINE_SET_OF_USER * (n - 1)] = &cine_user_##n[MARKER_AREA], \
        [CINE_SET_USER_RATIO  + CINE_SET_OF_USER * (n - 1)] = &cine_user_##n[MARKER_RATIO], \
        [CINE_SET_USER_PLACE  + CINE_SET_OF_USER * (n - 1)] = &cine_user_##n[MARKER_PLACE_BY]
        USER_SETTINGS(1), USER_SETTINGS(2), USER_SETTINGS(3),
    };
    return settings[which];
}

/* Where is one of the settings kept that are in no list of the Canon-style menu: the entry in Canon's menu, the line, a place, and where false
 * color and the markers were on before? other: CINE_OTHER_... */
int *cine_page_extra_setting_find(uint32_t other)
{
    static int *const others[CINE_OTHERS] = { &cine_menu_entry_on, &cine_waveform_line, &waveform_place, &vector_place, &waveform_finder, &vector_finder,
        &false_before, &markers_before };
    return others[other];
}

/* Where is this setting of a marker kept? user: 0 to 2, or MARKER_USERS for the common ones. which: MARKER_... or MARKERS_... */
int *cine_page_marker_setting_find(uint32_t user, uint32_t which)
{
    static int *const markers[] = { cine_user_1, cine_user_2, cine_user_3, cine_marker };
    return &markers[user][which];
}

/* Why can this tool not work now, although it may be switched on? The Canon-style menu and the quick row ask. which: CINE_SET_FALSE_COLOR,
 * CINE_SET_SCOPE_REAR or CINE_SET_SCOPE_FINDER, all others have no reason here. 0: nothing is in the way. */
const char *cine_page_why_refused(uint32_t which)
{
    if (which == CINE_SET_FALSE_COLOR && !is_movie_mode() && !cine_false_photos)
        return cine_reason_text(CINE_PHOTO);
    if ((which == CINE_SET_SCOPE_REAR || which == CINE_SET_SCOPE_FINDER) && is_movie_mode() && cine_memory_why_not())
        return cine_reason_text(cine_memory_why_not());
    return 0;
}

/* Another side in Magic Lantern's menu brings a moved diagram back too, as in Canon's */
static void watch_sides(void)
{
    static int waveform = -1, vector = -1;
    if (waveform >= 0 && cine_waveform_left != waveform)
        cine_position_reset(0);
    if (vector >= 0 && cine_vector_left != vector)
        cine_position_reset(1);
    waveform = cine_waveform_left;
    vector = cine_vector_left;
}

/* A while after the last change, so that a moved diagram is not saved at each step */
#define SAVE_AFTER_MS 2000
/* Has the settings saved when nothing was changed for SAVE_AFTER_MS, so that turning a dial does not save each step. */
static void save_when_quiet(void)
{
    static uint32_t seen, saved, since;
    const uint32_t changes = cine_settings_changes;
    if (changes != seen)
    {
        seen = changes;
        since = get_ms_clock();
    }
    else if (saved != seen && (uint32_t)get_ms_clock() - since >= SAVE_AFTER_MS)
    {
        saved = seen;
        config_dirty = 1;
    }
}

/* The row "Open Canon-Style Menu": Magic Lantern's menu closes first, and the live view has to be back before Canon takes its key MENU */
#define PAGE_IDLE_MS 500
#define PAGE_MOST_MS 5000
static volatile uint32_t page_wanted;   /* ms, 0: no */
void cine_page_canon_style_request(void)
{
    page_wanted = get_ms_clock() | 1;
}

/* Opens the Canon-style menu for its row on the page Cine, as soon as Magic Lantern's menu has been closed for a moment and the live picture is
 * quiet. After PAGE_MOST_MS it gives up. */
static void open_canon_style_when_free(void)
{
    static uint32_t idle_since;
    if (!page_wanted)
        return;
    const uint32_t now = get_ms_clock();
    if (gui_menu_shown() || !lv || !liveview_display_idle())
        idle_since = 0;
    else if (!idle_since)
        idle_since = now | 1;
    else if (now - idle_since >= PAGE_IDLE_MS)
    {
        page_wanted = idle_since = 0;   /* the next request waits anew */
        cine_quick_menu_open();
    }
    if (now - page_wanted > PAGE_MOST_MS)
        page_wanted = idle_since = 0;
}

/* A value from the settings file can be anything */
static uint32_t valid_or_first(int value, int last)
{
    return value < 0 || value > last ? 0 : value;
}

/* The waveform as the settings want it, in one word: type, size, gain, side, and what is drawn over it. */
static uint32_t waveform_choice(void)
{
    static const uint32_t types[CINE_TYPES] = { CINE_LINE, CINE_LINE | CINE_SPOT, CINE_SELECT, CINE_RGB, CINE_YPBPR };
    const uint32_t gain = valid_or_first(cine_waveform_gain, CINE_GAINS - 1), y = valid_or_first(cine_waveform_y, 6),
        levels = valid_or_first(cine_waveform_levels, 3);
    return types[valid_or_first(cine_waveform_type, CINE_TYPES - 1)]
        | CINE_CHOICE_MAKE(0, valid_or_first(cine_waveform_size, CINE_SIZE_FULL), gain, valid_or_first(cine_waveform_left, 1))
        | CINE_Y(gain == 1 ? MIN(y, CINE_Y_TWICE_MOST) : y)
        | (cine_waveform_light ? CINE_LIGHT : 0)
        | (levels & 1 ? CINE_ZEBRA : 0) | (levels & 2 ? CINE_CLIPPING : 0) | (cine_waveform_scale ? CINE_SCALE : 0);
}

/* The same for the vectorscope. */
static uint32_t vector_choice(void)
{
    return CINE_CHOICE_MAKE(CINE_VECTOR, cine_setting_read(CINE_SET_VECTOR_SIZE), valid_or_first(cine_vector_gain, CINE_GAINS - 1),
        valid_or_first(cine_vector_left, 1))
        | (cine_vector_type ? CINE_SPOT : 0) | (cine_vector_lines ? CINE_CIRCLE : 0) | (cine_vector_scale ? CINE_SCALE : 0);
}

/* The histogram stands where the waveform does, the CIE diagram where the vectorscope does */
static uint32_t function_choice(void)
{
    switch (valid_or_first(cine_function, CINE_KINDS - 1))
    {
        case CINE_KIND_VECTOR: return vector_choice();
        case CINE_KIND_HISTOGRAM:   return CINE_CHOICE_MAKE(CINE_HISTOGRAM, valid_or_first(cine_waveform_size, CINE_SIZE_FULL), 0,
            valid_or_first(cine_waveform_left, 1));
        case CINE_KIND_CIE: return CINE_CHOICE_MAKE(CINE_CIE, valid_or_first(cine_vector_size, CINE_SIZE_FULL), 0, valid_or_first(cine_vector_left,
            1)) | (cine_vector_scale ? CINE_SCALE : 0);
        default:          return waveform_choice();
    }
}

/* The diagram as all settings want it, in one word: which one, its look, how the trace behaves, and on which displays it stays away. */
static uint32_t chosen_diagram(void)
{
    return function_choice()
        | CINE_OPACITY(valid_or_first(cine_opacity, 5))
        | CINE_ATTACK(valid_or_first(cine_trace_attack, 2)) | CINE_FADE(valid_or_first(cine_trace_fade, 2))
        | (cine_on_lcd ? 0 : CINE_NOT_REAR) | (cine_on_vf ? 0 : CINE_NOT_FINDER);
}

/* Is the diagram switched on for the display in use? */
static int diagram_is_on_here(void)
{
    return *(volatile uint32_t *)CINE_DISPLAY ? cine_on_vf : cine_on_lcd;
}

#define KEY_X 10
#define KEY_Y 54
#define KEY_WIDTH 48
#define KEY_EVERY 25    /* ticks */

/* Writes the names of the false colors at the upper left, while the colors are seen. Magic Lantern's own layer shows them; whatever clears it, they come
 * again. */
static void draw_color_key(void)
{
    static const char *const names[CINE_FALSE_RANGES] = { "Black", " Low ", " 18% ", " +1  ", "High ", "Clip " };
    static int there;
    if (there && (!lv || gui_menu_shown()))
        there = 1;      /* nothing is drawn now. Afterwards the key is drawn again at once, or taken away */
    if (!lv || gui_menu_shown())
        return;
    if (!cine_false_key || !cine_false_color.shown || cine_testkit_running)
    {
        if (there)
            bmp_fill(COLOR_EMPTY, KEY_X, KEY_Y, CINE_FALSE_RANGES * KEY_WIDTH, fontspec_font(FONT_SMALL)->height + 4);
        there = 0;
        return;
    }
    if (there && --there)
        return;
    there = KEY_EVERY;
    for (int i = 0; i < CINE_FALSE_RANGES; i++)
    {
        const int dark = i == CINE_PURPLE || i == CINE_BLUE || i == CINE_RED;
        bmp_fill(COLOR_FALSE + i, KEY_X + i * KEY_WIDTH, KEY_Y, KEY_WIDTH - 2, fontspec_font(FONT_SMALL)->height + 4);
        bmp_printf(FONT(FONT_SMALL, dark ? COLOR_WHITE : COLOR_BLACK, COLOR_FALSE + i), KEY_X + 3 + i * KEY_WIDTH, KEY_Y + 2, "%s", names[i]);
    }
}

/* Has the user given any marker a color? Without one there is nothing to draw, and the page says so. 1: yes. */
int cine_page_has_marker(void)
{
    return cine_marker[MARKERS_CENTER] || cine_marker[MARKERS_HORIZONTAL] || cine_marker[MARKERS_VERTICAL] || cine_marker[MARKERS_GRID]
        || cine_marker[MARKERS_ASPECT]
        || cine_marker[MARKERS_SAFE] || cine_user_1[MARKER_COLOUR] || cine_user_2[MARKER_COLOUR] || cine_user_3[MARKER_COLOUR];
}

/* 1: the button, held for a second, switches this */
static int button_switches(int what)
{
    return cine_quick_button && cine_button_switches == what;
}

/* ---- false color or the markers by the button ---- */

const char cine_page_no_marker[] = "No marker has a color yet.";
#define SAY_AFTER 25    /* ticks: so long until the display has answered */
static uint32_t said, say_in;

/* Switches false color or the markers off, or on again on the displays on which they were before. For the button of the camera that switches them.
 * which: CINE_SET_FALSE_COLOR or CINE_SET_MARKERS. After switching on, watch_switch() says why when nothing comes. */
void cine_page_tool_switch(uint32_t which)
{
    const uint32_t before = cine_page_extra_setting_find(which == CINE_SET_MARKERS ? CINE_OTHER_MARKERS_BEFORE : CINE_OTHER_COLOUR_BEFORE)[0] & 3;
    const uint32_t to = cine_setting_read(which) ? 0 : before ? before : 3;
    cine_setting_choose(which, to);
    said = which;
    say_in = to ? SAY_AFTER : 0;
}

/* What was on last is what comes back, whoever has switched it off. And when nothing came after the button: why */
static void watch_switch(void)
{
    if (valid_or_first(cine_false_show, 3))
        false_before = cine_false_show;
    if (valid_or_first(cine_marker[MARKERS_SHOW], 3))
        markers_before = cine_marker[MARKERS_SHOW];
    if (!say_in || --say_in)
        return;
    const uint32_t why = said == CINE_SET_MARKERS ? cine_markers_status() : cine_false_color_status();
    if (said == CINE_SET_MARKERS && !cine_page_has_marker())
        NotifyBox(3000, "%s", cine_page_no_marker);
    else if (why == CINE_NEXT_LIVE_VIEW)
        NotifyBox(3000, RECORDING ? "Comes after the clip." : "Comes in a moment.");
    else if (why && why != CINE_NOT_WANTED)      /* not wanted: it is on, but on the other display */
        NotifyBox(3000, "%s", cine_reason_text(why));
}

/* A diagram that is switched on for this display and has not come after 10 s of live view: why, once. In a menu nobody waits for it. Later it
 * goes away for good reasons too, a window of Canon's for example, so then only the other reasons are told */
#define COMES_WITHIN 10000  /* ms */
static void explain_missing_diagram(uint32_t choice)
{
    static uint32_t last_choice = ~0u /* none is this: the first call begins the wait */, seen, told;
    static int since;
    const int now = get_ms_clock(), wanted = is_movie_mode() && diagram_is_on_here();
    const uint32_t shown = cine_waveform_state.shown || cine_drawn.shown;
    if (!wanted || choice != last_choice)
    {
        seen = told = 0;
        since = now;
    }
    last_choice = choice;
    if (shown)
    {
        seen = 1;
        told = 0;
    }
    if (!wanted || shown || told || !lv || gui_menu_shown())
        since = now;
    if (now - since < COMES_WITHIN)
        return;
    since = now;
    const uint32_t why = cine_waveform_status();
    if (seen && why == CINE_COVERED)
        return;
    told = 1;
    const char *const text = why == CINE_NEXT_LIVE_VIEW ? RECORDING ? "Comes after the clip." : "Open and close the menu once."
        : why == CINE_FINE || why == CINE_NOT_WANTED ? "It has not come. Off and On tries again." : cine_reason_text(why);
    NotifyBox(5000, "No diagram: %s", text);
    cine_log_write("no diagram after 10 s: %s", text);
}

/* Gives the user's markers to the part that draws them, or 0 for none. While a button switches the markers, they are passed on also when they are
 * off. */
static void pass_markers_on(void)
{
    static struct cine_marker_settings settings;
    memcpy(settings.common, cine_marker, sizeof(cine_marker));
    memcpy(settings.user[0], cine_user_1, sizeof(cine_user_1));
    memcpy(settings.user[1], cine_user_2, sizeof(cine_user_2));
    memcpy(settings.user[2], cine_user_3, sizeof(cine_user_3));
    cine_markers_want((cine_marker[MARKERS_SHOW] && cine_page_has_marker()) || button_switches(CINE_SWITCHES_MARKERS) ? &settings : 0);
}

/* From the task of the waveform, at each of its ticks: also after the settings were read, and after a change between photo and movie */
void cine_page_tick(void)
{
    const int software = !is_movie_mode() && diagram_is_on_here(), kind = valid_or_first(cine_function, CINE_KINDS - 1), vector = kind == CINE_KIND_VECTOR;
    overlay_takeover.waveform = software && kind == CINE_KIND_WAVEFORM;
    overlay_takeover.waveform_size = valid_or_first(cine_waveform_size, CINE_SIZE_FULL) != CINE_SIZE_NORMAL;
    overlay_takeover.vectorscope = software && vector;       /* it has one size */
    overlay_takeover.vectorscope_gain = valid_or_first(cine_vector_gain, CINE_GAINS - 1);
    draw_color_key();
    over_photos = cine_false_show && cine_false_photos;
    /* In a movie the page has these two itself, and false color for photos too when that is chosen */
    overlay_takeover.histogram = is_movie_mode() ? 0 : -1;
    overlay_takeover.false_color = is_movie_mode() || over_photos ? 0 : -1;
    hide_old_rows();
    if (cine_testkit_running)      /* the test says itself what it wants. Settings that it changes for a moment are not saved */
        return;
    save_when_quiet();
    const int entry = CINE_HAS_MENU && cine_menu_entry_on;
    cine_menu_want(entry, entry || cine_quick_bar || cine_quick_button || cine_scope_tap != CINE_TAP_OFF || cine_positions_are_moved());
    open_canon_style_when_free();
    watch_sides();
    for (uint32_t i = 0; i < CINE_PLACES; i++)
        cine_position[i] = cine_position_read(i);
    watch_switch();
    cine_false_color_want(valid_or_first(cine_false_show, 3) | (cine_false_photos ? CINE_IN_PHOTOS : 0) | (button_switches(CINE_SWITCHES_COLOUR)
        ? CINE_COLOURS_READY : 0), valid_or_first(cine_false_levels, CINE_LEVELS_PQ));
    pass_markers_on();
    cine_selected_line = cine_line_position_read();
    /* With the quick bar or the button a diagram can be switched on in a clip */
    const uint32_t choice = chosen_diagram();
    cine_waveform_want((cine_on_lcd || cine_on_vf ? CINE_WANT_SHOW : CINE_WANT_OFF) | (cine_quick_bar || cine_quick_button ? CINE_READY_FOR_CLIP : 0), choice,
        !cine_canons_stays);
    explain_missing_diagram(choice);
}

/* ---- what stays after power off, in ML/SETTINGS/cine.cfg: every CONFIG_INT and CONFIG_ARRAY_ELEMENT of this file. One that is missing here is lost ---- */

#define USER_SAVED(n) \
    MODULE_CONFIG(cine_user_##n##MARKER_COLOUR) \
    MODULE_CONFIG(cine_user_##n##MARKER_SIZE_BY) \
    MODULE_CONFIG(cine_user_##n##MARKER_AREA) \
    MODULE_CONFIG(cine_user_##n##MARKER_MAGNIFICATION) \
    MODULE_CONFIG(cine_user_##n##MARKER_WIDTH) \
    MODULE_CONFIG(cine_user_##n##MARKER_HEIGHT) \
    MODULE_CONFIG(cine_user_##n##MARKER_RATIO) \
    MODULE_CONFIG(cine_user_##n##MARKER_WIDE) \
    MODULE_CONFIG(cine_user_##n##MARKER_HIGH) \
    MODULE_CONFIG(cine_user_##n##MARKER_PLACE_BY) \
    MODULE_CONFIG(cine_user_##n##MARKER_X) \
    MODULE_CONFIG(cine_user_##n##MARKER_Y) \
    MODULE_CONFIG(cine_user_##n##MARKER_LEFT) \
    MODULE_CONFIG(cine_user_##n##MARKER_TOP)

#pragma GCC diagnostic push     /* MODULE_CONFIGS_END takes it back */
MODULE_CONFIGS_START()
    MODULE_CONFIG(cine_on_lcd)
    MODULE_CONFIG(cine_on_vf)
    MODULE_CONFIG(cine_function)
    MODULE_CONFIG(cine_opacity)
    MODULE_CONFIG(cine_waveform_size)
    MODULE_CONFIG(cine_waveform_left)
    MODULE_CONFIG(cine_waveform_type)
    MODULE_CONFIG(cine_waveform_gain)
    MODULE_CONFIG(cine_waveform_light)
    MODULE_CONFIG(cine_waveform_y)
    MODULE_CONFIG(cine_waveform_line)
    MODULE_CONFIG(cine_waveform_levels)
    MODULE_CONFIG(cine_vector_size)
    MODULE_CONFIG(cine_vector_left)
    MODULE_CONFIG(cine_vector_type)
    MODULE_CONFIG(cine_vector_gain)
    MODULE_CONFIG(cine_vector_lines)
    MODULE_CONFIG(cine_canons_stays)
    MODULE_CONFIG(cine_waveform_scale)
    MODULE_CONFIG(cine_vector_scale)
    MODULE_CONFIG(cine_trace_attack)
    MODULE_CONFIG(cine_trace_fade)
    MODULE_CONFIG(cine_false_show)
    MODULE_CONFIG(cine_false_levels)
    MODULE_CONFIG(cine_false_key)
    MODULE_CONFIG(cine_false_photos)
    MODULE_CONFIG(cine_unchanged_build)
    MODULE_CONFIG(false_before)
    MODULE_CONFIG(markers_before)
    MODULE_CONFIG(cine_menu_entry_on)
    MODULE_CONFIG(cine_menu_colour)
    MODULE_CONFIG(cine_quick_bar)
    MODULE_CONFIG(cine_quick_hint)
    MODULE_CONFIG(cine_quick_button)
    MODULE_CONFIG(cine_button_switches)
    MODULE_CONFIG(cine_scope_tap)
    MODULE_CONFIG(waveform_place)
    MODULE_CONFIG(vector_place)
    MODULE_CONFIG(waveform_finder)
    MODULE_CONFIG(vector_finder)
    MODULE_CONFIG(cine_markerMARKERS_SHOW)
    MODULE_CONFIG(cine_markerMARKERS_CENTER)
    MODULE_CONFIG(cine_markerMARKERS_CENTER_TYPE)
    MODULE_CONFIG(cine_markerMARKERS_HORIZONTAL)
    MODULE_CONFIG(cine_markerMARKERS_VERTICAL)
    MODULE_CONFIG(cine_markerMARKERS_GRID)
    MODULE_CONFIG(cine_markerMARKERS_ASPECT)
    MODULE_CONFIG(cine_markerMARKERS_RATIO)
    MODULE_CONFIG(cine_markerMARKERS_WIDE)
    MODULE_CONFIG(cine_markerMARKERS_HIGH)
    MODULE_CONFIG(cine_markerMARKERS_SAFE)
    MODULE_CONFIG(cine_markerMARKERS_BASIS)
    MODULE_CONFIG(cine_markerMARKERS_PERCENT)
    USER_SAVED(1)
    USER_SAVED(2)
    USER_SAVED(3)
MODULE_CONFIGS_END()

#ifdef CONFIG_CINE_SELFTEST
/* The Cine self-test changes some settings for a moment. Meanwhile the settings file gets the user's value: what was saved from "from" is saved from
 * "to" now */
void cine_page_config_redirect(const int *from, int *to)
{
    for (const module_config_t *c = __module_config_cine; c->name; c++)
        if (c->ref->value == from)
        {
            ((struct config_var *)c->ref)->value = to;
            return;
        }
}
#endif
