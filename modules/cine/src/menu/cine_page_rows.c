/* The rows of the page "Cine" in Magic Lantern's menu: names, values, help, and why a row has no effect now. What they set is in cine_page.c. */
#include "dryos.h"
#include "bmp.h"
#include "menu.h"
#include "property.h"
#include "lens.h"
#include "zebra.h"
#include "cine_ml.h"
#include "cine_waveform.h"
#include "cine_markers.h"
#include "cine_menu_hooks.h"
#include "cine_menu_settings.h"
#include "cine_quick.h"
#include "cine_testkit.h"
#include "cine_page.h"

/* "WFM: LCD" and "WFM: VF". What stands in the way belongs to the row of the display in use */
static MENU_UPDATE_FUNC(display_update)
{
    const int *row = entry->priv;
    if (!*row || row != (*(volatile uint32_t *)CINE_DISPLAY ? &cine_on_vf : &cine_on_lcd))
        return;
    if (!is_movie_mode())
    {
        if (cine_function >= CINE_KIND_HISTOGRAM)
            MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "Histogram and CIE Diagram: movie mode only.");
        else if (!get_global_draw_setting())
            MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "Photo mode: Magic Lantern's own diagram, needs Global Draw.");
        else
            MENU_SET_WARNING(MENU_WARN_INFO, "Photo mode: Magic Lantern's own, only on the empty INFO page.");
        return;
    }
    const uint32_t why = cine_waveform_status();
    if (why == CINE_NEXT_LIVE_VIEW || why == CINE_NOT_WANTED)    /* not wanted: the task has not seen the row yet */
        MENU_SET_WARNING(MENU_WARN_INFO, "%s", cine_reason_text(CINE_NEXT_LIVE_VIEW));
    else if (why != CINE_FINE)
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "%s", cine_reason_text(why));
}

/* 1: Magic Lantern's own diagrams, in photo mode, do not have this row. It is gray then, with the reason */
static int gray_in_photo_mode(const struct menu_entry *entry, struct menu_display_info *info)
{
    if (is_movie_mode())
        return 0;
    MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "Movie mode only: Magic Lantern's own diagram has no such choice.");
    return 1;
}

/* Rows of the diagrams that need nothing but the movie mode. */
static MENU_UPDATE_FUNC(movie_only_update)
{
    gray_in_photo_mode(entry, info);
}

/* The histogram and the CIE diagram have a look of their own */
static MENU_UPDATE_FUNC(counted_only_update)
{
    if (!gray_in_photo_mode(entry, info) && cine_function >= CINE_KIND_HISTOGRAM)
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "Not available for Histogram and CIE Diagram.");
}

/* What was chosen for the waveform or for the vectorscope has no effect while the processor makes the diagram */
static int gray_when_drawn(const struct menu_entry *entry, struct menu_display_info *info, const char *name)
{
    if (cine_function < CINE_KIND_HISTOGRAM)
        return 0;
    MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "Needs WFM Function: %s.", name);
    return 1;
}

/* "Waveform Gain": gray in photo mode, and for a diagram that the processor draws. */
static MENU_UPDATE_FUNC(waveform_gain_update)
{
    if (!gray_in_photo_mode(entry, info))
        gray_when_drawn(entry, info, "Waveform Monitor");
}

/* "Vectorscope Gain": gray for a diagram that the processor draws. */
static MENU_UPDATE_FUNC(vector_gain_update)
{
    if (is_movie_mode())        /* Magic Lantern's own vectorscope has this gain too */
        gray_when_drawn(entry, info, "Vectorscope");
}

/* "Vectorscope Size": gray while the gain 4x allows only Normal. */
static MENU_UPDATE_FUNC(vector_size_update)
{
    if (!gray_in_photo_mode(entry, info) && cine_vector_size && cine_setting_allowed_count(CINE_SET_VECTOR_SIZE) == 1)
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "Vectorscope Gain 4x has only Normal.");
}

/* "Waveform Position": gray for Fullscreen, which has no side. */
static MENU_UPDATE_FUNC(waveform_place_update)
{
    if (!gray_in_photo_mode(entry, info) && cine_waveform_size == CINE_SIZE_FULL)
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "Fullscreen stands in the middle.");
}

/* "Vectorscope Position": the same. */
static MENU_UPDATE_FUNC(vector_place_update)
{
    if (!gray_in_photo_mode(entry, info) && cine_setting_read(CINE_SET_VECTOR_SIZE) == CINE_FULLSCREEN)
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "Fullscreen stands in the middle.");
}

/* "Y Position", the lowest level of the waveform: gray with Gain 1x, which shows all levels. With 2x a high start is cut, and the row says so. */
static MENU_UPDATE_FUNC(waveform_y_update)
{
    if (gray_in_photo_mode(entry, info) || gray_when_drawn(entry, info, "Waveform Monitor"))
        return;
    if (!cine_waveform_gain)
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "Gain 1x shows all levels.");
    else if (cine_waveform_gain == 1 && cine_waveform_y > (int)CINE_Y_TWICE_MOST)
        MENU_SET_WARNING(MENU_WARN_ADVICE, "Only with Gain 4x. 2x begins at 50%s at most.", "%");
}

