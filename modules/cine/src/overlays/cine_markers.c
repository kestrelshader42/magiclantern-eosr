/* Markers over the live picture: when and where they stand, and how they reach the display. See cine_markers.h.
 *
 * Canon's task DrawFrame draws the focus frames into a layer of its own: a loop goes through a table of ten objects. The hook gives that
 * loop a longer table, our lines and areas first, then Canon's ten, so that Canon's frames lie on top. Nothing of the live picture is
 * read or written.
 *
 * What the diagram counts apart is marked in the same way: the square of Spot and the line of Select Line, in orange, while the diagram is
 * on the display. Without it nobody could tell which part of the scene that trace belongs to.
 *
 * Two tasks: ours looks at the settings and at the place of the picture, makes the list "ready" and asks Canon to draw again; at that
 * moment the hook copies it to "drawn". Neither waits for the other: "turn" says whether the list is whole, and a drawing that comes too
 * early simply shows Canon's ten objects. */
#include "cine_waveform.h"
#include "cine_markers.h"

struct cine_markers cine_markers;

#define CANONS 10u                      /* objects in Canon's table, 12 bytes each: kind, address of the item, visible */
#define LINE 4u                         /* kinds of Canon's loop */
#define RECTANGLE 5u
#define TIMES 10u                       /* a drawing that is running clears a request at its end: so ask this many times, */
#define EVERY 5u                        /* this many ticks apart, */
#define EVERY_LATER 250u                /* and then each 5 s: all ten can be lost */
#define SHADES_AGAIN 250u               /* the two shades for the masks: after 5 s once more */

/* The live picture in Canon's record of the live view path: canvas, then from +10 on in points of the display the size of all that the
 * live view shows, the size of the part that is recorded, the place of that part in the whole, and its place on the display */
#define ROW 0x18Cu
#define ROW_WHOLE 0x10u
#define ROW_WINDOW 0x18u
#define ROW_INSIDE 0x20u
#define ROW_PLACE 0x28u
#define ROW_BYTES 0x30u
#define CANVAS_MOST 2048u

/* Canon loads four palettes of 64 colors into the display each time the layer opens. These two entries are empty in all four */
#define PALETTES 4u
#define ORANGE 38u
#define BLACK_50 36u                    /* Canon's own, always there */
#define PALETTE_BYTES 0x100u
#define MASK_75 40u
#define MASK_25 41u
#define BLACK_75 0xC0u                  /* a byte each for green, blue, red, opacity */
#define BLACK_25 0x40u

/* MARKER_OFF to MARKER_MASK_25 as entries of the palette: yellow, blue, green, red, black, gray, white are Canon's own colors */
static const uint8_t entries[MARKER_COLOURS] = { 0, 37, 34, 33, 38, 35, 39, 32, 35, MASK_75, 36, MASK_25 };

/* As Canon's loop reads them. Line: both ends; rectangle: x, y, width, height */
struct item
{
    uint32_t place[4];
    uint8_t look[4];                    /* line: color, thickness; rectangle: only outline, fill, color of the line, thickness */
};
struct object { uint32_t kind, item, visible; };
#define ITEMS (MARKER_BOXES + 1u)       /* the last one marks what the diagram counts apart */
struct drawing
{
    uint32_t count, canvas_w, canvas_h;
    uint32_t kind[ITEMS];
    struct item item[ITEMS];
};
static struct drawing ready;            /* our task writes it, Canon's copies */
static volatile uint32_t turn;          /* odd while our task writes */
static struct drawing drawn;            /* only Canon's task */
static volatile uint32_t plain;         /* Canon's task has drawn the layer without a marker, since the last publish_boxes() */
static struct object objects[ITEMS + CANONS];

/* Reads a word of Canon's, through the table cine_canon. */
static uint32_t word(uint32_t address)
{
    return cine_canon.read(address);
}

#define ADDRESS_OF(x) ((uint32_t)(uintptr_t)(x))

/* Gives Canon's loop our markers to draw. The hook at CINE_FRAMES_HOOK calls this in Canon's task DrawFrame, each time before Canon draws the
 * layer of the focus frames.
 * list: [0] address of the objects, [1] how many. They become our markers with Canon's own ten objects behind them. The two words stay as they are
 * when it is another list of Canon's, when there is no marker, when ours were made for the other display, or while our list is being written. Then
 * Canon draws what it always draws. */
