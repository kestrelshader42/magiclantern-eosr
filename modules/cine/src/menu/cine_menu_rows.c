/* Only calculation: no hardware, nothing of Canon's is read or called.
 * The rows of Magic Lantern's Canon-style menu, in their order on the screen (cine_menu.h), with the names and values of the page Cine.
 * Another row is one line here, one in cine_menu_settings.c and one in cine_page_rows.c. */
#include "cine_waveform.h"
#include "cine_menu.h"
#include "cine_menu_settings.h"

typedef char words[CINE_WORDS_BYTES];
static const words on_off[] = {"On", "Off"};
static const words kinds[] = {"Waveform Monitor", "Vectorscope", "Histogram", "CIE Diagram"};
_Static_assert(sizeof kinds / sizeof *kinds == CINE_KINDS, "a name for each diagram");
static const words opacities[] = {"Standard (60%)", "100%", "80%", "60%", "40%", "20%"};
static const words sizes[] = {"Normal", "2x", "Fullscreen"};
static const words sides[] = {"Right", "Left"};
static const words types[] = {"Line", "Line+Spot", "Select Line", "RGB", "YPbPr"};
static const words vector_types[] = {"Normal", "Spot"};
static const words gains[] = {"1x", "2x", "4x"};
static const words hdr_scales[] = {"IRE", "PQ/HLG"};
static const words more_lines[] = {"Off", "Zebra", "Clipping", "Clipping + Zebra"};
static const words histograms[] = {"Smart Hide", "Show"};
static const words attacks[] = {"Normal", "High", "Max"};
static const words persistences[] = {"Off", "Short", "Long"};
static const words buttons[] = {"Off", "DOF button", "Magnify button", "SET button"};
static const words switches[] = {"WFM: All", "WFM: LCD", "WFM: VF", "Quick Bar", "False Color", "Markers"};
static const words taps[] = {"Normal / 2x", "Normal / 2x / Fullscreen", "Off"};
/* The colours of Canon's tabs, in the order of menu_colours in cine_menu.c */
static const words menu_colours[] = {"Cine Orange", "Red", "Magenta", "Blue", "Purple", "Yellow", "Green"};
static const words levels[] = {"0%", "15%", "30%", "45%", "50%", "60%", "75%"};
static const words displays[] = {"Off", "LCD", "VF", "LCD+VF"};
static const words colour_levels[] = {"Auto", "Standard", "Canon Log 3", "HDR PQ"};
static const words marker_colours[] = {"Off", "Yellow", "Blue", "Green", "Red", "Black", "Gray", "White",
                                       "Mask 100%", "Mask 75%", "Mask 50%", "Mask 25%"};
static const words center_types[] = {"Cross 1", "Cross 2", "Dot 1", "Dot 2"};
static const words ratios[] = {"4:3", "13:9", "14:9", "16:9", "1.375:1", "1.66:1", "1.75:1", "1.85:1", "1.90:1", "2.35:1", "2.39:1",
                               "9:16", "4:5", "2:1", "1:1", "Custom"};
static const words bases[] = {"Whole Picture", "Aspect Marker"};
static const words percents[] = {"80% (Side Length)", "88% (Side Length)", "90% (Side Length)", "93% (Side Length)", "95% (Side Length)",
                                 "80% (Area)", "90% (Area)", "92.5% (Area)", "95% (Area)"};
static const words size_methods[] = {"Pixel", "Ref. Area & Aspect Ratio", "Ref. Area & Magn. Ratio"};
static const words place_methods[] = {"Center Coordinates", "Upper-left Coordinates", "Centering (Marker 1)", "Centering (Marker 2)"};
static const words areas[] = {"Whole Picture", "User Marker 1", "User Marker 2"};