/* "Select Line": shows the number of the line and how many there are. Gray without the type Select Line. */
static MENU_UPDATE_FUNC(select_line_update)
{
    MENU_SET_VALUE("%d of %d", cine_line_read(), cine_waveform_state.height ? cine_waveform_state.height : CINE_LINES);
    if (!gray_in_photo_mode(entry, info) && !gray_when_drawn(entry, info, "Waveform Monitor") && cine_waveform_type != CINE_TYPE_ONE_LINE)
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "Needs Waveform Type: Select Line.");
}

/* "Reset Position": gray while every diagram stands at its side. */
static MENU_UPDATE_FUNC(reset_update)
{
    if (!cine_positions_are_moved())
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "No diagram has been moved.");
}

/* SET on "Reset Position": all diagrams go back to their sides. */
static MENU_SELECT_FUNC(reset_positions_select)
{
    cine_positions_reset();
    config_dirty = 1;
}

static struct menu_entry waveform_settings[] =
{
    {
        .name    = "Waveform Size",
        .priv    = &cine_waveform_size,
        .max     = CINE_SIZE_FULL,
        .choices = CHOICES("Normal", "2x", "Fullscreen"),
        .icon_type = IT_SIZE,
        .help    = "2x: twice as wide and high. Fullscreen: over the whole picture.",
        .help2   = "Photo mode has two sizes, Fullscreen is 2x there.",
    },
    {
        .name    = "Waveform Position",
        .priv    = &cine_waveform_left,
        .max     = 1,
        .choices = CHOICES("Right", "Left"),
        .icon_type = IT_DICE,
        .update  = waveform_place_update,
        .help    = "Side of the picture where the waveform stands.",
    },
    {
        .name    = "Waveform Type",
        .priv    = &cine_waveform_type,
        .max     = CINE_TYPES - 1,
        .choices = CHOICES("Line", "Line+Spot", "Select Line", "RGB", "YPbPr"),
        .icon_type = IT_DICE,
        .update  = movie_only_update,
        .help    = "Brightness of the picture from left to right.\n"
                   "Line, and in red a square in the middle of the picture.\n"
                   "Only one line of the picture, see the row Select Line.\n"
                   "Red, green and blue side by side.\n"
                   "Brightness, blue and red difference side by side.",
    },
    {
        .name    = "Waveform Gain",
        .priv    = &cine_waveform_gain,
        .max     = CINE_GAINS - 1,
        .choices = CHOICES("1x", "2x", "4x"),
        .icon_type = IT_DICE,
        .update  = waveform_gain_update,
        .help    = "1x: all levels.\n2x: half of the levels, twice as high.\n4x: a quarter of the levels, four times as high.",
        .help2   = "Which part of the levels: row Y Position.",
    },
    {
        .name    = "Vertical Scale for HDR",
        .priv    = &cine_waveform_light,
        .max     = 1,
        .choices = CHOICES("IRE", "PQ/HLG"),
        .icon_type = IT_DICE,
        .update  = movie_only_update,
        .help    = "Numbers of the scale in an HDR PQ movie.",
        .help2   = "IRE: percent of the signal.\nPQ/HLG: light in cd/m2. Other movies keep percent.",
    },
    {
        .name    = "Y Position",
        .priv    = &cine_waveform_y,
        .max     = 6,
        .choices = CHOICES("0%", "15%", "30%", "45%", "50%", "60%", "75%"),
        .icon_type = IT_DICE,
        .update  = waveform_y_update,
        .help    = "Gain 2x and 4x: the level at the lower edge of the waveform.",
        .help2   = "60% and 75% only with Gain 4x.",
    },
    {
        .name    = "Select Line",
        .priv    = &cine_waveform_line,
        .max     = CINE_LINES - 1,
        .icon_type = IT_PERCENT,
        .update  = select_line_update,
        .help    = "The line of the picture for Waveform Type Select Line,",
        .help2   = "from the upper edge on.",
    },
    {
        .name    = "Waveform Scale",
        .priv    = &cine_waveform_scale,
        .max     = 1,
        .update  = movie_only_update,
        .help    = "Lines with numbers at 0, 25, 50, 75, 100 percent, closer with Gain.",
    },
    MENU_EOL,
};