void cine_markers_list_replace(uint32_t list[2])
{
    if (list[0] != CINE_FRAMES_OBJECTS || list[1] != CANONS)
        return;                         /* any other list goes on as it is */
    const uint32_t start = turn;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    drawn = ready;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    if ((start & 1u) || turn != start || drawn.count > ITEMS)
        return;                         /* being written: our task asks for the next drawing */
    if (!drawn.count)
    {
        plain = start;
        return;
    }
    if (word(CINE_FRAMES_CANVAS) != drawn.canvas_w || word(CINE_FRAMES_CANVAS + 4u) != drawn.canvas_h)
        return;                         /* made for the other display */
    uint32_t count = 0;
    for (; count < drawn.count; count++)
        objects[count] = (struct object){ drawn.kind[count], ADDRESS_OF(&drawn.item[count]), 1 };
    for (uint32_t from = list[0]; from < list[0] + CANONS * 12u; from += 12u)
        objects[count++] = (struct object){ word(from), word(from + 4u), word(from + 8u) };
    list[0] = ADDRESS_OF(objects);
    list[1] = count;
    cine_markers.drawn++;
}

/* The two shades for Mask 75% and 25%. First a look at all four palettes, then all are written or none. They are seen from the
 * next opening of the layer on */
static void write_shades(void)
{
    if (cine_markers.masks == 1 || (cine_markers.masks && ++cine_markers.masks_wait < SHADES_AGAIN))
        return;
    cine_markers.masks_wait = 0;
    cine_markers.masks = 1;
    for (uint32_t i = 0; i < PALETTES; i++)
        for (uint32_t entry = MASK_75; entry <= MASK_25; entry++)
            if (word(CINE_FRAMES_PALETTES + i * PALETTE_BYTES + 4u * entry))
                cine_markers.masks = 2;
    for (uint32_t i = 0; i < PALETTES && cine_markers.masks == 1; i++)
    {
        cine_canon.write(CINE_FRAMES_PALETTES + i * PALETTE_BYTES + 4u * MASK_75, BLACK_75);
        cine_canon.write(CINE_FRAMES_PALETTES + i * PALETTE_BYTES + 4u * MASK_25, BLACK_25);
    }
}

/* w x h is wide : high, two percent more or less, because Canon rounds its sizes */
static uint32_t has_shape(uint32_t w, uint32_t h, uint32_t wide, uint32_t high)
{
    const uint32_t a = w * high, b = h * wide;
    return (a > b ? a - b : b - a) * 50u <= b;
}

/* Canon made this row for a photo. The live view then shows 3:2, and the part that is recorded lies in it: 3:2, 16:9, 4:3 or 1:1. The
 * row of a movie can still be there after a change of the mode */
static uint32_t shows_photo(const struct cine_marker_picture *at, uint32_t row)
{
    const uint32_t w = word(row + ROW_WHOLE), h = word(row + ROW_WHOLE + 4u);
    if (w > at->canvas_w || h > at->canvas_h || !has_shape(w, h, 3, 2) || at->w > w || at->h > h
        || word(row + ROW_INSIDE) > w - at->w || word(row + ROW_INSIDE + 4u) > h - at->h)
        return 0;
    return has_shape(at->w, at->h, 3, 2) || has_shape(at->w, at->h, 16, 9) || has_shape(at->w, at->h, 4, 3) || has_shape(at->w, at->h, 1, 1);
}

/* 16:9 or 17:9 */
static uint32_t shows_movie(const struct cine_marker_picture *at)
{
    return at->w * 10u >= at->h * 17u && at->w * 10u <= at->h * 20u;
}

/* Has the user switched on at least one marker? A marker is on when it has a color. 1: yes. */
static uint32_t has_any_color(const struct cine_marker_settings *s)
{
    const int *c = s->common;
    return c[MARKERS_CENTER] || c[MARKERS_HORIZONTAL] || c[MARKERS_VERTICAL] || c[MARKERS_GRID] || c[MARKERS_ASPECT] || c[MARKERS_SAFE]
        || s->user[0][MARKER_COLOUR] || s->user[1][MARKER_COLOUR] || s->user[2][MARKER_COLOUR];
}

