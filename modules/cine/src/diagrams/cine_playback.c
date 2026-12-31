/* The same diagrams for one picture in playback (cine_waveform.h). There the camera's unit does not run, so the processor counts the points of
 * the picture itself, in the way the unit does it: a diagram means the same as over the live picture.
 *
 * The processor cannot read the memory where Canon keeps that picture. Canon's own copy function brings it line by line. All of it takes
 * about half a second: a few milliseconds in each tick, once for each picture, at most 300 lines spread over its height. The counts lie in
 * two of the maps that the unit has over the live picture, the finished diagram in one of the other two.
 *
 * Canon's words about the picture are written on the other core and without a lock, so none of them decides alone: the record of the picture,
 * the address that the display has and the number of the picture have to fit together, at every tick and before every line. */
#include "cine_waveform.h"

struct cine_playback cine_playback;
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)
#define LENGTH(a) (sizeof(a) / sizeof((a)[0]))

/* Reads a word of Canon's, through the table cine_canon. */
static uint32_t word(uint32_t address)
{
    return cine_canon.read(address);
}

/* ---- which picture is there ---- */

#define ONE_PICTURE 1u
#define HISTOGRAM_PAGE 2u       /* INFO shows the page with Canon's own histogram */
#define PLAYER_STATE 0x1Cu
#define PLAYER_STANDS 1u        /* 0: no clip; higher: it runs */
#define NOTHING_SHOWN 0xB4u     /* in Canon's record of the displays */
#define SHOWN_AT 0x68u          /* in its record of the pictures in memory: the address that the display has */
/* words of the record of the picture on a display */
enum { USED, DISPLAY, LOW, HIGH, KIND, MEMORY_WIDTH, MEMORY_HEIGHT, WIDTH = 11, HEIGHT, MATRIX, RANGE, CURVE = 25, WORDS };
#define KIND_10_BITS 0
#define MATRICES 4u
#define UNIT_BYTES 32u          /* the copy function needs multiples of it */
#define HEIGHT_MOST 4096u

/* One picture that stands, nothing of Canon's over it, on the display itself. The number of the display + 1 */
static uint32_t display_of_picture(uint32_t choice)
{
    static const struct { uint32_t address, value; } wanted[] =
    {
        { CINE_GUI_MODE, CINE_GUI_PLAYBACK }, { CINE_ERROR, 0 }, { CINE_PLAYBACK_VIEW, ONE_PICTURE },
        { CINE_PLAYBACK_PICTURES, 1 }, { CINE_PLAYBACK_WAITS, 0 }, { CINE_PLAYBACK_ENLARGED, 0 },
    };
    for (uint32_t i = 0; i < LENGTH(wanted); i++)
        if (word(wanted[i].address) != wanted[i].value)
            return 0;
    const uint32_t display = word(CINE_DISPLAY), player = word(CINE_PLAYBACK_PLAYER);
    const uint32_t state = cine_pointer_is_valid(player, PLAYER_STATE + 4u) ? word(player + PLAYER_STATE) : 0;
    if (word(CINE_PLAYBACK_PAGE) == HISTOGRAM_PAGE || word(CINE_OUTPUT) > 1u || (word(CINE_OUTPUT_4K) & 4u) || display > 1u)
        return 0;
    /* What the word for a dialog holds while a clip is open is not known, so it counts for photos only */
    if (word(CINE_PLAYBACK_CLIP) == 1u ? state != PLAYER_STANDS : state > PLAYER_STANDS || word(CINE_PLAYBACK_DIALOG))
        return 0;
    return choice & (display ? CINE_NOT_FINDER : CINE_NOT_REAR) ? 0 : display + 1u;
}