static const struct cine_row first[] = {
    {CINE_SET_SCOPE_REAR, "WFM: LCD", on_off},
    {CINE_SET_SCOPE_FINDER, "WFM: VF", on_off},
    {CINE_SET_SCOPE_OPACITY, "WFM Opacity Level", opacities},
    {CINE_SET_SCOPE_KIND, "WFM Function", kinds},
    {CINE_OPENS + CINE_PAGE_WAVEFORM, "Waveform Settings", 0},
    {CINE_OPENS + CINE_PAGE_VECTOR, "Vectorscope Settings", 0},
};
static const struct cine_row waveform[] = {
    {CINE_SET_WAVEFORM_SIZE, "Size: LCD/VF", sizes},
    {CINE_SET_WAVEFORM_SIDE, "Position", sides},
    {CINE_SET_WAVEFORM_TYPE, "Type", types},
    {CINE_SET_WAVEFORM_GAIN, "Gain", gains},
    {CINE_SET_WAVEFORM_HDR_SCALE, "Vertical Scale for HDR", hdr_scales},
    {CINE_SET_WAVEFORM_LEVEL, "Y Position", levels},
    {CINE_NUMBER, "Select Line", 0},
    {CINE_SET_WAVEFORM_SCALE, "Scale", on_off},
};
static const struct cine_row vector[] = {
    {CINE_SET_VECTOR_SIZE, "Size: LCD/VF", sizes},
    {CINE_SET_VECTOR_SIDE, "Position", sides},
    {CINE_SET_VECTOR_TYPE, "Type", vector_types},
    {CINE_SET_VECTOR_GAIN, "Gain", gains},
    {CINE_SET_VECTOR_SCALE, "Scale", on_off},
};
static const struct cine_row extended[] = {
    {CINE_SET_WAVEFORM_LINES, "Waveform Lines", more_lines},
    {CINE_OPENS + CINE_PAGE_TRACE, "Trace and Lines", 0},
    {CINE_SET_CANON_HISTOGRAM, "Canon Histogram", histograms},
    {CINE_OPENS + CINE_PAGE_TOUCH, "Button and Touch", 0},
    {CINE_OPENS + CINE_PAGE_FALSE_COLOR, "False Color", 0},
    {CINE_OPENS + CINE_PAGE_MARKERS, "Markers", 0},
    {CINE_SET_MENU_COLOUR, "Menu Color", menu_colours},
};
static const struct cine_row trace[] = {
    {CINE_SET_TRACE_ATTACK, "Attack", attacks},
    {CINE_SET_TRACE_PERSISTENCE, "Persistence", persistences},
    {CINE_SET_VECTOR_LINES, "Vectorscope Lines", on_off},
};
static const struct cine_row touch[] = {
    {CINE_SET_QUICK_BUTTON, "Button", buttons},
    {CINE_SET_BUTTON_SWITCHES, "Button Switches", switches},
    {CINE_SET_SCOPE_TAP, "Tap on Scope", taps},
    {CINE_SET_QUICK_BAR, "Quick Bar", on_off},
    {CINE_SET_QUICK_HINT, "Viewfinder Hint", on_off},
    {CINE_RESETS, "Reset Position", 0},
};
static const struct cine_row false_color[] = {
    {CINE_SET_FALSE_COLOR, "Show on", displays},
    {CINE_SET_COLOUR_LEVELS, "Levels", colour_levels},
    {CINE_SET_COLOUR_KEY, "Color Key", on_off},
};
static const struct cine_row markers[] = {
    {CINE_SET_MARKERS, "Show on", displays},
    {CINE_OPENS + CINE_PAGE_CENTER, "Center Marker", marker_colours},
    {CINE_SET_MARKER_HORIZONTAL, "Horizontal Marker", marker_colours},
    {CINE_SET_MARKER_VERTICAL, "Vertical Marker", marker_colours},
    {CINE_SET_MARKER_GRID, "Grid Marker", marker_colours},
    {CINE_OPENS + CINE_PAGE_FRAMES, "Frames and Masks", 0},
    {CINE_OPENS + CINE_PAGE_USERS, "User Markers", 0},
};
static const struct cine_row center[] = {
    {CINE_SET_MARKER_CENTER, "Center Marker", marker_colours},
    {CINE_SET_MARKER_CENTER_TYPE, "Center Marker Type", center_types},
};
static const struct cine_row frames[] = {
    {CINE_LONG + CINE_SET_MARKER_ASPECT, "Aspect Marker", marker_colours},
    {CINE_LONG + CINE_SET_MARKER_RATIO, "Marker Aspect Ratio", ratios},
    {CINE_TYPED + CINE_MARKER_WIDE, "Custom Ratio W", 0},
    {CINE_TYPED + CINE_MARKER_HIGH, "Custom Ratio H", 0},
    {CINE_LONG + CINE_SET_MARKER_SAFE, "Safe Area Marker", marker_colours},
    {CINE_SET_MARKER_SAFE_BASIS, "Basis for Marker Safe Area", bases},
    {CINE_LONG + CINE_SET_MARKER_SAFE_PERCENT, "Marker Safe Area %", percents},
};
static const struct cine_row users[] = {
    {CINE_USER, "User Marker 1", marker_colours},
    {CINE_USER + 1u, "User Marker 2", marker_colours},
    {CINE_USER + 2u, "User Marker 3", marker_colours},
};
static const struct cine_row user[] = {
    {CINE_SET_USER_COLOUR, "Color", marker_colours},
    {CINE_OPENS + CINE_PAGE_USER_SIZE, "Size", 0},
    {CINE_OPENS + CINE_PAGE_USER_PLACE, "Position", 0},
    {CINE_SET_USER_AREA, "Reference Area", areas},
    {CINE_LONG + CINE_SET_USER_RATIO, "Aspect Ratio", ratios},
    {CINE_TYPED + CINE_MARKER_USER_WIDE, "Custom Ratio W", 0},
    {CINE_TYPED + CINE_MARKER_USER_HIGH, "Custom Ratio H", 0},
};
static const struct cine_row user_size[] = {
    {CINE_SET_USER_SIZE, "Spec. Method", size_methods},
    {CINE_TYPED + CINE_MARKER_WIDTH, "Width", 0},
    {CINE_TYPED + CINE_MARKER_HEIGHT, "Height", 0},
    {CINE_TYPED + CINE_MARKER_MAGNIFICATION, "Magnification", 0},
};
static const struct cine_row user_place[] = {
    {CINE_SET_USER_PLACE, "Spec. Method", place_methods},
    {CINE_TYPED + CINE_MARKER_X, "Horizontal", 0},
    {CINE_TYPED + CINE_MARKER_Y, "Vertical", 0},
};
static const struct cine_row choices[] = { /* the first six get their names when the page opens */
    {CINE_CHOICE, "", 0},      {CINE_CHOICE + 1u, "", 0}, {CINE_CHOICE + 2u, "", 0},           {CINE_CHOICE + 3u, "", 0},
    {CINE_CHOICE + 4u, "", 0}, {CINE_CHOICE + 5u, "", 0}, {CINE_CHOICE + 6u, "More values", 0},
};
#define ROWS(rows) (sizeof(rows) / sizeof *(rows))
#define FITS(rows) _Static_assert(ROWS(rows) <= CINE_ROWS_MOST, "the pages of this camera do not scroll")
FITS(first);
FITS(waveform);
FITS(vector);
FITS(extended);
FITS(trace);
FITS(touch);
FITS(false_color);
FITS(markers);
FITS(center);
FITS(frames);
FITS(users);
FITS(user);
FITS(user_size);
FITS(user_place);
_Static_assert(ROWS(choices) == CINE_CHOICES + 1u && ROWS(users) == MARKER_USERS, "a row for each");
/* The room for the descriptions: a row without a list takes less, so all rows with a list is the most */
_Static_assert(ROWS(first) + ROWS(waveform) + ROWS(vector) + ROWS(extended) + ROWS(trace) + ROWS(touch) + ROWS(false_color) + ROWS(markers) +
               ROWS(center) + ROWS(frames) + ROWS(users) + ROWS(user) + ROWS(user_size) + ROWS(user_place) + ROWS(choices) == CINE_ALL_ROWS,
               "CINE_LIST_ROWS and CINE_PLAIN_ROWS");

