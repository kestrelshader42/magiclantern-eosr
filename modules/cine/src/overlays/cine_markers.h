#ifndef _cine_markers_h_
#define _cine_markers_h_

/* Markers over the live picture of photos and movies: center, lines, grid, aspect ratio, safe area and three frames of the user, with
 * the choices of Canon's cinema cameras. Canon's own layer of the focus frames shows them, in front of the picture and behind Canon's
 * frames, on the rear screen and in the viewfinder. They are not in the file.
 * In the same way an orange mark shows which part of the picture a waveform with Spot or Select Line counts.
 *
 *   cine_markers_plan.c    from the choices to a list of rectangles: only arithmetic
 *   cine_markers.c         when and where, and the longer list for Canon's loop
 *   cine_hooks_driver.c           the change in Canon's program */

#include <stdint.h>
struct cine_camera;

/* The choices, in the order of Canon's lists */
enum { MARKER_OFF, MARKER_YELLOW, MARKER_BLUE, MARKER_GREEN, MARKER_RED, MARKER_BLACK, MARKER_GRAY, MARKER_WHITE,
       MARKER_MASK_100, MARKER_MASK_75, MARKER_MASK_50, MARKER_MASK_25, MARKER_COLOURS };       /* masks: only aspect and safe area */
enum { MARKER_CROSS_1, MARKER_CROSS_2, MARKER_DOT_1, MARKER_DOT_2 };
enum { MARKER_4_3, MARKER_13_9, MARKER_14_9, MARKER_16_9, MARKER_1375, MARKER_166, MARKER_175, MARKER_185, MARKER_190, MARKER_235,
       MARKER_239, MARKER_9_16, MARKER_4_5, MARKER_2_1, MARKER_1_1, MARKER_CUSTOM };
enum { MARKER_SIDE_80, MARKER_SIDE_88, MARKER_SIDE_90, MARKER_SIDE_93, MARKER_SIDE_95, MARKER_AREA_80, MARKER_AREA_90, MARKER_AREA_925,
       MARKER_AREA_95, MARKER_PERCENTS };
enum { MARKER_PIXEL, MARKER_AREA_RATIO, MARKER_AREA_MAGNIFIED };                    /* how the size of a user marker is given */
enum { MARKER_WHOLE, MARKER_OF_1, MARKER_OF_2 };                                    /* a part of what */
enum { MARKER_CENTER, MARKER_UPPER_LEFT, MARKER_ON_1, MARKER_ON_2 };                /* and its place */

/* The settings: numbers of the choices above, and where nothing else stands the number itself */
enum
{
    MARKERS_SHOW,               /* bit 0 rear screen, bit 1 viewfinder */
    MARKERS_CENTER, MARKERS_CENTER_TYPE, MARKERS_HORIZONTAL, MARKERS_VERTICAL, MARKERS_GRID,
    MARKERS_ASPECT, MARKERS_RATIO, MARKERS_WIDE, MARKERS_HIGH,      /* own ratio: hundredths, 1 to 999 */
    MARKERS_SAFE, MARKERS_BASIS, MARKERS_PERCENT,                   /* basis 1: the part that the aspect marker marks */
    MARKERS_COMMON
};
enum
{
    MARKER_COLOUR, MARKER_SIZE_BY, MARKER_AREA, MARKER_MAGNIFICATION,       /* 50 to 150 % */
    MARKER_WIDTH, MARKER_HEIGHT,                                            /* points of a picture 1080 high, even */
    MARKER_RATIO, MARKER_WIDE, MARKER_HIGH, MARKER_PLACE_BY,
    MARKER_X, MARKER_Y,                                                     /* from the center, y upwards */
    MARKER_LEFT, MARKER_TOP,                                                /* from the upper left corner */
    MARKER_SETTINGS
};
#define MARKER_USERS 3u

struct cine_marker_settings
{
    int common[MARKERS_COMMON];
    int user[MARKER_USERS][MARKER_SETTINGS];
};

struct cine_marker_picture
{
    uint32_t canvas_w, canvas_h;        /* of the display */
    uint32_t x, y, w, h;                /* the part of the live picture on it that is recorded */
};
struct cine_marker_box { uint16_t x, y, w, h, colour; };      /* a line or a masked part, always inside the picture */
#define MARKER_BOXES 28u        /* aspect 2, safe area 4, grid 4, lines 2, center 4, three frames of 4; a mask takes 4 instead of 2 */

/* The least, the most and the start value of a setting. user: number of the frame, or MARKER_USERS for the common ones */
struct cine_marker_limits { int16_t least, most, start; };
struct cine_marker_limits cine_markers_plan_limits(uint32_t user, uint32_t setting);
/* The same start values, for the menu: the settings file has only what differs from them */
#define MARKERS_START { [MARKERS_SHOW] = 3, [MARKERS_RATIO] = MARKER_239, [MARKERS_WIDE] = 100, [MARKERS_HIGH] = 100, [MARKERS_PERCENT] = MARKER_SIDE_95 }
#define MARKER_USER_START(size) { [MARKER_MAGNIFICATION] = 95, [MARKER_WIDTH] = size, [MARKER_HEIGHT] = size, [MARKER_RATIO] = MARKER_239, \
    [MARKER_WIDE] = 100, [MARKER_HIGH] = 100 }
/* The settings come from a file: puts the start value in place of each one outside its limits. How many were */
uint32_t cine_markers_plan_repair(struct cine_marker_settings *settings);
/* The rectangles from the bottom to the top. settings: checked. How many */
uint32_t cine_markers_plan_make(const struct cine_marker_settings *settings, const struct cine_marker_picture *picture, struct cine_marker_box *boxes);

/* ---- cine_markers.c ---- */

enum cine_markers_why { MARKERS_SEEN, MARKERS_NOT_WANTED, MARKERS_NONE, MARKERS_OTHER_DISPLAY, MARKERS_NO_PICTURE, MARKERS_MAGNIFIED };

struct cine_markers
{
    uint32_t why, boxes;                /* enum cine_markers_why; rectangles in the list */
    uint32_t mark;                      /* 1: with a mark for Spot or Select Line */
    uint32_t steady, again, any, since; /* ticks */
    uint32_t masks, masks_wait;         /* 1: Canon's palettes have our two shades; 2: somebody else uses the entries: 50% is shown, asked again */
    volatile uint32_t drawn;            /* for the log: how often Canon's loop got the longer list, */
    uint32_t drawn_before;              /* and how often before the present list was made */
};
extern struct cine_markers cine_markers;
/* Every 20 ms on the task */
void cine_markers_tick(const struct cine_camera *camera, const struct cine_marker_settings *settings);

/* The hook asks this on Canon's task, before it draws the layer: list[0] address of the objects, list[1] how many */
void cine_markers_list_replace(uint32_t list[2]);

#endif /* _cine_markers_h_ */