static struct menu_entry vectorscope_settings[] =
{
    {
        .name    = "Vectorscope Size",
        .priv    = &cine_vector_size,
        .max     = CINE_SIZE_FULL,
        .choices = CHOICES("Normal", "2x", "Fullscreen"),
        .icon_type = IT_SIZE,
        .update  = vector_size_update,
        .help    = "2x: twice as wide and high. Fullscreen: this, in the middle.",
        .help2   = "Also for the CIE diagram. Not with Vectorscope Gain 4x.",
    },
    {
        .name    = "Vectorscope Position",
        .priv    = &cine_vector_left,
        .max     = 1,
        .choices = CHOICES("Right", "Left"),
        .icon_type = IT_DICE,
        .update  = vector_place_update,
        .help    = "Side of the picture where the vectorscope stands.",
    },
    {
        .name    = "Vectorscope Type",
        .priv    = &cine_vector_type,
        .max     = 1,
        .choices = CHOICES("Normal", "Spot"),
        .icon_type = IT_DICE,
        .update  = movie_only_update,
        .help    = "Spot: in red also the colors of a square in the middle.",
    },
    {
        .name    = "Vectorscope Gain",
        .priv    = &cine_vector_gain,
        .max     = CINE_GAINS - 1,
        .choices = CHOICES("1x", "2x", "4x"),
        .icon_type = IT_DICE,
        .update  = vector_gain_update,
        .help    = "2x, 4x: the middle of the diagram larger, for weak colors.",
        .help2   = "4x: only with the size Normal.",
    },
    {
        .name    = "Vectorscope Scale",
        .priv    = &cine_vector_scale,
        .max     = 1,
        .update  = movie_only_update,
        .help    = "Cross and boxes of the colors. CIE Diagram: both axes.",
    },
    MENU_EOL,
};

static struct menu_entry extended_settings[] =
{
    {
        .name    = "Waveform Lines",
        .priv    = &cine_waveform_levels,
        .max     = 3,
        .choices = CHOICES("Off", "Zebra", "Clipping", "Clipping + Zebra"),
        .update  = counted_only_update,
        .help    = "Zebra: long dashes where the levels of Canon's zebra begin.",
        .help2   = "Clipping: a whole line at the highest level of this movie.",
    },
    {
        .name    = "Trace: Attack",
        .priv    = &cine_trace_attack,
        .max     = 2,
        .choices = CHOICES("Normal", "High", "Max"),
        .icon_type = IT_DICE,
        .update  = counted_only_update,
        .help    = "High, Max: weak parts of the diagram are brighter.",
    },
    {
        .name    = "Trace: Persistence",
        .priv    = &cine_trace_fade,
        .max     = 2,
        .choices = CHOICES("Off", "Short", "Long"),
        .update  = counted_only_update,
        .help    = "The diagram fades instead of going out at once,",
        .help2   = "so a short flash can be seen.",
    },
    {
        .name    = "Vectorscope Lines",
        .priv    = &cine_vector_lines,
        .max     = 1,
        .update  = movie_only_update,
        .help    = "A circle for strong colors, and the line of skin tones.",
    },
    {
        .name    = "Canon Histogram",
        .priv    = &cine_canons_stays,
        .max     = 1,
        .choices = CHOICES("Smart Hide", "Show"),
        .icon_type = IT_DICE,
        .update  = movie_only_update,
        .help    = "Canon's own histogram, on the INFO pages that have it.",
        .help2   = "Smart Hide: hidden only where a diagram covers it.",
    },
    {
        .name    = "Reset Position",
        .select  = reset_positions_select,
        .icon_type = IT_ACTION,
        .update  = reset_update,
        .help    = "Puts a diagram that was moved back to its place.",
    },
    MENU_EOL,
};

/* ---- the Canon-style menu, the quick row, button and touch ---- */

/* "Canon-Style Menu": says why the entry in Canon's menu is not there yet, or cannot be. */
static MENU_UPDATE_FUNC(canon_menu_update)
{
    const uint32_t why = cine_menu_status();
    if (!cine_menu_entry_on)
        return;
    if (why == CINE_NEXT_LIVE_VIEW)
        MENU_SET_WARNING(MENU_WARN_INFO, "Comes a moment after this menu was opened.");
    else if (why != CINE_FINE)
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "%s", cine_reason_text(why));
}

/* "Open Canon-Style Menu": gray while it cannot open, with the reason. */
static MENU_UPDATE_FUNC(open_page_update)
{
    const uint32_t why = cine_menu_status();
    if (!cine_menu_entry_on)
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "Needs Canon-Style Menu: ON.");
    else if (why == CINE_NEXT_LIVE_VIEW)
        MENU_SET_WARNING(MENU_WARN_INFO, "Comes a moment after this menu was opened.");
    else if (why != CINE_FINE)
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "%s", cine_reason_text(why));
}

/* SET on that row: closes Magic Lantern's menu, and the Canon-style menu opens as soon as the live view is back. */
static MENU_SELECT_FUNC(open_canon_style_select)
{
    if (!cine_menu_entry_on || !cine_menu_is_hooked())
        return;
    cine_page_canon_style_request();
    gui_stop_menu();
}

/* Shows what Memory Check has found so far. */
static MENU_UPDATE_FUNC(memory_update)
{
    MENU_SET_VALUE("%s", cine_memory_state_text());
}

/* Rows of the quick row: gray in photo mode, or when Canon's program is not the known one. */
static MENU_UPDATE_FUNC(quick_update)
{
    if (cine_menu_status() == CINE_OTHER_PROGRAM)
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "%s", cine_reason_text(CINE_OTHER_PROGRAM));
    else
        gray_in_photo_mode(entry, info);
}