/* A photo, and the first picture of a clip, stand in a block of memory with black sides. A clip that has run fills it */
static uint32_t cut_sides(struct cine_still *p)
{
    if (p->width != word(CINE_PLAYBACK_BLOCK) || p->height != word(CINE_PLAYBACK_BLOCK + 4u))
        return 1;
    const uint32_t x = word(CINE_PLAYBACK_DRAWN), y = word(CINE_PLAYBACK_DRAWN + 4u);
    const uint32_t width = word(CINE_PLAYBACK_DRAWN + 8u), height = word(CINE_PLAYBACK_DRAWN + 12u);
    if (width > p->width || x > p->width - width || height > p->height || y > p->height - height)
        return 0;
    p->x = (x + 7u) & ~7u;
    p->width = x + width > p->x ? x + width - p->x : 0;
    p->y = y;
    p->height = height;
    return 1;
}

/* 0: none, or Canon is going on to another one */
static uint32_t read_picture(uint32_t display, struct cine_still *p)
{
    uint32_t w[WORDS];
    const uint32_t record = word(CINE_DISPLAY_RECORD), at = record + (display ? CINE_RECORD_STILL_FINDER : CINE_RECORD_STILL);
    const uint32_t memory = word(CINE_PICTURE_MEMORIES + 4u * display);
    p->number = word(CINE_PLAYBACK_PICTURE);
    if (!p->number || !cine_pointer_is_valid(record, CINE_RECORD_STILL_FINDER + 4u * WORDS) || !cine_pointer_is_valid(memory, SHOWN_AT + 8u)
        || word(record + NOTHING_SHOWN))
        return 0;
    for (uint32_t i = 0; i < WORDS; i++)
        w[i] = word(at + 4u * i);
    if (w[USED] != 1u || w[DISPLAY] != display || word(memory + SHOWN_AT) != w[LOW] || word(memory + SHOWN_AT + 4u) != w[HIGH]
        || w[KIND] != KIND_10_BITS || w[MATRIX] >= MATRICES || w[MEMORY_WIDTH] > CINE_STILL_WIDTH || w[MEMORY_HEIGHT] > HEIGHT_MOST)
        return 0;
    p->low = w[LOW];
    p->high = w[HIGH];
    p->pitch = w[MEMORY_WIDTH] / 2u * 5u;
    p->x = p->y = 0;
    p->width = w[WIDTH];
    p->height = w[HEIGHT];
    p->matrix = w[MATRIX];
    p->range = w[RANGE];
    p->curve = w[CURVE];
    /* Canon lets the parts 4 and 5 of its memory sleep, and a copy from there stops the camera. 1 to 3 are always awake */
    if (p->high < 1u || p->high > 3u || (p->low | p->pitch) % UNIT_BYTES || p->width > w[MEMORY_WIDTH] || p->height > w[MEMORY_HEIGHT]
        || p->low > 0xFFFFFFFFu - p->pitch * w[MEMORY_HEIGHT] || !cut_sides(p))
        return 0;
    p->width &= ~7u;
    return p->width >= 256u && p->height >= 128u;
}

/* Are these two records the same picture at the same place? Compares every word. 1: yes. */
static uint32_t is_same_picture(const struct cine_still *a, const struct cine_still *b)
{
    const uint32_t *one = (const uint32_t *)a, *other = (const uint32_t *)b;
    for (uint32_t i = 0; i < sizeof(*a) / 4u; i++)
        if (one[i] != other[i])
            return 0;
    return 1;
}

/* ---- the counts: 16 bits for each cell, in two maps ---- */

#define COUNTS_HALF 0x8000u
#define COUNT_MOST 0xFFFFu
#define FIRST_COUNTS 1u         /* map; the other half is in the next one */
#define CELLS 512u              /* a line of the waveform, 128 lines */
#define LINES 128u
#define PART 128u               /* columns of a third of the parade */
#define SIDE 256u               /* of the vectorscope */
#define BINS 256u
#define LEVELS 1024u
#define LIGHT 254u              /* 255 is the second color */
#define FACTOR_BITS 14u
/* The unit gives a cell a light of 1 for each 16 points of a picture of 2048 x 1080 */
#define UNIT_POINTS (2048u * 1080u / 16u)

