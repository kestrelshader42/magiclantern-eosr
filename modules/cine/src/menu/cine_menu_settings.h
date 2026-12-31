#ifndef _cine_menu_settings_h_
#define _cine_menu_settings_h_

/* The settings of the video tools as lists and numbers, for the Canon-style menu (cine_menu.h) and for the quick row (cine_quick.h).
 *
 * There is one store: the settings of Magic Lantern's page Cine (cine_page.c), which its settings file keeps. Here a setting is a place in
 * the list of its row, 0 for the first line, so a few are turned around: these lists begin with "On". A change counts from the next tick
 * on, and all three places show it. No hardware, nothing of Canon's. */

#include <stdint.h>
#include "cine_markers.h"
#include "cine_menu_digits.h"

enum cine_setting
{
    CINE_SET_SCOPE_REAR, CINE_SET_SCOPE_FINDER,     /* the diagram on each display: on, off */
    CINE_SET_SCOPE_OPACITY, CINE_SET_SCOPE_KIND,
    CINE_SET_WAVEFORM_SIZE, CINE_SET_WAVEFORM_SIDE, CINE_SET_WAVEFORM_TYPE, CINE_SET_WAVEFORM_GAIN,
    CINE_SET_WAVEFORM_HDR_SCALE,
    CINE_SET_WAVEFORM_LEVEL,        /* from which level on, only with a gain */
    CINE_SET_WAVEFORM_LINES, CINE_SET_WAVEFORM_SCALE,
    CINE_SET_VECTOR_SIZE,           /* also of the CIE diagram, as the side */
    CINE_SET_VECTOR_SIDE, CINE_SET_VECTOR_TYPE, CINE_SET_VECTOR_GAIN, CINE_SET_VECTOR_LINES, CINE_SET_VECTOR_SCALE,
    CINE_SET_CANON_HISTOGRAM,
    CINE_SET_TRACE_ATTACK, CINE_SET_TRACE_PERSISTENCE,
    CINE_SET_FALSE_COLOR, CINE_SET_COLOUR_LEVELS, CINE_SET_COLOUR_KEY,
    CINE_SET_QUICK_BUTTON,          /* which button, when it is held for a second */
    CINE_SET_BUTTON_SWITCHES,       /* does what */
    CINE_SET_SCOPE_TAP, CINE_SET_QUICK_BAR, CINE_SET_QUICK_HINT, CINE_SET_MENU_COLOUR,
    /* the markers, with the values of cine_markers.h */
    CINE_SET_MARKERS,               /* on which displays: a bit for each */
    CINE_SET_MARKER_CENTER, CINE_SET_MARKER_CENTER_TYPE, CINE_SET_MARKER_HORIZONTAL, CINE_SET_MARKER_VERTICAL, CINE_SET_MARKER_GRID,
    CINE_SET_MARKER_ASPECT, CINE_SET_MARKER_RATIO, CINE_SET_MARKER_SAFE, CINE_SET_MARKER_SAFE_BASIS, CINE_SET_MARKER_SAFE_PERCENT,
    CINE_SET_USER_COLOUR,           /* from here on: user marker 1, then the same five of 2 and of 3 */
    CINE_SET_USER_SIZE, CINE_SET_USER_AREA, CINE_SET_USER_RATIO, CINE_SET_USER_PLACE,
    CINE_SET_USER_2,
    CINE_SET_OF_USER = CINE_SET_USER_2 - CINE_SET_USER_COLOUR,
    CINE_SETTINGS = CINE_SET_USER_COLOUR + 3 * CINE_SET_OF_USER,
};
#define CINE_ON 0u      /* in each list with "On" and "Off" */
#define CINE_OFF 1u
enum { CINE_KIND_WAVEFORM, CINE_KIND_VECTOR, CINE_KIND_HISTOGRAM, CINE_KIND_CIE, CINE_KINDS };
/* The diagrams with the place of the vectorscope */
#define CINE_KIND_LIKE_VECTOR(kind) ((kind) == CINE_KIND_VECTOR || (kind) == CINE_KIND_CIE)
enum { CINE_TYPE_LINE, CINE_TYPE_SPOT, CINE_TYPE_ONE_LINE, CINE_TYPE_RGB, CINE_TYPE_YPBPR, CINE_TYPES };
enum { CINE_GAIN_NONE, CINE_GAIN_TWO, CINE_GAIN_FOUR, CINE_GAINS };
enum { CINE_NORMAL, CINE_TWICE, CINE_FULLSCREEN };
#define CINE_LEVELS_TWICE 5u    /* 0 to 50 %: with a higher first level and half of the levels Canon's function stops the camera */
#define CINE_MENU_COLOURS 7u    /* as many groups as Canon has */
enum { CINE_BUTTON_OFF, CINE_BUTTON_DOF, CINE_BUTTON_MAGNIFY, CINE_BUTTON_SET };
enum { CINE_SWITCHES_ALL, CINE_SWITCHES_REAR, CINE_SWITCHES_FINDER, CINE_SWITCHES_BAR, CINE_SWITCHES_COLOUR, CINE_SWITCHES_MARKERS };
enum { CINE_TAP_TWICE, CINE_TAP_FULLSCREEN, CINE_TAP_OFF };