/* The button works in photo mode too: for the markers, and for false color when that is on for photos */
static MENU_UPDATE_FUNC(which_button_update)
{
    if (is_movie_mode() || cine_button_switches < CINE_SWITCHES_COLOUR || cine_menu_status() == CINE_OTHER_PROGRAM)
        quick_update(entry, info);
    else if (cine_button_switches == CINE_SWITCHES_COLOUR && !cine_false_photos)
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "Photo mode: needs False Color, Photo mode: ON.");
}

/* "Button Switches": gray while no button is chosen. */
static MENU_UPDATE_FUNC(button_update)
{
    if (!cine_quick_button)
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "Needs Button: DOF, Magnify or SET.");
    else
        which_button_update(entry, info);
}

/* "Viewfinder Hint": gray when the button does not open the Quick Bar. */
static MENU_UPDATE_FUNC(hint_update)
{
    if (!cine_quick_button || cine_button_switches != CINE_SWITCHES_BAR)
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "Needs a Button, and Button Switches: Quick Bar.");
    else
        quick_update(entry, info);
}

/* "Menu Color": gray without the Canon-style menu. */
static MENU_UPDATE_FUNC(menu_colour_update)
{
    if (!cine_menu_entry_on)
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "Needs Canon-Style Menu: ON.");
}

static struct menu_entry touch_settings[] =
{
    {
        .name    = "Canon-Style Menu",
        .priv    = &cine_menu_entry_on,
        .max     = 1,
        .shidden = !CINE_HAS_MENU,
        .update  = canon_menu_update,
        .help    = "Canon's menu, tab Setup: Battery info. becomes",
        .help2   = "Assistance Functions, with these settings. OFF: Battery info.",
    },
    {
        .name    = "Button",
        .priv    = &cine_quick_button,
        .max     = CINE_BUTTON_SET,
        .choices = CHOICES("Off", "DOF Preview", "Magnify", "SET"),
        .icon_type = IT_DICE_OFF,
        .update  = which_button_update,
        .help    = "Held for one second over the live picture. A short press stays",
        .help2   = "Canon's. Photo mode: only for False Color and Markers.",
    },
    {
        .name    = "Button Switches",
        .priv    = &cine_button_switches,
        .max     = CINE_SWITCHES_MARKERS,
        .choices = CHOICES("WFM: LCD/VF", "WFM: LCD", "WFM: VF", "Quick Bar", "False Color", "Markers"),
        .icon_type = IT_DICE,
        .update  = button_update,
        .help    = "The diagram on both displays: off, and on again.\nThe diagram on the rear screen: off, and on again.\n"
                   "The diagram in the viewfinder: off, and on again.\nIn the viewfinder the way to the quick bar: a dial goes along,\n"
                   "False color: off, and back on the displays it was on. In photo\nAll markers: off, and back on the displays they were on. In",
        .help2   = " \n \n \nand SET chooses.\nmode too, when False Color, Photo mode is ON.\nphoto mode too.",
    },
    {
        .name    = "Tap on Scope",
        .priv    = &cine_scope_tap,
        .max     = CINE_TAP_OFF,
        .choices = CHOICES("Normal/2x", "Norm./2x/Full", "Off"),
        .icon_type = IT_DICE,
        .update  = quick_update,
        .help    = "A tap on the diagram on the rear screen changes its size.",
    },
    {
        .name    = "Quick Bar",
        .priv    = &cine_quick_bar,
        .max     = 1,
        .update  = quick_update,
        .help    = "A small button at the lower edge of the rear screen. It opens",
        .help2   = "a row with the most used settings, in standby and while recording.",
    },
    {
        .name    = "Viewfinder Hint",
        .priv    = &cine_quick_hint,
        .max     = 1,
        .update  = hint_update,
        .help    = "Says for a moment in the viewfinder which button opens the row.",
    },
    {
        .name    = "Menu Color",
        .priv    = &cine_menu_colour,
        .max     = CINE_MENU_COLOURS - 1,
        .choices = CHOICES("Cine Orange", "Red", "Magenta", "Blue", "Purple", "Yellow", "Green"),
        .icon_type = IT_DICE,
        .shidden = !CINE_HAS_MENU,
        .update  = menu_colour_update,
        .help    = "Color of the Canon-style menu.",
    },
    MENU_EOL,
};

/* ---- false color ---- */

#define SHOW_ON CHOICES("Off", "LCD", "VF", "LCD+VF")

/* "Show on" of false color: says why the colors are not seen, when they are on. */
static MENU_UPDATE_FUNC(false_show_update)
{
    if (!cine_false_show)
        return;
    const uint32_t why = cine_false_color_status();
    if (why == CINE_NEXT_LIVE_VIEW)
        MENU_SET_WARNING(MENU_WARN_INFO, "%s", cine_reason_text(why));
    else if (why != CINE_FINE && why != CINE_NOT_WANTED)
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "%s", cine_reason_text(why));
}

