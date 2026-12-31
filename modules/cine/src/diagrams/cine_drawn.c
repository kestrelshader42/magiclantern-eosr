/* Two diagrams that the processor draws, in the same window on the display as the camera's own waveform and vectorscope (cine_waveform.h):
 *
 *   histogram     Canon counts each live picture into four tables of 256 numbers, shown or not. Here they become bars, brightness or red,
 *                 green and blue as Canon's own setting for its histogram says
 *   CIE diagram   the colors of the picture (cine_cie.c), counted in Magic Lantern's live view picture
 *
 * They need no unit, no change in Canon's program and no picture path of a certain size. The maps in memory are those of the unit, so they are
 * drawn only while the unit writes nothing. A piece in each tick; a map gets on the display when it is whole. */
#include "cine_waveform.h"

struct cine_drawn cine_drawn;
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)
#define LENGTH(a) (sizeof(a) / sizeof((a)[0]))

#define TICKS_FREE 6u       /* so long the unit and its layer are quiet before the first line is written: two pictures of 24 in a second */
#define TICKS_REFUSED 250u  /* 5 s, after Canon has refused the layer */
#define TICKS_BAD 2u        /* so long Canon's words may be wrong before the diagram goes: it may be writing them just now */
#define TICKS_ASK 5u        /* so long the same table, and its numbers are compared */
#define TICKS_OLD 25u       /* 0.5 s without a new count: a diagram that stands still would lie */

#define CELLS 512u          /* a line of the waveform's map */
#define LINES 128u
#define LINES_AT_ONCE 32u
#define LIGHT 254u          /* 255 is the second color */

/* Reads a word of Canon's. It goes through the table cine_canon, so the unit tests can put a camera of their own behind it. */
static uint32_t word(uint32_t address)
{
    return cine_canon.read(address);
}

/* The kind of diagram in the user's choice: CINE_LINE to CINE_CIE. */
static uint32_t choice_type(uint32_t choice)
{
    return CINE_CHOICE_TYPE(choice);
}

/* ---- Canon's histogram ---- */

#define BINS 256u
#define RECORD_POINTS 4u        /* in its record: how many points were counted, then the addresses of brightness, red, green, blue */
#define RECORD_TABLES 8u
#define POINTS_LEAST 1024u
#define POINTS_END (1u << 22)   /* more would not fit into the arithmetic; Canon has 1,440,000 at most */
#define FACTOR_BRIGHTNESS 4000u /* Canon's own scale for its histogram, for 128 lines */
#define FACTOR_COLOR 1700u

static uint8_t bars[CELLS];     /* the height of each column */

/* How high is the column of the histogram for one level?
 * count: points of the picture with this level. points: all points that were counted. factor: the scale, FACTOR_BRIGHTNESS or FACTOR_COLOR.
 * Returns lines, 0 to 128. */
uint32_t cine_drawn_bar_height(uint32_t count, uint32_t points, uint32_t factor)
{
    if (count >= points >> 3)   /* higher than the diagram with both factors, and the product below fits */
        return LINES;
    const uint32_t bar = count * factor / points;
    return bar < LINES ? bar : LINES;
}

/* The four tables of one count stand one behind the other. The answer: how many points, 0: not as expected, or Canon is writing just now */
static uint32_t read_tables(uint32_t *tables)
{
    const uint32_t record = word(CINE_HISTOGRAM_COUNT);
    if (!cine_pointer_is_valid(record, RECORD_TABLES + 16u))
        return 0;
    for (uint32_t i = 0; i < 4u; i++)
    {
        tables[i] = word(record + RECORD_TABLES + 4u * i);
        if (!cine_pointer_is_valid(tables[i], 4u * BINS) || tables[i] != tables[0] + 4u * BINS * i)
            return 0;
    }
    const uint32_t points = word(record + RECORD_POINTS);
    return points >= POINTS_LEAST && points < POINTS_END ? points : 0;
}

/* Does Canon still count? It has another table then, or other numbers in the same */
static uint32_t watch_count(uint32_t table)
{
    if (table != cine_drawn.table)
    {
        cine_drawn.table = table;
        cine_drawn.still = 0;
    }
    else if (cine_drawn.still < TICKS_ASK)
        cine_drawn.still++;
    else
    {
        uint32_t sum = 0;
        for (uint32_t i = 0; i < 4u * BINS; i++)    /* brightness, red, green, blue */
            sum = (sum << 5 | sum >> 27) ^ word(table + 4u * i);
        if (sum != cine_drawn.sum)
            cine_drawn.still = 0;
        else if (cine_drawn.still < TICKS_OLD)
            cine_drawn.still++;
        cine_drawn.sum = sum;
    }
    return cine_drawn.still < TICKS_OLD;
}

