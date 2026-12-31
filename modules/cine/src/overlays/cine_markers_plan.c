/* Markers, the calculator: from the choices and the place of the picture on the display to a list of colored rectangles. It draws nothing
 * and reads nothing but its arguments. See cine_markers.h.
 *
 * Places are signed, because a line can begin outside the picture before it is cut. An area is given by its first point and the first one
 * after it, so one with right <= left is empty. */
#include "cine_markers.h"

#define REFERENCE_HIGH 1080u            /* height of the picture in which the user gives places and sizes */
#define LOOK_HIGH 540u                  /* height of the display for which the thickness and the small shapes are given */
#define MILLION 1000000u

/* ---- the settings ---- */

#define COLOURS_ONLY MARKER_WHITE
static const struct cine_marker_limits common_limits[MARKERS_COMMON] =
{
    [MARKERS_SHOW]        = { 0, 3, 3 },
    [MARKERS_CENTER]      = { 0, COLOURS_ONLY, 0 },
    [MARKERS_CENTER_TYPE] = { 0, MARKER_DOT_2, MARKER_CROSS_1 },
    [MARKERS_HORIZONTAL]  = { 0, COLOURS_ONLY, 0 },
    [MARKERS_VERTICAL]    = { 0, COLOURS_ONLY, 0 },
    [MARKERS_GRID]        = { 0, COLOURS_ONLY, 0 },
    [MARKERS_ASPECT]      = { 0, MARKER_MASK_25, 0 },
    [MARKERS_RATIO]       = { 0, MARKER_CUSTOM, MARKER_239 },
    [MARKERS_WIDE]        = { 1, 999, 100 },
    [MARKERS_HIGH]        = { 1, 999, 100 },
    [MARKERS_SAFE]        = { 0, MARKER_MASK_25, 0 },
    [MARKERS_BASIS]       = { 0, 1, 0 },
    [MARKERS_PERCENT]     = { 0, MARKER_AREA_95, MARKER_SIDE_95 },
};
static const struct cine_marker_limits user_limits[MARKER_SETTINGS] =
{
    [MARKER_COLOUR]        = { 0, COLOURS_ONLY, 0 },
    [MARKER_SIZE_BY]       = { 0, MARKER_AREA_MAGNIFIED, MARKER_PIXEL },
    [MARKER_AREA]          = { 0, MARKER_WHOLE, MARKER_WHOLE },         /* and one more for each frame before it */
    [MARKER_MAGNIFICATION] = { 50, 150, 95 },
    [MARKER_WIDTH]         = { 2, 2048, 100 },
    [MARKER_HEIGHT]        = { 2, 1080, 100 },
    [MARKER_RATIO]         = { 0, MARKER_CUSTOM, MARKER_239 },
    [MARKER_WIDE]          = { 1, 999, 100 },
    [MARKER_HIGH]          = { 1, 999, 100 },
    [MARKER_PLACE_BY]      = { 0, MARKER_UPPER_LEFT, MARKER_CENTER },   /* the same */
    [MARKER_X]             = { -1024, 1024, 0 },
    [MARKER_Y]             = { -540, 540, 0 },
    [MARKER_LEFT]          = { 0, 2048, 0 },
    [MARKER_TOP]           = { 0, 1080, 0 },
};

/* Which values can this setting have, and with which does it start? The menu asks this, and so does the check of the settings file.
 * user: number of the frame, 0 to 2, or MARKER_USERS for the settings of all other markers. setting: MARKER_... or MARKERS_... A frame can count
 * from the ones before it, so the later ones have more choices for area and place. */
struct cine_marker_limits cine_markers_plan_limits(uint32_t user, uint32_t setting)
{
    if (user >= MARKER_USERS)
        return common_limits[setting];
    struct cine_marker_limits limits = user_limits[setting];
    if (setting == MARKER_AREA || setting == MARKER_PLACE_BY)
        limits.most += user;
    if (user == 2 && (setting == MARKER_WIDTH || setting == MARKER_HEIGHT))
        limits.start = 1000;
    return limits;
}

/* Puts the start value in place of a value outside of its limits. 1: it was wrong. */
static uint32_t repair_value(int *value, struct cine_marker_limits limits)
{
    if (*value >= limits.least && *value <= limits.most)
        return 0;
    *value = limits.start;
    return 1;
}