static volatile uint16_t *half[2];

/* How many points of the picture were counted into this cell? The cells are numbered line by line, over both halves of the memory. */
static uint32_t cell_count(uint32_t cell)
{
    return half[cell / COUNTS_HALF][cell % COUNTS_HALF];
}

/* Counts more points into a cell. At the highest number that fits into 16 bits the count stops, it does not begin again at 0. */
static void add_points(uint32_t cell, uint32_t points)
{
    volatile uint16_t *const at = &half[cell / COUNTS_HALF][cell % COUNTS_HALF];
    const uint32_t count = *at + points;
    *at = count < COUNT_MOST ? count : COUNT_MOST;
}

/* Keeps a calculated code inside of the 10 bits that a level can have, 0 to 1023. */
static uint32_t clamp_code(int32_t code)
{
    return code < 0 ? 0 : code >= (int32_t)LEVELS ? LEVELS - 1u : (uint32_t)code;
}

/* As the unit does it for the live picture, by BT.709, but photos are coded by BT.601. 4096 is 1 */
static void to_rgb(uint32_t y, int32_t cb, int32_t cr, uint32_t rgb[3])
{
    const uint32_t old = cine_playback.picture.matrix == 1u;
    rgb[0] = clamp_code((int32_t)y + (((old ? 5743 : 6450) * cr + 2048) >> 12));
    rgb[1] = clamp_code((int32_t)y + (((old ? -1410 : -767) * cb - (old ? 2925 : 1917) * cr + 2048) >> 12));
    rgb[2] = clamp_code((int32_t)y + (((old ? 7258 : 7601) * cb + 2048) >> 12));
}

/* Red, green and blue to Y, Cb and Cr of BT.709; 1024 is 1 */
static void to_ycc(uint32_t c[3])
{
    const int32_t r = c[0], g = c[1], b = c[2];
    c[0] = clamp_code((218 * r + 732 * g + 74 * b + 512) >> 10);
    c[1] = clamp_code(((-117 * r - 395 * g + 512 * b + 512) >> 10) + 512);
    c[2] = clamp_code(((512 * r - 465 * g - 47 * b + 512) >> 10) + 512);
}

/* With a gain a part of the levels fills the height. What is darker counts as its first level, what is brighter is above it */
static uint32_t level_in_range(uint32_t level)
{
    const uint32_t gain = cine_playback.plan.levels[0], percent = cine_playback.plan.levels[1], first = percent ? percent * LEVELS / 100u - 1u : 0;
    const uint32_t above = level > first ? level - first : 0;
    return above < LEVELS >> gain ? above : LEVELS >> gain;
}

/* A pair of points in one column, at the height of their mean */
static void add_levels(uint32_t column, uint32_t one, uint32_t other)
{
    const uint32_t up = (level_in_range(one) + level_in_range(other)) >> (4u - cine_playback.plan.levels[0]);
    if (up < LINES)
        add_points((LINES - 1u - up) * CELLS + column, 2);
}

/* Two points in 5 bytes, 10 bits each: Cb, Y, Cr, Y */
static void count_pair(uint32_t type, const uint8_t *p, uint32_t column)
{
    const uint32_t y[2] = { p[1] >> 2 | (p[2] & 15u) << 6, p[3] >> 6 | (uint32_t)p[4] << 2 };
    const int32_t cb = (int32_t)(p[0] | (p[1] & 3u) << 8) - 512, cr = (int32_t)(p[2] >> 4 | (p[3] & 63u) << 4) - 512;
    uint32_t c[2][3];
    if (type == CINE_LINE)
    {
        add_levels(column, y[0], y[1]);
        return;
    }
    for (uint32_t i = 0; i < 2u; i++)
        to_rgb(y[i], cb, cr, c[i]);
    if (type == CINE_HISTOGRAM || type == CINE_HISTOGRAM_RGB)
    {
        for (uint32_t i = 0; i < 2u; i++)
        {
            add_points(y[i] >> 2, 1);
            for (uint32_t k = 0; k < 3u; k++)
                add_points((k + 1u) * BINS + (c[i][k] >> 2), 1);
        }
        return;
    }
    if (type != CINE_RGB)
    {
        to_ycc(c[0]);
        to_ycc(c[1]);
    }
    if (type == CINE_VECTOR)      /* the second point of the pair, as the unit */
        add_points((SIDE - 1u - (c[1][2] >> 2)) * SIDE + (c[1][1] >> 2), 2);
    else
        for (uint32_t k = 0; k < 3u; k++)
            add_levels(column + k * PART, c[0][k], c[1][k]);
}

