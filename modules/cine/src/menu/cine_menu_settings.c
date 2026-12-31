/** The settings of the video tools as lists and numbers, for the Canon-style menu and the quick row: see cine_menu_settings.h.
 *
 * The values are plain words of cine_page.c. Canon's task for its GUI writes one while a page of the Canon-style menu is open, the task of the
 * waveform one for the quick row, which needs the live picture, and Magic Lantern's menu while neither is there. Nothing is counted here
 * that has to be right to a tick, so there is no lock. */

#include "cine_waveform.h"
#include "cine_menu_settings.h"

volatile uint32_t cine_settings_changes;

/* How many values, and whether the list begins with "On", which cine_page.c keeps as 1 */
#define USER(n, areas, places) \
    [CINE_SET_USER_COLOUR + CINE_SET_OF_USER * (n)] = {MARKER_MASK_100, 0}, \
    [CINE_SET_USER_SIZE   + CINE_SET_OF_USER * (n)] = {MARKER_AREA_MAGNIFIED + 1, 0}, \
    [CINE_SET_USER_AREA   + CINE_SET_OF_USER * (n)] = {areas, 0},   /* a marker takes its area and its place only from one before it */ \
    [CINE_SET_USER_RATIO  + CINE_SET_OF_USER * (n)] = {MARKER_CUSTOM + 1, 0}, \
    [CINE_SET_USER_PLACE  + CINE_SET_OF_USER * (n)] = {places, 0}
static const struct { uint8_t values, on_first; } settings[CINE_SETTINGS] =
{
    [CINE_SET_SCOPE_REAR]         = {2, 1},
    [CINE_SET_SCOPE_FINDER]       = {2, 1},
    [CINE_SET_SCOPE_OPACITY]      = {6, 0},
    [CINE_SET_SCOPE_KIND]         = {CINE_KINDS, 0},
    [CINE_SET_WAVEFORM_SIZE]      = {3, 0},
    [CINE_SET_WAVEFORM_SIDE]      = {2, 0},
    [CINE_SET_WAVEFORM_TYPE]      = {5, 0},
    [CINE_SET_WAVEFORM_GAIN]      = {3, 0},
    [CINE_SET_WAVEFORM_HDR_SCALE] = {2, 0},
    [CINE_SET_WAVEFORM_LEVEL]     = {7, 0},
    [CINE_SET_WAVEFORM_LINES]     = {4, 0},
    [CINE_SET_WAVEFORM_SCALE]     = {2, 1},
    [CINE_SET_VECTOR_SIZE]        = {3, 0},
    [CINE_SET_VECTOR_SIDE]        = {2, 0},
    [CINE_SET_VECTOR_TYPE]        = {2, 0},
    [CINE_SET_VECTOR_GAIN]        = {3, 0},
    [CINE_SET_VECTOR_LINES]       = {2, 1},
    [CINE_SET_VECTOR_SCALE]       = {2, 1},
    [CINE_SET_CANON_HISTOGRAM]    = {2, 0},
    [CINE_SET_TRACE_ATTACK]       = {3, 0},
    [CINE_SET_TRACE_PERSISTENCE]  = {3, 0},
    [CINE_SET_FALSE_COLOR]        = {4, 0},
    [CINE_SET_COLOUR_LEVELS]      = {4, 0},
    [CINE_SET_COLOUR_KEY]         = {2, 1},
    [CINE_SET_QUICK_BUTTON]       = {4, 0},
    [CINE_SET_BUTTON_SWITCHES]    = {6, 0},
    [CINE_SET_SCOPE_TAP]          = {3, 0},
    [CINE_SET_QUICK_BAR]          = {2, 1},
    [CINE_SET_QUICK_HINT]         = {2, 1},
    [CINE_SET_MENU_COLOUR]        = {CINE_MENU_COLOURS, 0},
    [CINE_SET_MARKERS]            = {4, 0},
    [CINE_SET_MARKER_CENTER]      = {MARKER_MASK_100, 0},
    [CINE_SET_MARKER_CENTER_TYPE] = {MARKER_DOT_2 + 1, 0},
    [CINE_SET_MARKER_HORIZONTAL]  = {MARKER_MASK_100, 0},
    [CINE_SET_MARKER_VERTICAL]    = {MARKER_MASK_100, 0},
    [CINE_SET_MARKER_GRID]        = {MARKER_MASK_100, 0},
    [CINE_SET_MARKER_ASPECT]      = {MARKER_COLOURS, 0},
    [CINE_SET_MARKER_RATIO]       = {MARKER_CUSTOM + 1, 0},
    [CINE_SET_MARKER_SAFE]        = {MARKER_COLOURS, 0},
    [CINE_SET_MARKER_SAFE_BASIS]  = {2, 0},
    [CINE_SET_MARKER_SAFE_PERCENT] = {MARKER_PERCENTS, 0},
    USER(0, 1, 2), USER(1, 2, 3), USER(2, 3, 4),
};