/* Checks all settings of the markers, because they come from a file that can hold anything. A wrong one gets its start value. Returns how many
 * were wrong. */
uint32_t cine_markers_plan_repair(struct cine_marker_settings *settings)
{
    uint32_t wrong = 0;
    for (uint32_t i = 0; i < MARKERS_COMMON; i++)
        wrong += repair_value(&settings->common[i], cine_markers_plan_limits(MARKER_USERS, i));
    for (uint32_t user = 0; user < MARKER_USERS; user++)
    {
        for (uint32_t i = 0; i < MARKER_SETTINGS; i++)
            wrong += repair_value(&settings->user[user][i], cine_markers_plan_limits(user, i));
        settings->user[user][MARKER_WIDTH] &= ~1;       /* only an even size has a middle; an odd one is no fault */
        settings->user[user][MARKER_HEIGHT] &= ~1;
    }
    return wrong;
}

/* ---- numbers ---- */

/* Width : height in thousandths, rounded down */
static const uint16_t ratios[MARKER_CUSTOM] =
{
    [MARKER_4_3] = 1333, [MARKER_13_9] = 1444, [MARKER_14_9] = 1555, [MARKER_16_9] = 1777, [MARKER_1375] = 1375, [MARKER_166] = 1660,
    [MARKER_175] = 1750, [MARKER_185] = 1850, [MARKER_190] = 1900, [MARKER_235] = 2350, [MARKER_239] = 2390, [MARKER_9_16] = 562,
    [MARKER_4_5] = 800, [MARKER_2_1] = 2000, [MARKER_1_1] = 1000,
};

/* Part of each side in millionths. For a percent of the area it is the square root, so that the area has that percent */
static const uint32_t safe_parts[MARKER_PERCENTS] =
{
    [MARKER_SIDE_80] = 800000, [MARKER_SIDE_88] = 880000, [MARKER_SIDE_90] = 900000, [MARKER_SIDE_93] = 930000, [MARKER_SIDE_95] = 950000,
    [MARKER_AREA_80] = 894427, [MARKER_AREA_90] = 948683, [MARKER_AREA_925] = 961769, [MARKER_AREA_95] = 974679,
};

/* The shapes a picture of the camera can have: the ratio as above, the same typed by the user with two decimals, and the width of a
 * picture of this shape that is REFERENCE_HIGH high. from: the least width for ten points of height; the limits lie between the shapes,
 * because the live picture is a few points off */
static const struct shape { uint16_t from, ratio, typed, wide; } shapes[] =
{
    { 18, 1900, 1900, 2048 },           /* 17:9, see picture_shape() */
    { 17, 1777, 1780, 1920 },
    { 14, 1500, 1500, 1620 },
    { 12, 1333, 1330, 1440 },
    {  0, 1000, 1000, 1080 },
};

struct area { uint32_t wide, high; };
/* A frame of the user in the reference picture: its size and its center, y down */
struct spot { struct area size; int32_t x, y; };
/* The list while it is made, with what every marker has to know about the picture */
struct sheet
{
    struct cine_marker_box *boxes;
    uint32_t count, colour;
    int32_t left, top, right, bottom, middle_x, middle_y;
    int32_t thick;                      /* of every line, always even */
};

/* Which shape has this live picture: 17:9, 16:9, 3:2, 4:3 or 1:1? Canon rounds the sizes of its pictures, so there is a fixed border between each
 * two shapes. That between 17:9 and 16:9 is 33 : 18. */
static const struct shape *picture_shape(const struct cine_marker_picture *picture)
{
    const struct shape *shape = shapes;
    if (18u * picture->w > 33u * picture->h)
        return shape;
    do
        shape++;
    while (10u * picture->w < shape->from * picture->h);
    return shape;
}

/* A length for a display LOOK_HIGH high, on this display: the nearest whole number of steps, at least one */
static int32_t scaled_length(uint32_t length, uint32_t step, uint32_t display_high)
{
    const uint32_t steps = (2u * length * display_high + LOOK_HIGH * step) / (2u * LOOK_HIGH * step);
    return step * (steps ? steps : 1u);
}