/* For the CIE diagram: 8 bits in the order of Magic Lantern's live view picture, in the same memory. 5 bytes become 4, so nothing is
 * overwritten before it was read */
static void to_live_picture(const uint8_t *from, uint32_t *to, uint32_t pairs)
{
    for (; pairs; pairs--, from += 5)
        *to++ = (uint32_t)(((from[0] | (from[1] & 3u) << 8) >> 2) ^ 0x80u) | (uint32_t)((from[1] >> 2 | (from[2] & 15u) << 6) >> 2) << 8
            | (uint32_t)(((from[2] >> 4 | (from[3] & 63u) << 4) >> 2) ^ 0x80u) << 16 | (uint32_t)from[4] << 24;
}

/* ---- the portions ---- */

enum { WAITING, EMPTYING, COUNTING, DRAWING, STANDING };
#define TICKS_FREE 6u           /* the unit and its layer are quiet, and the display has left the last map */
#define TICKS_SAME 4u           /* a new picture, before it is counted */
#define TICKS_BAD 2u            /* so long Canon's words may be wrong before the diagram goes */
#define TICKS_REFUSED 250u
#define SHARE 8000u             /* microseconds of a tick of 20 ms */
#define PORTIONS_MOST 256u      /* if the timer stands still */
#define LINES_MOST 300u
#define EMPTIED 512u            /* words at once */
#define EMPTYINGS (COUNTS_HALF / EMPTIED)       /* two halves of COUNTS_HALF / 2 words */

/* Takes the diagram of the picture off the display and forgets how far the count was. The next one begins with waiting for a picture that stands. */
static void hide_still(void)
{
    if (cine_playback.shown)
        cine_layer_hide(cine_playback.display);
    cine_playback.shown = cine_playback.phase = cine_playback.at = cine_playback.steady = 0;
}

/* Prepares the count for the picture that is there now: every how many lines one is counted (at most LINES_MOST), how wide the diagram is, and the
 * factor that gives a cell the same light as over the live picture. The CIE diagram uses the memory of Magic Lantern's 65536 bytes, which is
 * emptied here. The other kinds use two maps, which are emptied in portions later.
 * Returns CINE_FINE, or why this picture has no diagram: CINE_OTHER_COLORS, CINE_NO_MEMORY. */
static uint32_t begin_count(void)
{
    const uint32_t type = CINE_CHOICE_TYPE(cine_playback.choice), pairs = cine_playback.picture.width / 2u;
    uint32_t lines = cine_playback.picture.height;
    for (cine_playback.step = 1; lines > LINES_MOST; cine_playback.step *= 2u)
        lines = (lines + 1u) / 2u;
    cine_playback.points = cine_playback.picture.width * lines;
    cine_playback.columns = type != CINE_LINE ? PART : pairs < CELLS ? pairs : CELLS;
    cine_playback.factor = ((type == CINE_LINE ? UNIT_POINTS / CELLS * cine_playback.columns : UNIT_POINTS) << FACTOR_BITS) / cine_playback.points;
    cine_playback.map = cine_playback.map ? 0 : 3u;     /* in turns: the one before is off the display, but it may still be read for a moment */
    if (type == CINE_CIE)
    {
        const struct cine_picture colours = { .known = 1, .matrix = cine_playback.picture.matrix, .range = cine_playback.picture.range,
            .curve = cine_playback.picture.curve };
        uint8_t *const counts = cine_canon.counts(1);
        if (!counts || !cine_counted_cie_begin(&colours, cine_playback.points))
            return counts ? CINE_OTHER_COLORS : CINE_NO_MEMORY;
        for (uint32_t i = 0; i < SIDE * SIDE; i++)
            counts[i] = 0;
    }
    cine_playback.at = 0;
    cine_playback.phase = type == CINE_CIE ? COUNTING : EMPTYING;
    return CINE_FINE;
}