/* Calculates the height of all 512 columns of the histogram. The live histogram uses it with Canon's count, playback with its own.
 * number: gives number n of the count. 0 to 255 is brightness, then 256 each for red, green and blue. points: how many points were counted.
 * colors: 0 for one histogram of the brightness over the whole width, two columns for each level. Otherwise red, green and blue stand side by side
 * with 128 columns each, and the last quarter stays empty. */
void cine_drawn_bars_make(uint32_t (*number)(uint32_t n), uint32_t points, uint32_t colors)
{
    for (uint32_t x = 0; x < CELLS; x++)
    {
        uint32_t bar = 0;
        if (!colors)
            bar = cine_drawn_bar_height(number(x / 2u), points, FACTOR_BRIGHTNESS);
        else if (x / 128u < 3u)     /* two numbers for each column: the larger one */
        {
            const uint32_t at = (1u + x / 128u) * BINS + 2u * (x % 128u), a = number(at), b = number(at + 1u);
            bar = cine_drawn_bar_height(a > b ? a : b, points, FACTOR_COLOR);
        }
        bars[x] = bar;
    }
}

static uint32_t first_table;

/* Gives cine_drawn_bars_make() number n of Canon's count. The four tables stand one behind the other, from first_table on. */
static uint32_t read_canon_count(uint32_t n)
{
    return word(first_table + 4u * n);
}

/* All columns from one set of tables. 0: Canon has gone on to the next set meanwhile */
static uint32_t take_canon_bars(void)
{
    uint32_t tables[4], again[4];
    const uint32_t points = read_tables(tables);
    if (!points)
        return 0;
    first_table = tables[0];
    cine_drawn_bars_make(read_canon_count, points, choice_type(cine_drawn.choice) == CINE_HISTOGRAM_RGB);
    if (read_tables(again) != points || again[0] != tables[0])
        return 0;
    cine_drawn.points = points;
    return 1;
}

/* ---- the map ---- */

/* Writes one line of a diagram into a map, in the form that the unit has too: 10 bits for each cell, packed without gaps, 8 bits light and 2 bits
 * for the quarter of the line, which gives the color.
 * to: the first word of the line in the map. many: cells in the line. light: gives the light of a cell, 0 to 255. y: the line, only passed on to
 * light(). */
void cine_drawn_cells_write(volatile uint32_t *to, uint32_t many, uint32_t (*light)(uint32_t x, uint32_t y), uint32_t y)
{
    uint64_t bits = 0;
    uint32_t have = 0;
    for (uint32_t x = 0; x < many; x++)
    {
        bits |= (uint64_t)(light(x, y) << 2 | (x >> 7 & 3u)) << have;
        have += 10u;
        if (have >= 32u)
        {
            *to++ = (uint32_t)bits;
            bits >>= 32;
            have -= 32u;
        }
    }
}

/* The light of one cell of the histogram, for cine_drawn_cells_write(): full inside of a column, 0 above it. y counts from the top. */
uint32_t cine_drawn_histogram_cell(uint32_t x, uint32_t y)
{
    return bars[x] > LINES - 1u - y ? LIGHT : 0;
}

static const uint8_t *lights;

/* The light of one cell of the finished CIE diagram, for cine_drawn_cells_write(). */
static uint32_t cie_map_cell(uint32_t x, uint32_t y)
{
    return lights[y * CINE_CIE_SIDE + x];
}

/* 1: the map at work is whole */
static uint32_t draw_histogram_piece(volatile uint32_t *map)
{
    if (!cine_drawn.at && !take_canon_bars())
        return 0;       /* the next tick takes the next set */
    for (uint32_t i = 0; i < LINES_AT_ONCE; i++, cine_drawn.at++)
        cine_drawn_cells_write(map + cine_drawn.at * (CELLS * 10u / 32u), CELLS, cine_drawn_histogram_cell, cine_drawn.at);
    return cine_drawn.at >= LINES;
}

#define EVERY 2u            /* every second line of the picture is enough */
#define COUNTED_AT_ONCE 45u
#define CIE_LINES_AT_ONCE 64u