/* Changes a setting and counts the change, so that cine_page.c saves it later. The same value again counts as none. */
static void store(int *value, int to)
{
    if (*value == to)
        return;
    *value = to;
    cine_settings_changes++;
}

/* How many values does this setting have in all? See cine_setting_allowed_count() for those that can be chosen now. */
uint32_t cine_setting_choices_count(uint32_t setting)
{
    return setting < CINE_SETTINGS ? settings[setting].values : 0;
}

/* With half of the levels the waveform can begin at 50 % at most. The display cannot make a cell of the vectorscope 8 points large: with gain
 * 4x it has no larger size, and with a larger one no gain 4x. Both can be there from the CIE diagram, which has no gain: then the gain counts */
uint32_t cine_setting_allowed_count(uint32_t setting)
{
    const uint32_t cie = cine_setting_read(CINE_SET_SCOPE_KIND) == CINE_KIND_CIE;
    if (setting == CINE_SET_VECTOR_SIZE && !cie && cine_setting_read(CINE_SET_VECTOR_GAIN) == CINE_GAIN_FOUR)
        return 1;
    if (setting == CINE_SET_VECTOR_GAIN && !cie && cine_setting_read(CINE_SET_VECTOR_SIZE) != CINE_NORMAL)
        return CINE_GAIN_FOUR;
    if (setting == CINE_SET_WAVEFORM_LEVEL && cine_setting_read(CINE_SET_WAVEFORM_GAIN) == CINE_GAIN_TWO)
        return CINE_LEVELS_TWICE;
    return cine_setting_choices_count(setting);
}

/* A value of the settings file can be anything */
uint32_t cine_setting_read(uint32_t setting)
{
    if (setting >= CINE_SETTINGS)
        return 0;
    const int value = *cine_page_setting_find(setting);
    if (settings[setting].on_first)
        return value ? CINE_ON : CINE_OFF;
    const uint32_t place = value < 0 || value >= settings[setting].values ? 0 : value;
    if (setting == CINE_SET_VECTOR_SIZE && place && cine_setting_allowed_count(setting) == 1)
        return CINE_NORMAL;
    return setting == CINE_SET_WAVEFORM_LEVEL && place >= cine_setting_allowed_count(setting) ? CINE_LEVELS_TWICE - 1 : place;
}

/* Changes a setting. value: its place in the list of the menu, so with "On" and "Off" 0 is On. A value that cannot be chosen now changes nothing.
 * The side of a diagram puts a diagram that was moved back there, also when the side stays the same. */
void cine_setting_choose(uint32_t setting, uint32_t value)
{
    if (value >= cine_setting_allowed_count(setting))
        return;
    if (setting == CINE_SET_WAVEFORM_SIDE || setting == CINE_SET_VECTOR_SIDE)    /* also the same one again: a moved diagram goes back to it */
        cine_position_reset(setting == CINE_SET_VECTOR_SIDE);
    store(cine_page_setting_find(setting), settings[setting].on_first ? value == CINE_ON : (int)value);
}

/* Which size of a diagram comes after the one in use? The quick row and a tap on the diagram go through them in this way, after the largest one
 * Normal again.
 * full: 1, Fullscreen counts too. Returns a value for cine_setting_choose(). */
uint32_t cine_setting_next_size(uint32_t setting, uint32_t full)
{
    const uint32_t next = cine_setting_read(setting) + 1, values = cine_setting_allowed_count(setting), sizes = full ? CINE_FULLSCREEN + 1 : CINE_TWICE + 1;
    return next < values && next < sizes ? next : CINE_NORMAL;
}

/* Switches the markers on or off on one display, the other stays as it is. display: 0 rear screen, 1 viewfinder. */
void cine_setting_markers_toggle(uint32_t display)
{
    cine_setting_choose(CINE_SET_MARKERS, cine_setting_read(CINE_SET_MARKERS) ^ 1u << display);
}

/* How many lines does the live picture have for Select Line? CINE_LINES until the unit has counted a picture. */
static uint32_t line_count(void)
{
    const uint32_t lines = cine_waveform_state.height;
    return lines ? lines : CINE_LINES;
}

/* The middle of this place: rounding never leads to a line beside it */
uint32_t cine_line_position_read(void)
{
    const int place = *cine_page_extra_setting_find(CINE_OTHER_LINE);
    return ((place < 0 || place >= (int)CINE_LINES ? CINE_LINE_MIDDLE : (uint32_t)place) * 0x10000u + CINE_LINES / 2u) / CINE_LINES;
}

/* Which lines can be typed for Select Line? Where the unit counts each second line only, the step is 2. */
struct cine_number cine_line_range(void)
{
    const uint32_t last = cine_plan_line(0xFFFFu, line_count());
    return (struct cine_number){ .highest = last, .step = last & 1u ? 1 : 2 };
}

/* The number of the line that Select Line shows in this picture. */
uint32_t cine_line_read(void)
{
    return cine_plan_line(cine_line_position_read(), line_count());
}

/* Chooses a line by its number in this picture. It is kept as its place from the top, so that it stays there when the size of the movie changes. A
 * line outside of the picture changes nothing. */