/* The next line, if the picture is still the same. 0: stop here */
static uint32_t count_line(void)
{
    struct cine_still now;
    const uint32_t type = CINE_CHOICE_TYPE(cine_playback.choice), pairs = cine_playback.picture.width / 2u;
    /* Before each copy: after playback Canon may leave its words as they are and use the memory for something else */
    if (display_of_picture(cine_playback.wanted) != cine_playback.display + 1u || !read_picture(cine_playback.display, &now)
            || !is_same_picture(&now, &cine_playback.picture))
        return 0;
    const uint32_t first = now.x / 2u * 5u, before = first % UNIT_BYTES;
    const uint32_t bytes = (before + pairs * 5u + UNIT_BYTES - 1u) & ~(UNIT_BYTES - 1u);
    uint32_t *const line = first - before + bytes > now.pitch ? 0
        : cine_canon.still_line(now.low + now.pitch * (now.y + cine_playback.at) + first - before, now.high, bytes);
    if (!line)
    {
        cine_playback.wait = TICKS_REFUSED;
        cine_playback.why = CINE_NO_PICTURE;
        return 0;
    }
    const uint8_t *from = (const uint8_t *)line + before;
    const uint32_t step = (cine_playback.columns << 16) / pairs;
    if (type == CINE_CIE)
    {
        to_live_picture(from, line, pairs);
        cine_counted_cie_line_count(line, pairs, cine_canon.counts(1));
    }
    else
        for (uint32_t i = 0; i < pairs; i++, from += 5)
            count_pair(type, from, i * step >> 16);
    cine_playback.at += cine_playback.step;
    if (cine_playback.at < now.height)
        return 1;
    if (type == CINE_CIE)
        cine_counted_cie_map_finish(cine_canon.counts(1));
    else if (type >= CINE_HISTOGRAM)
        cine_drawn_bars_make(cell_count, cine_playback.points, type == CINE_HISTOGRAM_RGB);
    cine_playback.phase = DRAWING;
    cine_playback.at = 0;
    return 1;
}

/* The light of one cell of a waveform, for cine_drawn_cells_write(). A picture with fewer columns than the map is stretched over its width. */
static uint32_t waveform_cell(uint32_t x, uint32_t y)
{
    const uint32_t light = cell_count(y * CELLS + (CINE_CHOICE_TYPE(cine_playback.choice) == CINE_LINE ? x * cine_playback.columns / CELLS
        : x)) * cine_playback.factor >> FACTOR_BITS;
    return light < LIGHT ? light : LIGHT;
}

/* The light of one cell of the vectorscope, for cine_drawn_cells_write(). */
static uint32_t vectorscope_cell(uint32_t x, uint32_t y)
{
    const uint32_t light = cell_count(y * SIDE + x) * cine_playback.factor >> FACTOR_BITS;
    return light < LIGHT ? light : LIGHT;
}

/* The light of one cell of the CIE diagram, for cine_drawn_cells_write(). cine_counted_cie_map_finish() has made it out of the counts before. */
static uint32_t cie_count_cell(uint32_t x, uint32_t y)
{
    return cine_canon.counts(1)[y * SIDE + x];
}