/* First the lines of the picture, each tick those of the newest one, then the lines of the map */
static uint32_t draw_cie_piece(volatile uint32_t *map)
{
    uint8_t *counts = cine_canon.counts(1);
    uint32_t width = 0, height = 0;
    if (!counts)
        return 0;
    if (cine_drawn.at < cine_drawn.counted_lines || !cine_drawn.at)
    {
        const volatile uint32_t *from = cine_canon.picture(&width, &height);
        if (!from)
            return 0;
        if (!cine_drawn.at || width != cine_drawn.width || height != cine_drawn.height)    /* another size in the middle of a count: from the start */
        {
            cine_drawn.at = 0;
            cine_drawn.width = width;
            cine_drawn.height = height;
            cine_drawn.counted_lines = height / EVERY;
            for (uint32_t i = 0; i < CINE_CIE_SIDE * CINE_CIE_SIDE; i++)
                counts[i] = 0;
        }
        for (uint32_t i = 0; i < COUNTED_AT_ONCE && cine_drawn.at < cine_drawn.counted_lines; i++, cine_drawn.at++)
            cine_counted_cie_line_count(from + cine_drawn.at * EVERY * (width / 2u), width / 2u, counts);
        if (cine_drawn.at == cine_drawn.counted_lines)
            cine_counted_cie_map_finish(counts);
        return 0;
    }
    lights = counts;
    for (uint32_t i = 0; i < CIE_LINES_AT_ONCE; i++, cine_drawn.at++)
    {
        const uint32_t y = cine_drawn.at - cine_drawn.counted_lines;
        cine_drawn_cells_write(map + y * (CINE_CIE_SIDE * 10u / 32u), CINE_CIE_SIDE, cie_map_cell, y);
    }
    return cine_drawn.at >= cine_drawn.counted_lines + CINE_CIE_SIDE;
}

/* ---- on the display ---- */

/* Takes the diagram off the display. The next map is begun from its first line. */
static void hide_drawn(void)
{
    if (cine_drawn.shown)
        cine_layer_hide(cine_drawn.display);
    cine_drawn.shown = 0;
    cine_drawn.at = 0;
}

/* Which map comes next? One that neither display has shown last, so nobody sees how it is drawn.
 * map: the one before. Returns the number of the next one. */
static uint32_t next_free_map(uint32_t map)
{
    do
        map = (map + 1u) % CINE_MAPS_MANY;
    while (map == cine_waveform_state.last[0] || map == cine_waveform_state.last[1]);
    return map;
}

/* Puts a whole map on the display. When Canon has gone to the other display or closed the live view meanwhile, nothing happens. When Canon refuses
 * the layer, the diagram goes, and the next try is after TICKS_REFUSED. */
static void show_map(uint32_t map)
{
    BARRIER();      /* the whole map before the display reads it */
    /* Canon can have gone to the other display or closed the live view during the last piece. The next tick sees it */
    if ((word(CINE_DISPLAY) != 0) != cine_drawn.display || !cine_canon.live() || !cine_drawn_display_can_read(cine_drawn.display))
        return;
    uint32_t refused = !cine_drawn.shown && cine_layer_prepare(cine_drawn.display, &cine_drawn.plan);
    if (!refused)
    {
        cine_drawn.shown = 1;    /* first, so that a refusal takes the layer off again */
        refused = cine_layer_show(&cine_drawn.plan, map);
    }
    if (refused)
    {
        hide_drawn();
        cine_drawn.wait = TICKS_REFUSED;
        cine_drawn.why = CINE_NO_LAYER;
        return;
    }
    cine_drawn.maps++;
}

/* A byte in Canon's lists of who may use which memory: this display reads the memory of the maps */
uint32_t cine_drawn_display_can_read(uint32_t display)
{
    const uint32_t at = display ? CINE_FINDER_READS : CINE_REAR_READS;
    return (word(at & ~3u) >> 8u * (at & 3u) & 0xFFu) == 1u;
}

/* May this diagram be there now? */
static uint32_t check_diagram(const struct cine_picture *picture)
{
    uint32_t tables[4], width, height;
    if (cine_drawn.quiet < TICKS_FREE)
        return CINE_BUSY;
    if (cine_drawn.wait)
        return CINE_NO_LAYER;
    if (!cine_drawn_display_can_read(cine_drawn.display))
        return CINE_NO_READ;
    if (choice_type(cine_drawn.choice) == CINE_CIE)
    {
        if (!cine_canon.picture(&width, &height))
            return cine_drawn.shown && ++cine_drawn.bad <= TICKS_OLD ? CINE_FINE : CINE_NO_PICTURE;
        cine_drawn.bad = 0;
        return !cine_counted_cie_begin(picture, width * (height / EVERY)) ? CINE_OTHER_COLORS : !cine_canon.counts(1) ? CINE_NO_MEMORY : CINE_FINE;
    }
    if (!read_tables(tables))
        return cine_drawn.shown && ++cine_drawn.bad <= TICKS_BAD ? CINE_FINE : CINE_NO_COUNT;
    cine_drawn.bad = 0;
    return watch_count(tables[0]) ? CINE_FINE : CINE_NO_COUNT;
}