void cine_line_choose(uint32_t line)
{
    const uint32_t lines = line_count(), place = (line * CINE_LINES + lines / 2u) / lines;
    if (line < lines && line != cine_line_read())
        store(cine_page_extra_setting_find(CINE_OTHER_LINE), place < CINE_LINES ? place : CINE_LINES - 1u);
}

/* Puts the line of Select Line into the middle of the picture. */
void cine_line_center(void)
{
    store(cine_page_extra_setting_find(CINE_OTHER_LINE), CINE_LINE_MIDDLE);
}

_Static_assert(CINE_OTHER_FINDER_WAVEFORM == CINE_OTHER_PLACE_WAVEFORM + CINE_PLACE_FINDER, "the places stand side by side");

/* Where did the user put this diagram? which: 0 waveform and histogram, 1 vectorscope and CIE diagram, plus CINE_PLACE_FINDER in the viewfinder.
 * Returns CINE_PLACE(), or 0: it was not moved. Something wrong in the settings file counts as not moved. */
uint32_t cine_position_read(uint32_t which)
{
    const int place = *cine_page_extra_setting_find(CINE_OTHER_PLACE_WAVEFORM + which);
    return place < 0 || place > 0xFFFF ? 0 : place;
}

/* Keeps where the user has moved a diagram. which: as in cine_position_read(). place: CINE_PLACE(), 0: back to its side. */
void cine_position_choose(uint32_t which, uint32_t place)
{
    store(cine_page_extra_setting_find(CINE_OTHER_PLACE_WAVEFORM + which), place);
}

/* Puts a diagram back to its side, on both displays. vector: 0 waveform and histogram, 1 vectorscope and CIE diagram. */
void cine_position_reset(uint32_t vector)
{
    cine_position_choose(vector, 0);
    cine_position_choose(vector + CINE_PLACE_FINDER, 0);
}

/* Does a diagram stand somewhere else than at its side? Only then the row Reset Position has something to do. 1: at least one, on one of the
 * displays. */
uint32_t cine_positions_are_moved(void)
{
    return cine_position_read(0) || cine_position_read(1) || cine_position_read(CINE_PLACE_FINDER) || cine_position_read(CINE_PLACE_FINDER + 1u);
}

/* Puts all diagrams back to their sides, on both displays: the row Reset Position. */
void cine_positions_reset(void)
{
    cine_position_reset(0);
    cine_position_reset(1);
}

/* ---- the numbers of the markers ---- */

struct where { uint32_t user, setting; };

/* Where is this number of the markers kept: whose, and which setting? number: enum cine_marker_number. */
static struct where find_marker_setting(uint32_t number)
{
    static const uint8_t of_user[CINE_MARKER_OF_USER] =
        { MARKER_WIDTH, MARKER_HEIGHT, MARKER_MAGNIFICATION, MARKER_WIDE, MARKER_HIGH, MARKER_X, MARKER_Y, MARKER_LEFT, MARKER_TOP };
    if (number < CINE_MARKER_USER)
        return (struct where){ MARKER_USERS, number == CINE_MARKER_WIDE ? MARKERS_WIDE : MARKERS_HIGH };
    uint32_t user = 0, n = number - CINE_MARKER_USER;
    for (; n >= CINE_MARKER_OF_USER; n -= CINE_MARKER_OF_USER)
        user++;
    return (struct where){ user, of_user[n] };
}

/* Which numbers can be typed here, and in which steps? Width and height go in steps of 2. A ratio has a point and counts hundredths. number: enum
 * cine_marker_number. */
struct cine_number cine_marker_range(uint32_t number)
{
    const struct where at = find_marker_setting(number);
    const struct cine_marker_limits limits = cine_markers_plan_limits(at.user, at.setting);
    const uint32_t common = at.user == MARKER_USERS;
    return (struct cine_number)
    {
        .lowest = limits.least,
        .highest = limits.most,
        .step = !common && (at.setting == MARKER_WIDTH || at.setting == MARKER_HEIGHT) ? 2 : 1,
        .point = common || at.setting == MARKER_WIDE || at.setting == MARKER_HIGH,
    };
}

/* The number as it is used now. One outside of its range, for example from a settings file, counts as its start value. */
int32_t cine_marker_read(uint32_t number)
{
    const struct where at = find_marker_setting(number);
    const struct cine_marker_limits limits = cine_markers_plan_limits(at.user, at.setting);
    const int value = *cine_page_marker_setting_find(at.user, at.setting);
    return value < limits.least || value > limits.most ? limits.start : value;
}

/* Keeps a number that was typed. One outside of its range changes nothing. */
void cine_marker_choose(uint32_t number, int32_t value)
{
    const struct where at = find_marker_setting(number);
    const struct cine_marker_limits limits = cine_markers_plan_limits(at.user, at.setting);
    if (value >= limits.least && value <= limits.most)
        store(cine_page_marker_setting_find(at.user, at.setting), value);
}