/* The ratio that the user has chosen, width : height in thousandths. choice: MARKER_4_3 to MARKER_CUSTOM. wide, high: the user's own ratio, only
 * for MARKER_CUSTOM. */
static uint32_t chosen_ratio(int choice, int wide, int high)
{
    return choice < MARKER_CUSTOM ? ratios[choice] : 1000u * wide / high;
}

/* The largest part of an area that has the ratio */
static void fit_area(struct area *area, uint32_t ratio)
{
    if (1000u * area->wide / area->high > ratio)
    {
        area->wide = area->high * ratio / 1000u;
        return;
    }
    const uint32_t high = 1000u * area->wide / ratio;
    if (high < area->high)              /* a height that would grow by rounding stays */
        area->high = high;
}

/* ---- rectangles ---- */

/* Cut at the edges of the picture: a marker never stands on the black borders. Nothing is added when nothing is left */
static void add_box(struct sheet *sheet, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    if (left < sheet->left)
        left = sheet->left;
    if (top < sheet->top)
        top = sheet->top;
    if (right > sheet->right)
        right = sheet->right;
    if (bottom > sheet->bottom)
        bottom = sheet->bottom;
    if (left >= right || top >= bottom || sheet->count == MARKER_BOXES)
        return;
    sheet->boxes[sheet->count++] = (struct cine_marker_box){ left, top, right - left, bottom - top, sheet->colour };
}

/* Lines whose middle is at x or y */
static void add_upright(struct sheet *sheet, int32_t x, int32_t top, int32_t bottom)
{
    add_box(sheet, x - sheet->thick / 2, top, x + sheet->thick / 2, bottom);
}

/* Adds a level line. y: its middle. left, right: its ends. */
static void add_level(struct sheet *sheet, int32_t y, int32_t left, int32_t right)
{
    add_box(sheet, left, y - sheet->thick / 2, right, y + sheet->thick / 2);
}

/* Two lines through the whole picture, as far on one side of its middle as on the other */
static void add_upright_pair(struct sheet *sheet, int32_t distance)
{
    add_upright(sheet, sheet->middle_x - distance, sheet->top, sheet->bottom);
    add_upright(sheet, sheet->middle_x + distance, sheet->top, sheet->bottom);
}

/* Adds two level lines through the whole picture, as far above its middle as below. distance: from the middle. */
static void add_level_pair(struct sheet *sheet, int32_t distance)
{
    add_level(sheet, sheet->middle_y - distance, sheet->left, sheet->right);
    add_level(sheet, sheet->middle_y + distance, sheet->left, sheet->right);
}

/* Four lines; the place and the size are those of the outer edge */
static void add_frame(struct sheet *sheet, int32_t left, int32_t top, int32_t wide, int32_t high)
{
    const int32_t right = left + wide, bottom = top + high, thick = sheet->thick;
    add_box(sheet, left, top, right, top + thick);
    add_box(sheet, left, bottom - thick, right, bottom);
    add_box(sheet, left, top, left + thick, bottom);
    add_box(sheet, right - thick, top, right, bottom);
}

/* A mask: all of the picture but a window */
static void add_outside(struct sheet *sheet, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    add_box(sheet, sheet->left, sheet->top, sheet->right, top);
    add_box(sheet, sheet->left, bottom, sheet->right, sheet->bottom);
    add_box(sheet, sheet->left, sheet->top, left, sheet->bottom);
    add_box(sheet, right, sheet->top, sheet->right, sheet->bottom);
}

/* ---- the markers of the whole picture ---- */

/* The part that the aspect marker marks. 0: that is the whole picture, because it has this ratio already */
static uint32_t fit_part(const int *common, const struct cine_marker_picture *picture, struct area *part)
{
    const struct shape *shape = picture_shape(picture);
    const uint32_t ratio = chosen_ratio(common[MARKERS_RATIO], common[MARKERS_WIDE], common[MARKERS_HIGH]);
    *part = (struct area){ picture->w, picture->h };
    if (ratio == shape->ratio || ratio == shape->typed)
        return 0;
    fit_area(part, ratio);
    return 1;
}