const struct cine_menu_rows cine_pages[CINE_ROW_PAGES] = {
    [CINE_PAGE_FIRST] = {"", first, ROWS(first)}, /* its tab has the name of the entry */
    [CINE_PAGE_WAVEFORM] = {"Waveform Settings", waveform, ROWS(waveform)},
    [CINE_PAGE_VECTOR] = {"Vectorscope Settings", vector, ROWS(vector)},
    [CINE_PAGE_EXTENDED] = {"Extended Settings", extended, ROWS(extended)}, /* the name of its tab */
    [CINE_PAGE_TRACE] = {"Trace and Lines", trace, ROWS(trace)},
    [CINE_PAGE_TOUCH] = {"Button and Touch", touch, ROWS(touch)},
    [CINE_PAGE_FALSE_COLOR] = {"False Color", false_color, ROWS(false_color)},
    [CINE_PAGE_MARKERS] = {"Markers", markers, ROWS(markers)},
    [CINE_PAGE_CENTER] = {"Center Marker", center, ROWS(center)},
    [CINE_PAGE_FRAMES] = {"Frames and Masks", frames, ROWS(frames)},
    [CINE_PAGE_USERS] = {"User Markers", users, ROWS(users)},
    [CINE_PAGE_USER] = {"", user, ROWS(user)}, /* the name of the row that opens it, as the last one */
    [CINE_PAGE_USER_SIZE] = {"Marker Size", user_size, ROWS(user_size)},
    [CINE_PAGE_USER_PLACE] = {"Marker Position", user_place, ROWS(user_place)},
    [CINE_PAGE_CHOICES] = {"", choices, ROWS(choices)},
};