/* Behind the last line what the live diagram has too: the scale, the levels of the zebra, a brighter trace */
static void draw_map_line(void)
{
    const uint32_t type = CINE_CHOICE_TYPE(cine_playback.choice), square = type == CINE_VECTOR || type == CINE_CIE, cells = square ? SIDE : CELLS;
    volatile uint32_t *const map = cine_map_address(cine_playback.map);
    cine_drawn_cells_write(map + cine_playback.at * (cells * 10u / 32u), cells,
        type == CINE_CIE ? cie_count_cell : type == CINE_VECTOR ? vectorscope_cell : type >= CINE_HISTOGRAM ? cine_drawn_histogram_cell : waveform_cell,
            cine_playback.at);
    if (++cine_playback.at < (square ? SIDE : LINES))
        return;
    if (type == CINE_CIE && (cine_playback.choice & CINE_SCALE))
        cine_scopes_lines_cie_draw(&cine_playback.plan, map);
    if (type < CINE_HISTOGRAM)
    {
        struct cine_picture colours;
        cine_picture_read(cine_playback.display, &colours);
        colours.matrix = cine_playback.picture.matrix;
        colours.range = cine_playback.picture.range;
        colours.curve = cine_playback.picture.curve;
        colours.highest = 0xFFFF;
        cine_scopes_trace_draw(cine_playback.choice, map, 0);
        cine_scopes_lines_draw(&cine_playback.plan, cine_playback.choice, &colours, map);
    }
    cine_playback.phase = STANDING;
}

/* Works on the diagram for one tick: empties memory, counts lines of the picture, or draws lines of the map. It ends after SHARE microseconds, so
 * the camera stays quick, or when the diagram is finished. PORTIONS_MOST ends it too, in case the timer stands still. */
static void advance_count(void)
{
    const uint32_t from = word(CINE_MICROSECONDS);
    half[0] = (volatile uint16_t *)cine_map_address(FIRST_COUNTS);
    half[1] = (volatile uint16_t *)cine_map_address(FIRST_COUNTS + 1u);
    for (uint32_t i = 0; i < PORTIONS_MOST && cine_playback.phase != STANDING && from - word(CINE_MICROSECONDS) < SHARE; i++)
    {
        if (cine_playback.phase == EMPTYING)
        {
            volatile uint32_t *const to = (volatile uint32_t *)half[cine_playback.at / (EMPTYINGS / 2u)] + cine_playback.at % (EMPTYINGS / 2u) * EMPTIED;
            for (uint32_t k = 0; k < EMPTIED; k++)
                to[k] = 0;
            if (++cine_playback.at == EMPTYINGS)
            {
                cine_playback.phase = COUNTING;
                cine_playback.at = 0;
            }
        }
        else if (cine_playback.phase == DRAWING)
            draw_map_line();
        else if (!count_line())
            break;
    }
    const uint32_t took = from - word(CINE_MICROSECONDS);
    if (took > cine_playback.longest)
        cine_playback.longest = took;
}

/* Canon has refused to show the diagram: it goes, and the next try is after TICKS_REFUSED. */
static void note_refused_layer(void)
{
    hide_still();
    cine_playback.wait = TICKS_REFUSED;
    cine_playback.why = CINE_NO_LAYER;
}

/* Puts the finished diagram on the display. Before that it looks once more whether the same picture is still there, because the count took a
 * while. If not, nothing happens here and the next tick begins with the new picture. */
static void show_diagram(void)
{
    struct cine_still now;
    BARRIER();      /* the whole map before the display reads it */
    if (display_of_picture(cine_playback.wanted) != cine_playback.display + 1u || !read_picture(cine_playback.display, &now)
            || !is_same_picture(&now, &cine_playback.picture))
        return;     /* the next tick sees it */
    if (!cine_drawn_display_can_read(cine_playback.display))
    {
        cine_playback.why = CINE_NO_READ;     /* the next tick begins again */
        return;
    }
    uint32_t refused = cine_layer_prepare(cine_playback.display, &cine_playback.plan);
    if (!refused)
    {
        cine_playback.shown = 1;    /* first, so that a refusal takes the layer off again */
        refused = cine_layer_show(&cine_playback.plan, cine_playback.map);
    }
    if (refused)
        note_refused_layer();
    else
        cine_playback.maps++;
}