/* A line at each side of the part, or a mask that also covers the places of the lines */
static void add_aspect(struct sheet *sheet, const int *common, const struct cine_marker_picture *picture)
{
    struct area part;
    if (common[MARKERS_ASPECT] == MARKER_OFF || !fit_part(common, picture, &part))
        return;
    const int32_t wide = part.wide / 2u, high = part.high / 2u, line = sheet->thick / 2, narrower = part.wide < picture->w;
    sheet->colour = common[MARKERS_ASPECT];
    if (sheet->colour < MARKER_MASK_100)
    {
        if (narrower)
            add_upright_pair(sheet, wide);
        else
            add_level_pair(sheet, high);
    }
    else if (narrower)
        add_outside(sheet, sheet->middle_x - wide + line, sheet->top, sheet->middle_x + wide - line, sheet->bottom);
    else
        add_outside(sheet, sheet->left, sheet->middle_y - high + line, sheet->right, sheet->middle_y + high - line);
}

/* A frame around the part that a television surely shows, or a mask outside it */
static void add_safe_area(struct sheet *sheet, const int *common, const struct cine_marker_picture *picture)
{
    if (common[MARKERS_SAFE] == MARKER_OFF)
        return;
    struct area base = { picture->w, picture->h };
    if (common[MARKERS_BASIS] && common[MARKERS_ASPECT] != MARKER_OFF)
        fit_part(common, picture, &base);
    const uint32_t part = safe_parts[common[MARKERS_PERCENT]];
    int32_t wide = base.wide * part / MILLION, high = base.high * part / MILLION;
    sheet->colour = common[MARKERS_SAFE];
    if (sheet->colour >= MARKER_MASK_100)
    {
        add_outside(sheet, sheet->middle_x - wide / 2, sheet->middle_y - high / 2, sheet->middle_x + wide / 2, sheet->middle_y + high / 2);
        return;
    }
    wide += 2 * sheet->thick;           /* the lines lie outside of the part */
    high += 2 * sheet->thick;
    add_frame(sheet, sheet->middle_x - wide / 2, sheet->middle_y - high / 2, wide, high);
}

/* Adds the grid, the horizontal and the vertical line, each in the color that the user has given it. The grid stands at the thirds of the picture. */
static void add_lines(struct sheet *sheet, const int *common, const struct cine_marker_picture *picture)
{
    if ((sheet->colour = common[MARKERS_GRID]))
    {
        add_upright_pair(sheet, picture->w / 6u);
        add_level_pair(sheet, picture->h / 6u);
    }
    if ((sheet->colour = common[MARKERS_HORIZONTAL]))
        add_level(sheet, sheet->middle_y, sheet->left, sheet->right);
    if ((sheet->colour = common[MARKERS_VERTICAL]))
        add_upright(sheet, sheet->middle_x, sheet->top, sheet->bottom);
}

/* A dot, or a cross of which only the outer ends are there, each as long as arm; arm = whole: no gap */
static void add_center(struct sheet *sheet, const int *common, uint32_t display_high)
{
    if (!(sheet->colour = common[MARKERS_CENTER]))
        return;
    const uint32_t type = common[MARKERS_CENTER_TYPE], cross = type == MARKER_CROSS_1 || type == MARKER_CROSS_2;
    const int32_t whole = scaled_length(cross ? 30u : type == MARKER_DOT_1 ? 2u : 4u, 2u, display_high);
    const int32_t left = sheet->middle_x - whole / 2, top = sheet->middle_y - whole / 2;
    if (!cross)
    {
        add_box(sheet, left, top, left + whole, top + whole);
        return;
    }
    const int32_t arm = type == MARKER_CROSS_1 ? whole : scaled_length(10u, 1u, display_high);
    add_level(sheet, sheet->middle_y, left, left + arm);
    add_upright(sheet, sheet->middle_x, top, top + arm);
    if (arm == whole)
        return;
    add_level(sheet, sheet->middle_y, left + whole - arm, left + whole);
    add_upright(sheet, sheet->middle_x, top + whole - arm, top + whole);
}

/* ---- the three frames of the user ---- */