/* 1: this setting or number stands on the pages of a user marker, as that of marker 1 */
static uint32_t is_of_first_user(uint32_t kind, uint32_t n)
{
    if (kind == CINE_TYPED)
        return n >= CINE_MARKER_USER && n < CINE_MARKER_USER_2;
    return (kind == 0u || kind == CINE_LONG) && n >= CINE_SET_USER_COLOUR && n < CINE_SET_USER_2;
}

/* The place of a user marker has two pairs of numbers, one for each method, and the page shows the one that counts */
uint32_t cine_row_setting_for_marker(uint32_t setting, uint32_t marker)
{
    const uint32_t kind = CINE_KIND(setting), n = setting - kind;
    if (!is_of_first_user(kind, n))
        return setting;
    if (kind != CINE_TYPED)
        return setting + marker * CINE_SET_OF_USER;
    const uint32_t corner = (n == CINE_MARKER_X || n == CINE_MARKER_Y) &&
                            cine_setting_read(CINE_SET_USER_PLACE + marker * CINE_SET_OF_USER) == MARKER_UPPER_LEFT;
    return setting + marker * CINE_MARKER_OF_USER + (corner ? CINE_MARKER_LEFT - CINE_MARKER_X : 0u);
}

/* Which setting's value stands at the right of this row, when it opens a page? CINE_NOTHING: none. */
uint32_t cine_row_value_setting(uint32_t setting)
{
    if (CINE_KIND(setting) == CINE_LONG)
        return setting - CINE_LONG;
    if (CINE_KIND(setting) == CINE_USER)
        return CINE_SET_USER_COLOUR + (setting - CINE_USER) * CINE_SET_OF_USER;
    return setting == CINE_OPENS + CINE_PAGE_CENTER ? CINE_SET_MARKER_CENTER : CINE_NOTHING;
}