/* A CIE diagram has one conversion: other colors in the middle of a count begin it anew */
static void watch_colors(const struct cine_picture *picture)
{
    if (picture->matrix != cine_drawn.matrix || picture->range != cine_drawn.range || picture->curve != cine_drawn.curve)
        cine_drawn.at = 0;
    cine_drawn.matrix = picture->matrix;
    cine_drawn.range = picture->range;
    cine_drawn.curve = picture->curve;
}

/* Canon's own setting says whether its histogram shows the brightness or red, green and blue: ours follows it */
uint32_t cine_drawn_choice_as_canon(uint32_t choice, uint32_t settings)
{
    if (choice_type(choice) == CINE_HISTOGRAM && cine_pointer_is_valid(settings, CINE_CANON_SETTINGS_HISTOGRAM + 4u)
        && word(settings + CINE_CANON_SETTINGS_HISTOGRAM) == 1u)
        choice += CINE_HISTOGRAM_RGB - CINE_HISTOGRAM;
    return choice;
}

/* Another diagram, another display or none */
static void change_diagram(uint32_t choice, uint32_t display)
{
    hide_drawn();
    if (choice != cine_drawn.choice)
        cine_drawn.wait = 0;
    cine_drawn.choice = choice;
    cine_drawn.display = display;
    if (choice_type(choice) != CINE_CIE)
        cine_canon.counts(0);
}

/* One piece of the map. The last one brings the map to the display */
static void draw_piece(void)
{
    const uint32_t cie = choice_type(cine_drawn.choice) == CINE_CIE;
    if (!cine_drawn.at)
        cine_drawn.map = next_free_map(cine_drawn.map);
    volatile uint32_t *map = cine_map_address(cine_drawn.map);
    if (!(cie ? draw_cie_piece(map) : draw_histogram_piece(map)))
        return;
    if (cie && (cine_drawn.choice & CINE_SCALE))
        cine_scopes_lines_cie_draw(&cine_drawn.plan, map);
    cine_drawn.at = 0;
    show_map(cine_drawn.map);
}

/* One step of the histogram or the CIE diagram: a piece of the next map is drawn, and a whole map goes on the display. Our task calls this at each
 * tick, before cine_waveform_tick().
 * show_it: a diagram may be over the live picture now. choice: what the user has chosen. The kinds that the unit counts are left alone here.
 * Afterwards cine_drawn.shown says whether it is on the display, and cine_drawn.why what is in the way. */
void cine_drawn_tick(uint32_t show_it, uint32_t choice)
{
    const uint32_t from = word(CINE_MICROSECONDS), display = word(CINE_DISPLAY) != 0;
    show_it = show_it && choice_type(choice) >= CINE_HISTOGRAM && !(choice & (display ? CINE_NOT_FINDER : CINE_NOT_REAR));
    choice &= ~(CINE_NOT_REAR | CINE_NOT_FINDER);
    if (choice_type(choice) == CINE_HISTOGRAM)
        choice = cine_drawn_choice_as_canon(choice, word(CINE_CANON_SETTINGS));
    cine_drawn.quiet = cine_maps_are_free() ? cine_drawn.quiet + (cine_drawn.quiet < TICKS_FREE) : 0;
    cine_drawn.wait -= cine_drawn.wait != 0;
    if (choice != cine_drawn.choice || display != cine_drawn.display || !show_it)
        change_diagram(choice, display);
    struct cine_picture picture;
    if (show_it)
        cine_picture_read(display, &picture);
    cine_drawn.why = show_it ? check_diagram(&picture) : CINE_FINE;
    if (!show_it || cine_drawn.why != CINE_FINE || (!cine_drawn.shown && !cine_plan_make(choice, 0, 0, display, &cine_drawn.plan)))
    {
        hide_drawn();
        return;
    }
    if (cine_drawn.shown && cine_plan_position_has_changed(&cine_drawn.plan))   /* a finger moves it: at once, a new map can take a second */
        cine_layer_show(&cine_drawn.plan, cine_waveform_state.last[cine_drawn.display]);
    if (cine_drawn.bad)      /* what is on the display stays for the moment, but nothing new is made from missing words */
        return;
    if (choice_type(choice) == CINE_CIE)
        watch_colors(&picture);
    draw_piece();
    const uint32_t took = from - word(CINE_MICROSECONDS);
    if (took > cine_drawn.longest)
        cine_drawn.longest = took;
}
