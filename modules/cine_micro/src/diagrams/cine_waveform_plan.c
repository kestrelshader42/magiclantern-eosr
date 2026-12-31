/* What a choice of the user means for the unit and for the layer of the display: kind, size, place, colors. Only calculation. See cine_waveform.h */
#include "cine_waveform_inside.h"

volatile uint32_t cine_selected_line = 0x8000u;      /* the middle */

/* ---- settings of the unit and of the layer ---- */

#define CELLS 512u      /* from one line of the map to the next */
#define LINES 128u
#define SIDE 256u       /* of the vectorscope, in cells and lines */
#define BACKGROUND 153u         /* of 255: behind the map the picture is darker, but there */
#define SPOT_ON 0x100u

/* Writes a color in the form that the display wants: red, green, blue and opacity, a word each.
 * to: gets the four words. rgb: the color as 0xRRGGBB. opacity: 0 to 255. */
static void split_color(uint32_t *to, uint32_t rgb, uint32_t opacity)
{
    to[0] = rgb >> 16 & 0xFFu;
    to[1] = rgb >> 8 & 0xFFu;
    to[2] = rgb & 0xFFu;
    to[3] = opacity;
}

/* The rear screen and the viewfinder in points. left, right: so far from the sides a diagram stands */
static const struct display { uint16_t width, height, left, right; } displays[2] = {
    { CINE_REAR_WIDTH, CINE_REAR_HEIGHT, CINE_REAR_MARGINS },
    { CINE_FINDER_WIDTH, CINE_FINDER_HEIGHT, CINE_FINDER_MARGINS },
};

/* Left edge of a diagram in the middle */
static uint32_t center_left(const struct display *display, uint32_t wide)
{
    const uint32_t left = (display->width - wide) / 2u;
    return left & 15u ? (left & ~15u) + 4u : left;
}

/* The left edge of a diagram that stands at a side, in points of the display. choice: tells which side. wide: how wide the diagram is. */
static uint32_t side_left(const struct display *display, uint32_t choice, uint32_t wide)
{
    return CINE_CHOICE_LEFT(choice) ? display->left : display->width - display->right - wide;
}

/* The vectorscope has the same size on the display with each gain: 1, 2 or 4 points for a cell, and then only its middle is seen. 2x and
 * full are twice as large, at the side or in the middle; the display has no 8 points for a cell, so there gain ends at 2x */
static void make_vector_layer(uint32_t choice, const struct display *display, uint32_t *layer)
{
    static const uint8_t larger[] = { 0, CINE_TWICE_WIDE | CINE_TWICE_HIGH, CINE_FOUR_WIDE | CINE_FOUR_HIGH };
    const uint32_t gain = CINE_CHOICE_GAIN(choice), size = CINE_CHOICE_SIZE(choice), twice = size != CINE_SIZE_NORMAL;
    const uint32_t cells = SIDE >> gain, side = SIDE << twice;
    layer[4] = layer[5] = SIDE;
    layer[6] = layer[7] = (SIDE - cells) / 2u;
    layer[CINE_LAYER_X] = size == CINE_SIZE_FULL ? center_left(display, side) : side_left(display, choice, side);
    layer[CINE_LAYER_Y] = (display->height - side) / 2u;
    layer[CINE_LAYER_COLUMNS] = layer[CINE_LAYER_LINES] = cells;
    layer[CINE_LAYER_LARGER] = larger[gain + twice];
}

/* Size and place on the display for everything that has the form of a waveform, the histogram too. The vectorscope has make_vector_layer().
 * choice: size and side. display: the display in points. layer: gets the numbers for Canon's function, all others in it are 0 before. */