/* spots: the frames before this one, from which it may take its area and its place */
static struct spot user_frame(const int *user, const struct spot *spots, uint32_t reference_wide)
{
    struct spot spot = { { user[MARKER_WIDTH], user[MARKER_HEIGHT] }, 0, 0 };
    if (user[MARKER_SIZE_BY] != MARKER_PIXEL)
    {
        spot.size = user[MARKER_AREA] == MARKER_WHOLE ? (struct area){ reference_wide, REFERENCE_HIGH } : spots[user[MARKER_AREA] - MARKER_OF_1].size;
        if (user[MARKER_SIZE_BY] == MARKER_AREA_RATIO)
            fit_area(&spot.size, chosen_ratio(user[MARKER_RATIO], user[MARKER_WIDE], user[MARKER_HIGH]));
        else
        {
            spot.size.wide = spot.size.wide * user[MARKER_MAGNIFICATION] / 100u;
            spot.size.high = spot.size.high * user[MARKER_MAGNIFICATION] / 100u;
        }
        spot.size.wide += !spot.size.wide;      /* an extreme ratio can leave nothing */
        spot.size.high += !spot.size.high;
    }
    switch (user[MARKER_PLACE_BY])
    {
        case MARKER_CENTER:
            spot.x = (int32_t)(reference_wide / 2u) + user[MARKER_X];
            spot.y = (int32_t)(REFERENCE_HIGH / 2u) - user[MARKER_Y];
            break;
        case MARKER_UPPER_LEFT:
            spot.x = user[MARKER_LEFT] + (int32_t)(spot.size.wide / 2u);
            spot.y = user[MARKER_TOP] + (int32_t)(spot.size.high / 2u);
            break;
        default:
            spot.x = spots[user[MARKER_PLACE_BY] - MARKER_ON_1].x;
            spot.y = spots[user[MARKER_PLACE_BY] - MARKER_ON_1].y;
    }
    return spot;
}

/* From the reference picture to the one on this display: a frame that lies half inside and half outside of its edge */
static void add_user_frame(struct sheet *sheet, const struct spot *spot, const struct cine_marker_picture *picture, int32_t reference_wide)
{
    const int32_t left = (spot->x - (int32_t)(spot->size.wide / 2u)) * (int32_t)picture->w / reference_wide;
    const int32_t top = (spot->y - (int32_t)(spot->size.high / 2u)) * (int32_t)picture->h / (int32_t)REFERENCE_HIGH;
    const int32_t wide = spot->size.wide * picture->w / reference_wide, high = spot->size.high * picture->h / REFERENCE_HIGH;
    const int32_t thick = sheet->thick;
    add_frame(sheet, sheet->left + left - thick / 2, sheet->top + top - thick / 2, wide + thick, high + thick);
}

/* Makes the list of all lines and areas for the user's markers, in the order in which they are drawn: masks first, the first frame of the user
 * last.
 * settings: checked with cine_markers_plan_repair(). picture: where the live picture is on the display. boxes: gets the list, it has to have room for
 * MARKER_BOXES.
 * Returns how many there are. */
uint32_t cine_markers_plan_make(const struct cine_marker_settings *settings, const struct cine_marker_picture *picture, struct cine_marker_box *boxes)
{
    const uint32_t reference_wide = picture_shape(picture)->wide;
    struct sheet sheet = { .boxes = boxes, .left = picture->x, .top = picture->y, .right = picture->x + picture->w,
        .bottom = picture->y + picture->h, .middle_x = picture->x + picture->w / 2u, .middle_y = picture->y + picture->h / 2u,
        .thick = scaled_length(2u, 2u, picture->canvas_h) };
    struct spot spots[MARKER_USERS];

    /* What comes later lies on top: masks first, so that they cover no line */
    add_aspect(&sheet, settings->common, picture);
    add_safe_area(&sheet, settings->common, picture);
    add_lines(&sheet, settings->common, picture);
    add_center(&sheet, settings->common, picture->canvas_h);
    /* All three are calculated, because one can count from another that is off. The first one lies on top */
    for (uint32_t i = 0; i < MARKER_USERS; i++)
        spots[i] = user_frame(settings->user[i], spots, reference_wide);
    for (uint32_t i = MARKER_USERS; i-- > 0;)
        if ((sheet.colour = settings->user[i][MARKER_COLOUR]))
            add_user_frame(&sheet, &spots[i], picture, reference_wide);
    return sheet.count;
}