/* The other rows of false color: gray while it is shown nowhere. */
static MENU_UPDATE_FUNC(false_update)
{
    if (!cine_false_show)
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "Set Show on to LCD or VF first.");
}

static struct menu_entry false_color_settings[] =
{
    {
        .name    = "Show on",
        .priv    = &cine_false_show,
        .max     = 3,
        .choices = SHOW_ON,
        .icon_type = IT_DICE_OFF,
        .update  = false_show_update,
        .help    = "Movies, also during a clip: painted by the display itself.",
        .help2   = "Photo mode has Magic Lantern's own one: page Overlay, False color.",
    },
    {
        .name    = "Photo mode",
        .priv    = &cine_false_photos,
        .max     = 1,
        .update  = false_update,
        .help    = "On: also over the live view for photos. The photo does not get it.",
        .help2   = "It shows the exposure only while Canon's exposure simulation is on.",
    },
    {
        .name    = "Levels",
        .priv    = &cine_false_levels,
        .max     = CINE_LEVELS_PQ,
        .choices = CHOICES("Auto", "Standard", "Canon Log 3", "HDR PQ"),
        .icon_type = IT_DICE,
        .update  = false_update,
        .help    = "Which brightness gets which color.\nLevels for a normal movie.\nLevels for a movie in Canon Log 3.\nLevels for a movie in HDR PQ.",
        .help2   = "Auto: as the movie is recorded.",
    },
    {
        .name    = "Color Key",
        .priv    = &cine_false_key,
        .max     = 1,
        .update  = false_update,
        .help    = "The names of the colors at the upper left. Pink: one stop above",
        .help2   = "18% gray. It is not in the file.",
    },
    MENU_EOL,
};

/* ---- markers ---- */

#define COLORS "Off", "Yellow", "Blue", "Green", "Red", "Black", "Gray", "White"
#define RATIOS CHOICES("4:3", "13:9", "14:9", "16:9", "1.375:1", "1.66:1", "1.75:1", "1.85:1", "1.90:1", "2.35:1", "2.39:1", "9:16", \
                       "4:5", "2:1", "1:1", "Custom")

/* A row for the setting i that needs something else first. need: 1 when that is there */
#define NEEDS(name, need, text) \
    static MENU_UPDATE_FUNC(name) \
    { \
        if (!(need)) \
            MENU_SET_WARNING(MENU_WARN_NOT_WORKING, text); \
    }
/* The same for a ratio, which is kept in hundredths */
#define NEEDS_HUNDREDTHS(name, need, text) \
    static MENU_UPDATE_FUNC(name) \
    { \
        MENU_SET_VALUE("%d.%02d", MENU_CURRENT_VALUE / 100, MENU_CURRENT_VALUE % 100); \
        if (!(need)) \
            MENU_SET_WARNING(MENU_WARN_NOT_WORKING, text); \
    }

/* "Markers: Show on": says why no marker is seen, when they are on. */
static MENU_UPDATE_FUNC(marker_show_update)
{
    if (!cine_marker[MARKERS_SHOW])
        return;
    const uint32_t why = cine_markers_status();
    if (!cine_page_has_marker())
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "%s", cine_page_no_marker);
    else if (why == CINE_NEXT_LIVE_VIEW)
        MENU_SET_WARNING(MENU_WARN_INFO, "%s", cine_reason_text(why));
    else if (why != CINE_FINE)
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING, "%s", cine_reason_text(why));
}

NEEDS(center_update, cine_marker[MARKERS_CENTER], "Set Center Marker to a color first.")
/* The two shades that Canon does not have itself (cine_markers.c) */
static MENU_UPDATE_FUNC(mask_update)
{
    const int value = *(int *)entry->priv;
    if ((value == MARKER_MASK_75 || value == MARKER_MASK_25) && cine_markers.masks > 1)
        MENU_SET_WARNING(MENU_WARN_ADVICE, "Canon uses the place of this shade: 50%s is shown.", "%");
}

/* Sizes are even, so that a frame has a middle */
static void choose_even_width(void *priv, int delta)
{
    int half = *(int *)priv / 2;
    menu_numeric_toggle(&half, delta, 1, 1024);
    *(int *)priv = 2 * half;
}
/* "Height" of a user marker: goes in steps of 2, because a marker has an even height. priv: the setting. delta: which way. */
static void choose_even_height(void *priv, int delta)
{
    int half = *(int *)priv / 2;
    menu_numeric_toggle(&half, delta, 1, 540);
    *(int *)priv = 2 * half;
}

NEEDS(aspect_update, cine_marker[MARKERS_ASPECT], "Set Aspect Marker first.")
NEEDS(safe_update,   cine_marker[MARKERS_SAFE],   "Set Safe Area Marker first.")
NEEDS(basis_update,  cine_marker[MARKERS_SAFE] && cine_marker[MARKERS_ASPECT], "Needs a Safe Area Marker and an Aspect Marker.")
NEEDS_HUNDREDTHS(custom_update, cine_marker[MARKERS_ASPECT] && cine_marker[MARKERS_RATIO] == MARKER_CUSTOM, "Needs Marker Aspect Ratio: Custom.")