static void make_waveform_layer(uint32_t choice, const struct display *display, uint32_t *layer)
{
    /* half as wide; twice as high; twice as wide and four times as high, or only that where the display is too narrow */
    static const uint8_t larger[] = { [CINE_SIZE_NORMAL] = CINE_HALF_AS_WIDE, [CINE_SIZE_TWICE] = CINE_TWICE_HIGH,
        [CINE_SIZE_FULL] = CINE_TWICE_WIDE | CINE_FOUR_HIGH };
    const uint32_t size = CINE_CHOICE_SIZE(choice), type = CINE_CHOICE_TYPE(choice);
    const uint32_t parade = type == CINE_RGB || type == CINE_YPBPR || type == CINE_HISTOGRAM_RGB, cells = parade ? CELLS / 4u * 3u : CELLS;
    const uint32_t narrow = size == CINE_SIZE_FULL && 2u * cells > display->width;
    const uint32_t wide = size == CINE_SIZE_NORMAL ? cells / 2u : size == CINE_SIZE_TWICE || narrow ? cells : 2u * cells, high = LINES << size;
    layer[4] = CELLS;
    layer[5] = LINES;
    layer[CINE_LAYER_X] = size == CINE_SIZE_FULL ? center_left(display, wide) : side_left(display, choice, wide);
    layer[CINE_LAYER_Y] = (display->height - high) / 2u;
    layer[CINE_LAYER_COLUMNS] = cells;
    /* With gain the unit counts all other levels into the lowest line, where they would look like a dark part of the picture */
    layer[CINE_LAYER_LINES] = CINE_CHOICE_GAIN(choice) ? LINES - 1u : LINES;
    layer[CINE_LAYER_LARGER] = narrow ? CINE_FOUR_HIGH : larger[size];
}

/* A square in the middle, a fifth of the height. Where the unit counts a wider picture than it gets, the square has to be wider too */
static void make_spot_edges(struct cine_plan *plan)
{
    const uint32_t half = plan->area[5] / 10u, wide = half * plan->area[4] / plan->area[2];
    plan->edges[0] = plan->area[4] / 2u - wide;
    plan->edges[1] = plan->area[4] / 2u + wide;
    plan->edges[2] = plan->area[5] / 2u - half;
    plan->edges[3] = plan->area[5] / 2u + half;
}

/* From 2160 lines on the unit takes only even ones: there an odd one goes one up */
uint32_t cine_plan_line(uint32_t place, uint32_t height)
{
    const uint32_t even = height >= 2160u;
    uint32_t line = ((place & 0xFFFFu) * height + (even ? 0 : 0x8000u)) >> 16;
    if (even)
        line += line & 1u;
    const uint32_t last = height - 1u - even;
    return line < last ? line : last;
}

/* Can the unit and the display do this choice at all? The page Cine offers only possible ones, but a settings file can hold anything. 1: yes. */
static uint32_t choice_is_possible(uint32_t choice)
{
    const uint32_t type = CINE_CHOICE_TYPE(choice), size = CINE_CHOICE_SIZE(choice), gain = CINE_CHOICE_GAIN(choice), y = CINE_CHOICE_Y(choice);
    if (type > CINE_CIE || size > CINE_SIZE_FULL || gain > 2u || y > 6u || CINE_CHOICE_OPACITY(choice) > 5u
        || CINE_CHOICE_ATTACK(choice) > 2u || CINE_CHOICE_FADE(choice) > 2u)
        return 0;
    if (type == CINE_VECTOR)
        return size == CINE_SIZE_NORMAL || gain <= 1u;
    if (type >= CINE_HISTOGRAM)
        return !gain;
    return gain != 1u || y <= CINE_Y_TWICE_MOST;
}

static const uint8_t kinds[] =   /* what the unit is told. The drawn diagrams have none */
{
    [CINE_LINE]   = 0,
    [CINE_RGB]    = CINE_UNIT_KIND_RGB,
    [CINE_YPBPR]  = CINE_UNIT_KIND_YPBPR,
    [CINE_VECTOR] = CINE_UNIT_KIND_VECTOR,
    [CINE_SELECT] = CINE_UNIT_KIND_SELECT,
    [CINE_CIE]    = 0,
};
static const uint8_t percents[] = { 0, 15, 30, 45, 50, 60, 75 };      /* where the enlarged part of the levels begins */
static const uint8_t opacities[] = { 153, 255, 204, 153, 102, 51 };   /* standard, 100, 80, 60, 40, 20 percent of 255 */
static const uint32_t quarters[][4] =   /* the colours of the four quarters of the map */
{
    [CINE_LINE]          = { 0x00FF00, 0x00FF00, 0x00FF00, 0x00FF00 },
    [CINE_RGB]           = { 0xFF0000, 0x00FF00, 0x0000FF, 0x00FF00 },     /* the last quarter stays empty */
    [CINE_YPBPR]         = { 0x00FF00, 0x0000FF, 0xFF0000, 0x00FF00 },
    [CINE_VECTOR]        = { 0x00FF00, 0x00FF00, 0x00FF00, 0x00FF00 },
    [CINE_SELECT]        = { 0x00FF00, 0x00FF00, 0x00FF00, 0x00FF00 },
    [CINE_HISTOGRAM]     = { 0xE0E0E0, 0xE0E0E0, 0xE0E0E0, 0xE0E0E0 },
    [CINE_HISTOGRAM_RGB] = { 0xFF0000, 0x00FF00, 0x0000FF, 0x00FF00 },
    [CINE_CIE]           = { 0x00FF00, 0x00FF00, 0x00FF00, 0x00FF00 },
};