/* Why a number of a user marker counts for nothing now, or 0. "n" is that of marker 1, "list" the first setting of this marker */
static const char *why_user_number_disabled(uint32_t n, uint32_t list)
{
    static const char pixel[] = "Set Spec. Method to Pixel to use this function.";
    static const char magnified[] = "Set Spec. Method to Ref. Area & Magn. Ratio to use this function.";
    static const char method[] = "Set Spec. Method to Ref. Area & Aspect Ratio to use this function.";
    static const char custom[] = "Set Aspect Ratio to Custom to use this function.";
    static const char place[] = "Set Spec. Method to Coordinates to use this function.";
    const uint32_t size = cine_setting_read(list + CINE_SET_USER_SIZE - CINE_SET_USER_COLOUR);
    if (n == CINE_MARKER_WIDTH || n == CINE_MARKER_HEIGHT)
        return size == MARKER_PIXEL ? 0 : pixel;
    if (n == CINE_MARKER_MAGNIFICATION)
        return size == MARKER_AREA_MAGNIFIED ? 0 : magnified;
    if (n >= CINE_MARKER_X)
        return cine_setting_read(list + CINE_SET_USER_PLACE - CINE_SET_USER_COLOUR) <= MARKER_UPPER_LEFT ? 0 : place;
    if (size != MARKER_AREA_RATIO)
        return method;
    return cine_setting_read(list + CINE_SET_USER_RATIO - CINE_SET_USER_COLOUR) == MARKER_CUSTOM ? 0 : custom;
}

/* Why has this number of the markers no effect now? n: enum cine_marker_number. 0: it has one. */
static const char *why_number_disabled(uint32_t n)
{
    static const char custom[] = "Set Marker Aspect Ratio to Custom to use this function.";
    static const char aspect[] = "Set Aspect Marker to use this function.";
    uint32_t list = CINE_SET_USER_COLOUR;
    if (n < CINE_MARKER_USER)
        return !cine_setting_read(CINE_SET_MARKER_ASPECT) ? aspect : cine_setting_read(CINE_SET_MARKER_RATIO) == MARKER_CUSTOM ? 0 : custom;
    for (; n >= CINE_MARKER_USER_2; n -= CINE_MARKER_OF_USER)
        list += CINE_SET_OF_USER;
    return why_user_number_disabled(n, list);
}

/* The same for a row that chooses from a list */
static const char *why_marker_disabled(uint32_t setting)
{
    static const char no_center[] = "Set Center Marker to a color to use this function.";
    static const char aspect[] = "Set Aspect Marker to use this function.";
    static const char safe[] = "Set Safe Area Marker to use this function.";
    static const char area[] = "Set Spec. Method to a Ref. Area to use this function.";
    static const char method[] = "Set Spec. Method to Ref. Area & Aspect Ratio to use this function.";
    uint32_t n = setting >= CINE_LONG ? setting - CINE_LONG : setting, list = CINE_SET_USER_COLOUR;
    if (n == CINE_SET_MARKER_CENTER_TYPE)
        return cine_setting_read(CINE_SET_MARKER_CENTER) ? 0 : no_center;
    if ((n == CINE_SET_MARKER_SAFE_BASIS || n == CINE_SET_MARKER_SAFE_PERCENT) && !cine_setting_read(CINE_SET_MARKER_SAFE))
        return safe;
    if (n == CINE_SET_MARKER_RATIO || n == CINE_SET_MARKER_SAFE_BASIS)
        return cine_setting_read(CINE_SET_MARKER_ASPECT) ? 0 : aspect;
    if (n < CINE_SET_USER_COLOUR)
        return 0;
    for (; n >= CINE_SET_USER_2; n -= CINE_SET_OF_USER)
        list += CINE_SET_OF_USER;
    const uint32_t size = cine_setting_read(list + CINE_SET_USER_SIZE - CINE_SET_USER_COLOUR);
    if (n == CINE_SET_USER_AREA)
        return size == MARKER_PIXEL ? area : 0;
    return n == CINE_SET_USER_RATIO && size != MARKER_AREA_RATIO ? method : 0;
}