#define MARKER_LINE(text, setting, what) \
    { \
        .name    = text, \
        .priv    = &cine_marker[setting], \
        .max     = MARKER_WHITE, \
        .choices = CHOICES(COLORS), \
        .icon_type = IT_DICE_OFF, \
        .help    = what, \
    }

static struct menu_entry center_settings[] =
{
    MARKER_LINE("Center Color", MARKERS_CENTER, "A cross or a dot in the middle of the picture."),
    {
        .name    = "Center Type",
        .priv    = &cine_marker[MARKERS_CENTER_TYPE],
        .max     = MARKER_DOT_2,
        .choices = CHOICES("Cross 1", "Cross 2", "Dot 1", "Dot 2"),
        .icon_type = IT_DICE,
        .update  = center_update,
        .help    = "A whole cross.\nA cross with an open middle.\nA small dot.\nA larger dot.",
    },
    MENU_EOL,
};

static struct menu_entry frame_settings[] =
{
    {
        .name    = "Aspect Marker",
        .priv    = &cine_marker[MARKERS_ASPECT],
        .max     = MARKER_MASK_25,
        .choices = CHOICES(COLORS, "Mask 100%", "Mask 75%", "Mask 50%", "Mask 25%"),
        .icon_type = IT_DICE_OFF,
        .update  = mask_update,
        .help    = "What another aspect ratio would show of the picture.",
        .help2   = "Mask: the rest is dark, by so much.",
    },
    {
        .name    = "Marker Aspect Ratio",
        .priv    = &cine_marker[MARKERS_RATIO],
        .max     = MARKER_CUSTOM,
        .choices = RATIOS,
        .icon_type = IT_DICE,
        .update  = aspect_update,
        .help    = "The ratio of the picture itself shows nothing.",
    },
    {
        .name    = "Custom Ratio W",
        .priv    = &cine_marker[MARKERS_WIDE],
        .min     = 1,
        .max     = 999,
        .icon_type = IT_PERCENT,
        .update  = custom_update,
        .help    = "Width of the custom ratio.",
    },
    {
        .name    = "Custom Ratio H",
        .priv    = &cine_marker[MARKERS_HIGH],
        .min     = 1,
        .max     = 999,
        .icon_type = IT_PERCENT,
        .update  = custom_update,
        .help    = "Height of the custom ratio.",
    },
    {
        .name    = "Safe Area Marker",
        .priv    = &cine_marker[MARKERS_SAFE],
        .max     = MARKER_MASK_25,
        .choices = CHOICES(COLORS, "Mask 100%", "Mask 75%", "Mask 50%", "Mask 25%"),
        .icon_type = IT_DICE_OFF,
        .update  = mask_update,
        .help    = "The part of the picture that every screen shows.",
        .help2   = "Mask: the rest is dark, by so much.",
    },
    {
        .name    = "Basis for Safe Area",
        .priv    = &cine_marker[MARKERS_BASIS],
        .max     = 1,
        .choices = CHOICES("Whole Picture", "Aspect Marker"),
        .icon_type = IT_DICE,
        .update  = basis_update,
        .help    = "A part of the whole picture.\nA part of what the aspect marker shows.",
    },
    {
        .name    = "Marker Safe Area %",
        .priv    = &cine_marker[MARKERS_PERCENT],
        .max     = MARKER_AREA_95,
        .choices = CHOICES("80% (Side Length)", "88% (Side Length)", "90% (Side Length)", "93% (Side Length)", "95% (Side Length)",
                           "80% (Area)", "90% (Area)", "92.5% (Area)", "95% (Area)"),
        .icon_type = IT_DICE,
        .update  = safe_update,
        .help    = "How large the safe area is: of each side, or of the area.",
    },
    MENU_EOL,
};