/* Makes the plan of a diagram: every number that the unit, the colors and the layer on the display get for the user's choice. It changes nothing
 * on the camera.
 * choice: made with CINE_CHOICE_MAKE() and the bits behind it. width, height: the live picture. For histogram and CIE diagram any size will do.
 * display: 0 rear screen, 1 viewfinder. plan: gets the numbers.
 * Returns 1: ready. 0: the unit cannot take this picture size, or the choice is not possible. Then the plan must not be used. */
uint32_t cine_plan_make(uint32_t choice, uint32_t width, uint32_t height, uint32_t display, struct cine_plan *plan)
{
    const uint32_t type = CINE_CHOICE_TYPE(choice), gain = CINE_CHOICE_GAIN(choice), drawn = type >= CINE_HISTOGRAM;
    if (drawn)      /* no picture goes into the unit: any size will do */
    {
        width = 2048;
        height = 1080;
    }
    const uint32_t counted = drawn ? width : cine_picture_counted_width(width, height);
    if (!counted || display > 1u || !choice_is_possible(choice))
        return 0;

    uint32_t *area = plan->area, *layer = plan->layer;
    area[0] = area[1] = 0;
    area[2] = width;
    area[3] = height;
    area[4] = counted;
    area[5] = height;
    area[6] = kinds[type];
    /* Canon's function takes the address of the vectorscope 256 lines too far on, and the unit goes back by as much in the middle of
     * the map: so this must be 256 for it. With another number the unit writes in front of the map */
    area[7] = type == CINE_VECTOR ? SIDE : CELLS;
    plan->levels[0] = type == CINE_VECTOR ? 0 : gain;
    plan->levels[1] = plan->levels[0] ? percents[CINE_CHOICE_Y(choice)] : 0;
    plan->spot = (choice & CINE_SPOT) && (type == CINE_LINE || type == CINE_VECTOR) ? SPOT_ON : 0;
    make_spot_edges(plan);
    plan->line = type == CINE_SELECT ? cine_plan_line(cine_selected_line, height) : 0;
    plan->opacity = opacities[CINE_CHOICE_OPACITY(choice)];

    plan->moves = CINE_CHOICE_SIZE(choice) == CINE_SIZE_FULL ? CINE_MOVES_NOT : (type == CINE_VECTOR || type == CINE_CIE ? CINE_MOVES_VECTOR
        : CINE_MOVES_WAVEFORM) + (display ? CINE_MOVES_FINDER : 0u);
    plan->colour[0] = display;
    split_color(plan->colour + 1, 0, BACKGROUND);
    split_color(plan->colour + 5, plan->spot || type == CINE_CIE ? 0xFF0000 : 0xB0B0B0, 255);
    for (uint32_t i = 0; i < 4; i++)
        split_color(plan->colour + 9 + 4 * i, quarters[type][i], 255);

    for (uint32_t i = 0; i < LENGTH(plan->layer); i++)
        layer[i] = 0;
    layer[CINE_LAYER_DISPLAY] = display;
    if (type == CINE_VECTOR || type == CINE_CIE)
        make_vector_layer(choice, &displays[display], layer);
    else
        make_waveform_layer(choice, &displays[display], layer);
    plan->home[0] = layer[CINE_LAYER_X];
    plan->home[1] = layer[CINE_LAYER_Y];
    return 1;
}

/* The size in points of the display: the cells of the map, made larger or half as wide */
void cine_plan_size(const struct cine_plan *plan, uint32_t size[2])
{
    const uint32_t larger = plan->layer[CINE_LAYER_LARGER], lines = plan->layer[CINE_LAYER_LINES];
    size[0] = (plan->layer[CINE_LAYER_COLUMNS] << (larger & CINE_FOUR_WIDE ? 2 : larger & CINE_TWICE_WIDE ? 1 : 0)) >> (larger & CINE_HALF_AS_WIDE ? 1 : 0);
    size[1] = (lines + (lines & 1u)) << (larger & CINE_FOUR_HIGH ? 2 : larger & CINE_TWICE_HIGH ? 1 : 0);
}