/* Where the picture is on the display in use, or why nothing may be drawn there */
static uint32_t find_picture(const struct cine_camera *camera, uint32_t display, struct cine_marker_picture *at)
{
    const uint32_t row = word(CINE_LIVE_PATH) + ROW;
    if (word(CINE_OUTPUT) != display)
        return MARKERS_OTHER_DISPLAY;
    if (!camera->live || !camera->idle || !cine_pointer_is_valid(row - ROW, ROW + ROW_BYTES))
        return MARKERS_NO_PICTURE;
    /* A photo that is magnified keeps the row of the whole picture, but the display shows a part of it. A movie has a row of its own */
    if (!camera->movie && (word(CINE_MAGNIFY_1) || word(CINE_MAGNIFY_2)))
        return MARKERS_MAGNIFIED;
    *at = (struct cine_marker_picture){ word(CINE_FRAMES_CANVAS), word(CINE_FRAMES_CANVAS + 4u), word(row + ROW_PLACE),
        word(row + ROW_PLACE + 4u), word(row + ROW_WINDOW), word(row + ROW_WINDOW + 4u) };
    /* While the display changes, canvas and row can be of different ones */
    if (word(row) != at->canvas_w || word(row + 4u) != at->canvas_h || at->canvas_w > CANVAS_MOST || at->canvas_h > CANVAS_MOST || !at->h
        || at->w > at->canvas_w || at->h > at->canvas_h || at->x > at->canvas_w - at->w || at->y > at->canvas_h - at->h)
        return MARKERS_NO_PICTURE;
    return (camera->movie ? shows_movie(at) : shows_photo(at, row)) ? MARKERS_SEEN : MARKERS_NO_PICTURE;
}

/* Why no marker of the user's may be drawn. picture: the answer of find_picture() */
static uint32_t why_no_markers(const struct cine_marker_settings *settings, uint32_t display, uint32_t picture)
{
    return !settings->common[MARKERS_SHOW] ? MARKERS_NOT_WANTED
        : !has_any_color(settings) ? MARKERS_NONE
        : !(settings->common[MARKERS_SHOW] >> display & 1) ? MARKERS_OTHER_DISPLAY
        : picture;
}

struct mark { uint32_t kind, x, y, w, h, thick; };      /* kind 0: none; a line: only its left end and w */

/* The part of the live picture that the diagram on this display counts apart. The unit counts in lines and columns of its own */
static void find_mark(uint32_t display, const struct cine_marker_picture *at, struct mark *mark)
{
    const struct cine_plan *plan = cine_displayed_plan();
    if (!plan || plan->layer[CINE_LAYER_DISPLAY] != display)
        return;
    const uint32_t *edges = plan->edges, wide = plan->area[4], high = plan->area[5];
    if (plan->area[6] == CINE_UNIT_KIND_SELECT && plan->area[3])
        *mark = (struct mark){ LINE, at->x, at->y + at->h * plan->line / plan->area[3], at->w, 0, 0 };
    else if (plan->spot && wide && high)
    {
        const uint32_t x = at->w * edges[0] / wide, y = at->h * edges[2] / high;
        *mark = (struct mark){ RECTANGLE, at->x + x, at->y + y, at->w * edges[1] / wide - x, at->h * edges[3] / high - y, 0 };
    }
    if (mark->kind)
        mark->thick = display ? 4 : 3;      /* the viewfinder has more points */
}

/* What decides the drawing */
struct wish
{
    uint32_t why, shades;               /* 1: the two for Mask 75% and 25% are there */
    struct mark mark;
    struct cine_marker_picture picture;
    struct cine_marker_settings settings;
};

/* Is something different between these two? 1: yes, the markers have to be drawn again. */
static uint32_t wishes_differ(const struct wish *a, const struct wish *b)
{
    const uint32_t *x = (const uint32_t *)a, *y = (const uint32_t *)b;     /* only words of 32 bits, no gaps */
    for (uint32_t i = 0; i < sizeof(*a) / 4u; i++)
        if (x[i] != y[i])
            return 1;
    return 0;
}

/* The color of the mark for what the diagram counts apart: orange. When a marker has it, the first of these that no marker has */
static uint8_t choose_mark_color(const struct cine_marker_box *boxes, uint32_t count)
{
    static const uint8_t colours[] = { ORANGE, 37, 33, 34, 32 };   /* yellow, green, blue, white */
    for (uint32_t k = 0; k < sizeof(colours); k++)
    {
        uint32_t i = 0;
        while (i < count && entries[boxes[i].colour] != colours[k])
            i++;
        if (i == count)
            return colours[k];
    }
    return ORANGE;
}