/* A frame of the user. A later one can take its area and its place from one before it, so the lists differ */
#define USER_MARKER(n, areas, places) \
    NEEDS(pixel_update_##n, cine_user_##n[MARKER_SIZE_BY] == MARKER_PIXEL, "Needs Size by: Pixel.") \
    NEEDS(magnify_update_##n, cine_user_##n[MARKER_SIZE_BY] == MARKER_AREA_MAGNIFIED, "Needs Size by: Ref. Area & Magn. Ratio.") \
    NEEDS(area_update_##n, cine_user_##n[MARKER_SIZE_BY] != MARKER_PIXEL, "Needs Size by: a Ref. Area.") \
    NEEDS(ratio_update_##n, cine_user_##n[MARKER_SIZE_BY] == MARKER_AREA_RATIO, "Needs Size by: Ref. Area & Aspect Ratio.") \
    NEEDS_HUNDREDTHS(custom_update_##n, cine_user_##n[MARKER_SIZE_BY] == MARKER_AREA_RATIO && cine_user_##n[MARKER_RATIO] == MARKER_CUSTOM, \
        "Needs Aspect Ratio: Custom.") \
    NEEDS(center_update_##n, cine_user_##n[MARKER_PLACE_BY] == MARKER_CENTER, "Needs Position by: Center Coordinates.") \
    NEEDS(corner_update_##n, cine_user_##n[MARKER_PLACE_BY] == MARKER_UPPER_LEFT, "Needs Position by: Upper-left Coordinates.") \
    static struct menu_entry user_settings_##n[] = \
    { \
        { .name = "Color", .priv = &cine_user_##n[MARKER_COLOUR], .max = MARKER_WHITE, .choices = CHOICES(COLORS), .icon_type = IT_DICE_OFF, \
          .help = "A frame of your own over the picture." }, \
        { .name = "Size by", .priv = &cine_user_##n[MARKER_SIZE_BY], .max = MARKER_AREA_MAGNIFIED, .icon_type = IT_DICE, \
          .choices = CHOICES("Pixel", "Ref. Area & Aspect Ratio", "Ref. Area & Magn. Ratio"), \
          .help = "Width and height.\nThe largest frame of a ratio in an area.\nAn area, larger or smaller." }, \
        { .name = "Width", .priv = &cine_user_##n[MARKER_WIDTH], .select = choose_even_width, .min = 2, .max = 2048, .icon_type = IT_PERCENT, .update = pixel_update_##n, \
          .help = "In points of a picture 1080 lines high. Even numbers." }, \
        { .name = "Height", .priv = &cine_user_##n[MARKER_HEIGHT], .select = choose_even_height, .min = 2, .max = 1080, .icon_type = IT_PERCENT, .update = pixel_update_##n, \
          .help = "In points of a picture 1080 lines high. Even numbers." }, \
        { .name = "Magnification", .priv = &cine_user_##n[MARKER_MAGNIFICATION], .min = 50, .max = 150, .unit = UNIT_PERCENT, .icon_type = IT_PERCENT, \
          .update = magnify_update_##n, .help = "Size in percent of the reference area." }, \
        { .name = "Reference Area", .priv = &cine_user_##n[MARKER_AREA], .max = MARKER_WHOLE + n - 1, .icon_type = IT_DICE, .choices = areas, \
          .update = area_update_##n, .help = "The area that the size is taken from." }, \
        { .name = "Aspect Ratio", .priv = &cine_user_##n[MARKER_RATIO], .max = MARKER_CUSTOM, .icon_type = IT_DICE, .choices = RATIOS, \
          .update = ratio_update_##n, .help = "Width to height of the frame." }, \
        { .name = "Custom Ratio W", .priv = &cine_user_##n[MARKER_WIDE], .min = 1, .max = 999, .icon_type = IT_PERCENT, .update = custom_update_##n, \
          .help = "Width of the custom ratio." }, \
        { .name = "Custom Ratio H", .priv = &cine_user_##n[MARKER_HIGH], .min = 1, .max = 999, .icon_type = IT_PERCENT, .update = custom_update_##n, \
          .help = "Height of the custom ratio." }, \
        { .name = "Position by", .priv = &cine_user_##n[MARKER_PLACE_BY], .max = MARKER_UPPER_LEFT + n - 1, .icon_type = IT_DICE, .choices = places, \
          .help = "What the position counts from." }, \
        { .name = "Horizontal", .priv = &cine_user_##n[MARKER_X], .min = -1024, .max = 1024, .icon_type = IT_PERCENT_OFF, .update = center_update_##n, \
          .help = "Middle of the frame, from the middle of the picture to the right." }, \
        { .name = "Vertical", .priv = &cine_user_##n[MARKER_Y], .min = -540, .max = 540, .icon_type = IT_PERCENT_OFF, .update = center_update_##n, \
          .help = "Middle of the frame, from the middle of the picture upwards." }, \
        { .name = "Left Edge", .priv = &cine_user_##n[MARKER_LEFT], .max = 2048, .icon_type = IT_PERCENT, .update = corner_update_##n, \
          .help = "Left edge of the frame, from the left edge of the picture." }, \
        { .name = "Upper Edge", .priv = &cine_user_##n[MARKER_TOP], .max = 1080, .icon_type = IT_PERCENT, .update = corner_update_##n, \
          .help = "Upper edge of the frame, from the upper edge of the picture." }, \
        MENU_EOL, \
    };
USER_MARKER(1, CHOICES("Whole Picture"), CHOICES("Center Coordinates", "Upper-left Coordinates"))
USER_MARKER(2, CHOICES("Whole Picture", "User Marker 1"), CHOICES("Center Coordinates", "Upper-left Coordinates", "Centering (Marker 1)"))
USER_MARKER(3, CHOICES("Whole Picture", "User Marker 1", "User Marker 2"),
    CHOICES("Center Coordinates", "Upper-left Coordinates", "Centering (Marker 1)", "Centering (Marker 2)"))

#define SUBMENU(text, rows, what) { .name = text, .select = menu_open_submenu, .children = rows, .help = what }

static struct menu_entry marker_settings[] =
{
    {
        .name    = "Markers: Show on",
        .priv    = &cine_marker[MARKERS_SHOW],
        .max     = 3,
        .choices = SHOW_ON,
        .icon_type = IT_DICE_OFF,
        .update  = marker_show_update,
        .help    = "Photos and movies, also during a clip. They are not in the file.",
    },
    SUBMENU("Center Marker", center_settings, "A cross or a dot in the middle."),
    MARKER_LINE("Horizontal Marker", MARKERS_HORIZONTAL, "A line through the middle, from left to right."),
    MARKER_LINE("Vertical Marker", MARKERS_VERTICAL, "A line through the middle, from top to bottom."),
    MARKER_LINE("Grid Marker", MARKERS_GRID, "Lines that divide the picture into thirds."),
    SUBMENU("Frames and Masks", frame_settings, "Another aspect ratio, and the safe area."),
    SUBMENU("User Marker 1", user_settings_1, "A frame of your own: color, size and place."),
    SUBMENU("User Marker 2", user_settings_2, "A frame of your own: color, size and place."),
    SUBMENU("User Marker 3", user_settings_3, "A frame of your own: color, size and place."),
    MENU_EOL,
};

static struct menu_entry cine_menus[] =
{
    {
        .name    = "WFM: LCD",
        .priv    = &cine_on_lcd,
        .max     = 1,
        .update  = display_update,
        .help    = "Shows the diagram on the rear screen, also in playback.",
        .help2   = "Movies: counted by the camera's own chip, on every picture.",
    },
    {
        .name    = "WFM: VF",
        .priv    = &cine_on_vf,
        .max     = 1,
        .update  = display_update,
        .help    = "Shows the diagram in the viewfinder.",
        .help2   = "Movies: counted by the camera's own chip, on every picture.",
    },
    {
        .name    = "WFM Opacity Level",
        .priv    = &cine_opacity,
        .max     = 5,
        .choices = CHOICES("Standard (60%)", "100%", "80%", "60%", "40%", "20%"),
        .icon_type = IT_DICE,
        .update  = movie_only_update,
        .help    = "How much the diagram hides of the picture behind it.",
    },
    {
        .name    = "WFM Function",
        .priv    = &cine_function,
        .max     = CINE_KINDS - 1,
        .choices = CHOICES("Waveform Monitor", "Vectorscope", "Histogram", "CIE Diagram"),
        .icon_type = IT_DICE,
        .help    = "Brightness of the picture from left to right.\n"
                   "Colors of the picture: hue around, strength from the middle out.\n"
                   "How often each brightness is there. Kind: Canon's Histogram disp.\n"
                   "Colors in the CIE 1931 diagram, with BT.709 and BT.2020 in red.",
        .help2   = "One diagram at a time.\nOne diagram at a time.\n"
                   "Size and position: Waveform Settings.\n"
                   "Position: Vectorscope Settings.",
    },
    {
        .name    = "Waveform Settings",
        .select  = menu_open_submenu,
        .children = waveform_settings,
        .help    = "Size, position, type, gain and scale of the waveform.",
    },
    {
        .name    = "Vectorscope Settings",
        .select  = menu_open_submenu,
        .children = vectorscope_settings,
        .help    = "Position, type and gain of the vectorscope.",
    },
    {
        .name    = "Extended Settings",
        .select  = menu_open_submenu,
        .children = extended_settings,
        .help    = "Lines in the waveform, brighter and fading trace, scale.",
    },
    SUBMENU("Button and Touch", touch_settings, CINE_HAS_MENU ? "Canon-style menu, quick bar, a button, touch." : "Quick bar, a button, touch."),
    SUBMENU("False Color", false_color_settings, "The picture painted by exposure: black, low, 18%, +1, high, clip."),
    SUBMENU("Markers", marker_settings, "Center, grid, aspect ratio, safe area and frames of your own."),
    {
        .name    = "Open Canon-Style Menu",
        .select  = open_canon_style_select,
        .icon_type = IT_ACTION,
        .shidden = !CINE_HAS_MENU,
        .update  = open_page_update,
        .help    = "The same settings in the look of Canon's menu. Also there:",
        .help2   = "Canon's menu, tab Setup, entry Assistance Functions.",
    },
    {
        .name    = "Memory Check",
        .priv    = cine_memory_check_task,
        .select  = cine_testkit_request,
        .icon_type = IT_ACTION,
        .shidden = !CINE_HAS_MEMORY_CHECK,
        .update  = memory_update,
        .help    = "Does Canon use the memory of the diagrams? It only reads.",
        .help2   = "Movie mode. First use Wi-Fi in Canon's menu, the rest runs by itself.",
    },
};

/* Adds the page Cine to Magic Lantern's menu. cine_init() calls it once. */
void cine_page_menu_add(void)
{
    menu_add("Cine", cine_menus, COUNT(cine_menus));
}