/* ---- a diagram that was moved ---- */

volatile uint32_t cine_position[CINE_MOVES_NOT];

/* Keeps a place between two limits. When the diagram is larger than the room, it goes into the middle. */
static uint32_t clamp(int32_t value, uint32_t least, uint32_t most)
{
    if (most < least)   /* larger than the picture: in its middle */
        return (least + most) / 2u;
    return value < (int32_t)least ? least : value > (int32_t)most ? most : (uint32_t)value;
}

#define STEP 16u    /* points: the display wants steps of so many to the side */

/* The points for one step of the numbers in cine_position. They are bytes, and the viewfinder has more than 4 x 255 points */
static uint32_t position_step(const struct cine_plan *plan)
{
    return plan->layer[CINE_LAYER_DISPLAY] ? 8u : 4u;
}

/* The corner of a diagram whose middle is to be there: inside the picture */
static void clamp_corner(const struct cine_plan *plan, int32_t x, int32_t y, uint32_t to[2])
{
    static const struct room { uint16_t left, right, top, bottom; } rooms[] = { CINE_FREE, CINE_FINDER_FREE };
    const struct room room = rooms[plan->layer[CINE_LAYER_DISPLAY] != 0];
    uint32_t size[2];
    cine_plan_size(plan, size);
    to[0] = ((clamp(x - (int32_t)(size[0] / 2u), room.left, room.right - size[0]) - room.left) & ~(STEP - 1u)) + room.left;
    to[1] = clamp(y - (int32_t)(size[1] / 2u), room.top, room.bottom - size[1]) & ~(position_step(plan) - 1u);
}

/* Turns a place on the display into the number that is stored for it, for a diagram that the user moves.
 * x, y: where the middle of the diagram shall be, in points of the display. It is kept inside of the picture. Returns the number, in the form of
 * cine_position. */
uint32_t cine_plan_position_near(const struct cine_plan *plan, int32_t x, int32_t y)
{
    uint32_t size[2], to[2];
    cine_plan_size(plan, size);
    clamp_corner(plan, x, y, to);
    return (to[0] + size[0] / 2u) / position_step(plan) | (to[1] + size[1] / 2u) / position_step(plan) << 8;
}

/* Where is the left upper corner of a diagram with this stored place? place: a number in the form of cine_position. 0: where it stands when nobody
 * has moved it. to: gets column and line. */
static void corner_of_position(const struct cine_plan *plan, uint32_t place, uint32_t to[2])
{
    if (place)
        clamp_corner(plan, (place & 0xFFu) * position_step(plan), (place >> 8 & 0xFFu) * position_step(plan), to);
    else
    {
        to[0] = plan->home[0];
        to[1] = plan->home[1];
    }
}

/* Where is the left upper corner of this diagram to stand now? Looks at the place that the user has given it. A diagram over the whole picture
 * cannot be moved. to: gets column and line in points of the display. */
void cine_plan_corner(const struct cine_plan *plan, uint32_t to[2])
{
    corner_of_position(plan, plan->moves == CINE_MOVES_NOT ? 0 : cine_position[plan->moves], to);
}

/* Moves a stored place by some steps, for a diagram that is moved with the buttons.
 * place: from where, in the form of cine_position. right, down: steps of 16 points, negative for left and up. Returns the new number. */
uint32_t cine_plan_position_move(const struct cine_plan *plan, uint32_t place, int32_t right, int32_t down)
{
    uint32_t size[2], at[2];
    cine_plan_size(plan, size);
    corner_of_position(plan, place, at);
    return cine_plan_position_near(plan, (int32_t)(at[0] + size[0] / 2u) + right * (int32_t)STEP, (int32_t)(at[1] + size[1] / 2u) + down * (int32_t)STEP);
}

/* Has the user moved this diagram since it was put on the display? 1: yes, it has to be shown again at its new place. */
uint32_t cine_plan_position_has_changed(const struct cine_plan *plan)
{
    uint32_t to[2];
    cine_plan_corner(plan, to);
    return to[0] != plan->layer[CINE_LAYER_X] || to[1] != plan->layer[CINE_LAYER_Y];
}