/* Calculates the boxes and hands them to Canon's task */
static void publish_boxes(const struct wish *now)
{
    static struct cine_marker_box boxes[MARKER_BOXES];
    const uint32_t count = now->why == MARKERS_SEEN ? cine_markers_plan_make(&now->settings, &now->picture, boxes) : 0;
    uint32_t n = 0;
    turn++;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    for (uint32_t i = 0; i < count; i++)
    {
        const struct cine_marker_box *b = &boxes[i];
        const uint8_t own = entries[b->colour], colour = !now->shades && (own == MASK_75 || own == MASK_25) ? BLACK_50 : own;
        if (b->colour >= MARKER_MASK_100)
        {
            ready.kind[n] = RECTANGLE;
            ready.item[n++] = (struct item){ { b->x, b->y, b->w, b->h }, { 0, colour, 0, 0 } };
        }
        else if (b->w >= b->h)
        {
            ready.kind[n] = LINE;
            ready.item[n++] = (struct item){ { b->x, b->y, b->x + b->w - 1u, b->y }, { colour, b->h, 0, 0 } };
        }
        else
        {
            ready.kind[n] = LINE;
            ready.item[n++] = (struct item){ { b->x, b->y, b->x, b->y + b->h - 1u }, { colour, b->w, 0, 0 } };
        }
    }
    cine_markers.boxes = n;
    cine_markers.drawn_before = cine_markers.drawn;
    const struct mark *mark = &now->mark;
    const uint8_t apart = choose_mark_color(boxes, count);
    if (mark->kind == LINE)
        ready.item[n] = (struct item){ { mark->x, mark->y, mark->x + mark->w - 1u, mark->y }, { apart, mark->thick, 0, 0 } };
    if (mark->kind == RECTANGLE)
        ready.item[n] = (struct item){ { mark->x, mark->y, mark->w, mark->h }, { 1, 0, apart, mark->thick } };
    if (mark->kind)
        ready.kind[n++] = mark->kind;
    cine_markers.mark = mark->kind != 0;
    ready.count = n;
    ready.canvas_w = now->picture.canvas_w;
    ready.canvas_h = now->picture.canvas_h;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    turn++;
}

/* One step of the markers: when a setting or the place of the picture has changed, it makes a new list and asks Canon to draw. Our task calls this
 * at each tick, as soon as the change in Canon's program is made. With all markers off it takes them off the display; only the mark of Spot or
 * Select Line stays.
 * camera: what Magic Lantern knows about the camera. settings: what the user has chosen. A value outside of its limits counts as its start value. */
void cine_markers_tick(const struct cine_camera *camera, const struct cine_marker_settings *settings)
{
    static struct wish now, before, used;
    write_shades();
    now.shades = cine_markers.masks == 1;
    now.settings = *settings;
    cine_markers_plan_repair(&now.settings);
    now.picture = (struct cine_marker_picture){ 0 };
    now.mark = (struct mark){ 0 };
    const uint32_t display = word(CINE_DISPLAY) == 1u, picture = find_picture(camera, display, &now.picture);
    now.why = why_no_markers(&now.settings, display, picture);
    if (picture == MARKERS_SEEN && camera->movie)
        find_mark(display, &now.picture, &now.mark);
    if (now.why != MARKERS_SEEN && !now.mark.kind)
        now.picture = (struct cine_marker_picture){ 0 };
    cine_markers.why = now.why;
    /* Canon may be writing just now: what two ticks in a row give counts */
    cine_markers.steady = !wishes_differ(&now, &before);
    before = now;
    cine_markers.since++;
    if (cine_markers.steady && wishes_differ(&now, &used))
    {
        used = now;
        publish_boxes(&now);
        cine_markers.again = TIMES;
        cine_markers.since = EVERY;
        cine_markers.any |= cine_markers.boxes || cine_markers.mark;
    }
    if (!cine_markers.boxes && !cine_markers.mark && plain == turn)      /* the last marker is gone from the layer: no more requests */
        cine_markers.any = cine_markers.again = 0;
    /* Not before the first marker, and only while Canon shows the layer */
    if ((cine_markers.again ? cine_markers.since >= EVERY : cine_markers.any && cine_markers.since >= EVERY_LATER) && word(CINE_FRAMES_SHOWN) == 1u)
    {
        if (cine_markers.any)
            cine_canon.write(CINE_FRAMES_REQUEST, 1);
        cine_markers.since = 0;
        cine_markers.again -= cine_markers.again != 0;
    }
}