/* Where cine_page.c keeps it; what else can be moved or set */
int *cine_page_setting_find(uint32_t setting);
enum { CINE_OTHER_ENTRY /* the entry in Canon's menu is ours */, CINE_OTHER_LINE, CINE_OTHER_PLACE_WAVEFORM, CINE_OTHER_PLACE_VECTOR,
       CINE_OTHER_FINDER_WAVEFORM, CINE_OTHER_FINDER_VECTOR,
       CINE_OTHER_COLOUR_BEFORE, CINE_OTHER_MARKERS_BEFORE /* on which displays they were before they went off */, CINE_OTHERS };
int *cine_page_extra_setting_find(uint32_t other);
const char *cine_page_why_refused(uint32_t setting);             /* why the tool behind this setting cannot work now, or 0 */
int *cine_page_marker_setting_find(uint32_t user, uint32_t setting);     /* numbered as in cine_markers.h; user: MARKER_USERS for the common ones */

void cine_page_tool_switch(uint32_t setting);                    /* worker: CINE_SET_FALSE_COLOR or CINE_SET_MARKERS off, or back on the displays before */

uint32_t cine_setting_choices_count(uint32_t setting);               /* how many values it has */
uint32_t cine_setting_allowed_count(uint32_t setting);             /* how many can be chosen now */
uint32_t cine_setting_read(uint32_t setting);
void cine_setting_choose(uint32_t setting, uint32_t value); /* a value that is none changes nothing */
uint32_t cine_setting_next_size(uint32_t setting, uint32_t full);   /* after the size now. full: over the whole picture counts too */
void cine_setting_markers_toggle(uint32_t display);                   /* the framing lines on this display only, 0 rear screen, 1 viewfinder */

/* The line for the type Select Line. It is kept as one of 1080 places from the top, so it stays where it is in the picture when the size of
 * the movie changes. Shown and typed is the line of the live picture that the unit counts: from 2160 lines on each second one. Until it
 * has counted one since the start, 1080 lines */
#define CINE_LINES 1080u
#define CINE_LINE_MIDDLE 540u
uint32_t cine_line_position_read(void);              /* of the height, for cine_selected_line */
struct cine_number cine_line_range(void);
uint32_t cine_line_read(void);
void cine_line_choose(uint32_t line);
void cine_line_center(void);

/* A diagram that was moved: its middle, x / 4 and y / 4 in points of the rear screen, in two bytes; in the viewfinder x / 8 and y / 8. 0: it stands
 * at the right or left, as Position says. Which one: 0 waveform and histogram, 1 vectorscope and CIE diagram, and CINE_PLACE_FINDER more in the viewfinder */
#define CINE_PLACE_FINDER 2u
#define CINE_PLACES 4u
#define CINE_PLACE(x, y) ((x) / 4u | (y) / 4u << 8)
#define CINE_PLACE_X(place) (((place) & 0xFFu) * 4u)
#define CINE_PLACE_Y(place) (((place) >> 8 & 0xFFu) * 4u)
uint32_t cine_position_read(uint32_t which);
void cine_position_choose(uint32_t which, uint32_t place);
void cine_position_reset(uint32_t vector);      /* this diagram stands at its side again, on both displays */
uint32_t cine_positions_are_moved(void);           /* 1: at least one was moved, */
void cine_positions_reset(void);                /* and all go back */

/* Numbers of the markers that are typed */
enum cine_marker_number
{
    CINE_MARKER_WIDE, CINE_MARKER_HIGH,     /* the ratio of one's own of the aspect marker, hundredths */
    CINE_MARKER_USER,                       /* from here on: of user marker 1, then the same of 2 and 3 */
    CINE_MARKER_WIDTH = CINE_MARKER_USER, CINE_MARKER_HEIGHT,
    CINE_MARKER_MAGNIFICATION,
    CINE_MARKER_USER_WIDE, CINE_MARKER_USER_HIGH,
    CINE_MARKER_X, CINE_MARKER_Y,
    CINE_MARKER_LEFT, CINE_MARKER_TOP,
    CINE_MARKER_USER_2,
    CINE_MARKER_OF_USER = CINE_MARKER_USER_2 - CINE_MARKER_USER,
    CINE_MARKER_NUMBERS = CINE_MARKER_USER + 3 * CINE_MARKER_OF_USER
};
struct cine_number cine_marker_range(uint32_t number);
int32_t cine_marker_read(uint32_t number);
void cine_marker_choose(uint32_t number, int32_t value);    /* a value out of the range changes nothing */

/* How often something was changed here; cine_page.c has the settings saved a while after the last time */
extern volatile uint32_t cine_settings_changes;

#endif /* _cine_menu_settings_h_ */