/* What belongs to a live picture only is left out: the one line, the square, the highest code, the trace of the map before */
static uint32_t choice_for_still(uint32_t choice)
{
    choice &= ~(CINE_NOT_REAR | CINE_NOT_FINDER | CINE_SPOT | CINE_CLIPPING | CINE_FADE(3u));
    if (CINE_CHOICE_TYPE(choice) == CINE_SELECT)
        choice += CINE_LINE - CINE_SELECT;
    return cine_drawn_choice_as_canon(choice, word(CINE_CANON_SETTINGS));
}

/* 1: the same picture for TICKS_SAME ticks. The diagram never stays over a picture to which it does not belong */
static uint32_t watch_picture(void)
{
    struct cine_still now;
    if (!read_picture(cine_playback.display, &now))
    {
        if (++cine_playback.bad > TICKS_BAD)
            hide_still();
        cine_playback.why = CINE_NO_PICTURE;
        return 0;
    }
    cine_playback.bad = 0;
    if (!cine_playback.steady || !is_same_picture(&now, &cine_playback.picture))
    {
        hide_still();
        cine_playback.picture = now;
    }
    cine_playback.steady += cine_playback.steady < TICKS_SAME;
    return cine_playback.steady >= TICKS_SAME;
}

/* 0: refused, the next try is after a while */
static uint32_t begin_diagram(void)
{
    static const uint32_t sizes[][3] = CINE_SIZES;
    /* the size is for the unit, which gets nothing: any one that it knows */
    cine_playback.why = cine_plan_make(cine_playback.choice, sizes[0][0], sizes[0][1], cine_playback.display, &cine_playback.plan) ? begin_count()
        : (uint32_t)CINE_NO_LAYER;
    if (cine_playback.why)
        cine_playback.wait = TICKS_REFUSED;
    return !cine_playback.why;
}

/* One step of the diagram over a picture in playback. Our task calls this at each tick, before cine_drawn_tick().
 * wanted: a diagram is on, and Magic Lantern's menu is closed. choice: what the user has chosen, as for the live view.
 * A picture has to stand still for a moment before it is counted. When the user goes on to another one, the diagram goes at once. Afterwards
 * cine_playback.shown says whether it is there, and cine_playback.why what is in the way. */
void cine_playback_tick(uint32_t wanted, uint32_t choice)
{
    const uint32_t display = wanted ? display_of_picture(choice) : 0;
    cine_playback.wanted = choice;
    choice = choice_for_still(choice);
    if (!display || display != cine_playback.display + 1u || choice != cine_playback.choice)
    {
        hide_still();
        cine_playback.choice = choice;
        cine_playback.wait = cine_playback.bad = 0;
    }
    if (!display)
    {
        cine_playback.quiet = 0;
        cine_playback.why = CINE_NOT_WANTED;
        return;
    }
    cine_playback.display = display - 1u;
    cine_playback.quiet = cine_maps_are_free() && !cine_drawn.shown ? cine_playback.quiet + (cine_playback.quiet < TICKS_FREE) : 0;
    if (cine_playback.wait)
    {
        cine_playback.wait--;
        return;
    }
    cine_playback.why = cine_playback.quiet < TICKS_FREE ? CINE_BUSY : !cine_drawn_display_can_read(cine_playback.display) ? CINE_NO_READ : CINE_FINE;
    if (cine_playback.why)
    {
        hide_still();
        return;
    }
    if (!watch_picture() || (cine_playback.phase == WAITING && !begin_diagram()))
        return;
    if (cine_playback.phase != STANDING)
        advance_count();
    if (cine_playback.phase == STANDING && !cine_playback.shown && !cine_playback.wait)
        show_diagram();
    else if (cine_playback.shown && cine_plan_position_has_changed(&cine_playback.plan) && cine_layer_show(&cine_playback.plan, cine_playback.map))
        note_refused_layer();
}