/* The histogram and the CIE diagram count whole pictures, each one alone: rows that do nothing then */
static const char *why_disabled_when_drawn(uint32_t setting)
{
    static const char waveforms[] = "Set WFM Function to Waveform Monitor to use this function.";
    static const char vectors[] = "Set WFM Function to Vectorscope to use this function.";
    static const char not_drawn[] = "Not available for Histogram and CIE Diagram.";
    switch (setting) {
    case CINE_NUMBER:
    case CINE_SET_WAVEFORM_GAIN:
    case CINE_SET_WAVEFORM_LEVEL: return waveforms;
    case CINE_SET_VECTOR_GAIN: return vectors;
    case CINE_SET_TRACE_ATTACK:
    case CINE_SET_TRACE_PERSISTENCE: return not_drawn;
    default: return 0;
    }
}

/* Asked on Canon's GUI task each time a page is shown or a value was taken */
const char *cine_row_why_disabled(uint32_t setting)
{
    static const char gain[] = "Set Gain to 2x or 4x to use this function.";
    static const char type[] = "Set Type to Select Line to use this function.";
    static const char size[] = "Set Size to Normal or 2x to use this function.";
    static const char less_gain[] = "Set Gain to 1x or 2x to use this function.";
    static const char waveforms[] = "Set WFM Function to Waveform Monitor to use this function.";
    static const char vectors[] = "Set WFM Function to Vectorscope to use this function.";
    static const char show[] = "Set Show on to LCD or VF to use this function.";
    static const char button[] = "Set Button to one of the buttons to use this function.";
    static const char bar[] = "Set Button Switches to Quick Bar to use this function.";
    const uint32_t kind = cine_setting_read(CINE_SET_SCOPE_KIND);
    if (CINE_KIND(setting) == CINE_TYPED)
        return why_number_disabled(setting - CINE_TYPED);
    if (CINE_KIND(setting) == CINE_LONG || (setting >= CINE_SET_MARKERS && setting < CINE_SETTINGS))
        return why_marker_disabled(setting);
    if (kind > CINE_KIND_VECTOR && why_disabled_when_drawn(setting))
        return why_disabled_when_drawn(setting);
    switch (setting) {
    case CINE_NUMBER: return cine_setting_read(CINE_SET_WAVEFORM_TYPE) == CINE_TYPE_ONE_LINE ? 0 : type;
    case CINE_SET_WAVEFORM_SIDE: return cine_setting_read(CINE_SET_WAVEFORM_SIZE) == CINE_FULLSCREEN ? size : 0;
    case CINE_SET_WAVEFORM_LEVEL: return cine_setting_read(CINE_SET_WAVEFORM_GAIN) == CINE_GAIN_NONE ? gain : 0;
    case CINE_SET_WAVEFORM_LINES: return kind == CINE_KIND_WAVEFORM ? 0 : waveforms;
    case CINE_SET_VECTOR_SIZE: return cine_setting_allowed_count(setting) == 1u ? less_gain : 0;
    case CINE_SET_VECTOR_SIDE: return cine_setting_read(CINE_SET_VECTOR_SIZE) == CINE_FULLSCREEN ? size : 0;
    case CINE_SET_VECTOR_LINES: return kind == CINE_KIND_VECTOR ? 0 : vectors;
    case CINE_SET_COLOUR_LEVELS:
    case CINE_SET_COLOUR_KEY: return cine_setting_read(CINE_SET_FALSE_COLOR) ? 0 : show;
    case CINE_SET_BUTTON_SWITCHES: return cine_setting_read(CINE_SET_QUICK_BUTTON) ? 0 : button;
    case CINE_SET_QUICK_HINT:
        return !cine_setting_read(CINE_SET_QUICK_BUTTON) ? button : cine_setting_read(CINE_SET_BUTTON_SWITCHES) == CINE_SWITCHES_BAR ? 0 : bar;
    default: return cine_page_why_refused(setting);
    }
}
