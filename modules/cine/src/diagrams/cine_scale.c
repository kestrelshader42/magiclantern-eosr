/* The scale in the camera's own waveform and vectorscope (cine_waveform.h): without it they show a shape, but not which brightness or
 * which color it stands for.
 *
 *   waveform      a line with its number at 0, 25, 50, 75 and 100 percent of the brightness; with gain at every 10 or 5 percent, so that
 *                 the lines stay about as far from each other. In HDR PQ and HLG also with the light in cd/m2
 *                 on demand a line where Canon's zebra begins (long dashes, Z1 and Z2 at its right end) and one where the picture clips
 *                 (whole). No line goes through a number or a name
 *   vectorscope   a cross on gray, a box with letters where each color of a 75 % color bar has to be (R, Mg, B, Cy, G, Yl; in Canon Log and
 *                 HDR PQ by the factors of BT.2020),
 *                 on demand a circle and the line of skin tones, 33 degrees left of the upper half of the cross
 *
 * Only calculation, in the memory of a finished map before the display gets it. The scale stands below the trace: a cell that belongs to
 * the trace stays as it is. All places come from the factors of ITU-R BT.709 and BT.2020 and from the scale in which the unit counts. */
#include "cine_waveform.h"

#define LENGTH(a) (sizeof(a) / sizeof((a)[0]))

/* ---- one cell of a map ----
 * 10 bits, packed without gaps: 8 bits how many points of the picture fell into it, above 2 bits with the quarter of the line that it is
 * in. A trace never has the count of the scale (cine_waveform.h). */
#define CELL_BITS 10u
#define COUNT 0x3FCu
#define TRACE 0x40u     /* 16 of 255: from here on a cell is seen as part of the trace. A weaker one would only leave a gap in a line */
#define WORD_BITS 32u
#define NOWHERE UINT32_MAX

/* The two words of the map that were used last: this memory is not cached, and most neighbours share a word */
struct pen
{
    volatile uint32_t *map;
    uint32_t line_words;        /* from one line of the map to the next */
    uint32_t columns, lines;    /* nothing is drawn outside */
    uint32_t mark;              /* the count of the scale, at its place in a cell */
    uint32_t wide;              /* a point of a letter is 2^wide cells wide and "tall" lines high, so that it is about square */
    int32_t tall;
    uint32_t gain, first;       /* waveform: 0 to 2 for 1x, 2x, 4x, and the lowest code that is in the map */
    int32_t level[3], from[3];  /* the lines of zebra 1, zebra 2 and clipping, or -1, and where they begin, behind the numbers */
    int32_t names;              /* first column of the names Z1 and Z2 */
    uint32_t at[2], word[2], changed[2];
};

/* Writes one of the two remembered words back into the map, if it has changed. Call it for both at the end, or the last cells are missing.
 * place: 0 or 1, which of the two. */
static void write_back(struct pen *pen, uint32_t place)
{
    if (pen->changed[place])
        pen->map[pen->at[place]] = pen->word[place];
    pen->changed[place] = 0;
}

/* Gets a word of the map into the pen. Words with an even and with an odd number have a place each, so the two words of one cell never push each
 * other out.
 * at: number of the word in the map. Returns its place in the pen, 0 or 1. */
static uint32_t load_word(struct pen *pen, uint32_t at)
{
    const uint32_t place = at & 1u;
    if (pen->at[place] != at)
    {
        write_back(pen, place);
        pen->at[place] = at;
        pen->word[place] = pen->map[at];
    }
    return place;
}

/* Changes some bits of a remembered word, and notes whether it is another one now.
 * place: which of the two words. mask: the bits that change. bits: their new value. */
static void set_bits(struct pen *pen, uint32_t place, uint32_t mask, uint32_t bits)
{
    const uint32_t word = (pen->word[place] & ~mask) | bits;
    pen->changed[place] |= word != pen->word[place];
    pen->word[place] = word;
}

/* Draws one cell of the scale. Everything in this file is made of it. A cell outside of the map is left out, and so is one that belongs to the
 * trace.
 * x, y: column and line of the cell, from the left and from the top. */
static void plot_cell(struct pen *pen, int32_t x, int32_t y)
{
    if ((uint32_t)x >= pen->columns || (uint32_t)y >= pen->lines)   /* a negative number is a large one here */
        return;
    const uint32_t bit = (uint32_t)x * CELL_BITS, at = (uint32_t)y * pen->line_words + bit / WORD_BITS, shift = bit % WORD_BITS;
    const uint32_t in_next = shift + CELL_BITS > WORD_BITS, low = load_word(pen, at);
    uint32_t cell = pen->word[low] >> shift;
    if (in_next)
        cell |= pen->word[load_word(pen, at + 1u)] << (WORD_BITS - shift);
    if ((cell & COUNT) >= TRACE)
        return;     /* the trace, or a line that is there already */
    set_bits(pen, low, COUNT << shift, pen->mark << shift);
    if (in_next)
        set_bits(pen, low ^ 1u, COUNT >> (WORD_BITS - shift), pen->mark >> (WORD_BITS - shift));
}

/* ---- letters: five columns, seven rows, the first column in the highest of five bits ---- */

#define GLYPH_COLUMNS 5
#define GLYPH_ROWS 7
static const struct glyph { char letter; uint8_t rows[GLYPH_ROWS]; } glyphs[] =
{
    { '0', { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } }, { '1', { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E } },
    { '2', { 0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F } }, { '3', { 0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E } },
    { '4', { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 } }, { '5', { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E } },
    { '6', { 0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E } }, { '7', { 0x1F, 0x01, 0x02, 0x04, 0x04, 0x08, 0x08 } },
    { '8', { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E } }, { '9', { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C } },
        { 'R', { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 } },
    { 'M', { 0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11 } }, { 'g', { 0x00, 0x0F, 0x11, 0x11, 0x0F, 0x01, 0x0E } },
    { 'B', { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E } }, { 'C', { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E } },
    { 'y', { 0x00, 0x11, 0x11, 0x11, 0x0F, 0x01, 0x0E } }, { 'G', { 0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0E } },
    { 'Y', { 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04 } }, { 'l', { 0x0C, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E } },
    { '.', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C } }, { 'Z', { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F } },
};

/* Cells from one letter to the next */
static int32_t letter_step(const struct pen *pen)
{
    return (GLYPH_COLUMNS + 1) << pen->wide;
}

/* Draws one letter or digit. x, y: its left upper corner in cells. A letter that is not in the table glyphs is left out. */
static void draw_letter(struct pen *pen, int32_t x, int32_t y, char letter)
{
    const int32_t tall = pen->tall;
    for (uint32_t i = 0; i < LENGTH(glyphs); i++)
        if (glyphs[i].letter == letter)
            for (int32_t row = 0; row < GLYPH_ROWS * tall; row++)
                for (int32_t column = 0; column < GLYPH_COLUMNS << pen->wide; column++)
                    if (glyphs[i].rows[row / tall] >> (GLYPH_COLUMNS - 1 - (column >> pen->wide)) & 1)
                        plot_cell(pen, x + column, y + row);
}

/* ---- waveform ---- */

#define TEXT_FROM 2
#define TOP_LINE 127
enum { WHOLE, DASHED, LONG_DASHES };    /* 4 cells on and 4 off; 12 on and 4 off */

/* Draws a level line. from, to: first column, and the one behind the last. y: line of the map. dashes: WHOLE, DASHED or LONG_DASHES. */
static void draw_line(struct pen *pen, int32_t from, int32_t to, int32_t y, uint32_t dashes)
{
    for (int32_t x = from; x < to; x++)
        if (dashes == WHOLE || (dashes == DASHED ? !(x & 4) : (x & 12) != 12))
            plot_cell(pen, x, y);
}

/* The line of the map for this code of the signal, or -1: with a gain only a part of the codes is in the map */
static int32_t line_of_code(const struct pen *pen, uint32_t code)
{
    if (code < pen->first)
        return -1;
    const int32_t y = TOP_LINE - (int32_t)((code - pen->first) >> (3u - pen->gain));    /* the unit counts a point in the same way */
    return y >= 0 && y < (int32_t)pen->lines ? y : -1;
}

/* The first row of the letters that belong to a line: their middle is in the line, but all of them in the map */
static int32_t letters_top(const struct pen *pen, int32_t y)
{
    const int32_t high = GLYPH_ROWS * pen->tall, lowest = (int32_t)pen->lines - high, top = y < high / 2 ? 0 : y - high / 2;
    return top < lowest ? top : lowest;
}

/* 1: this row goes through the letters that belong to the line y */
static uint32_t row_is_in_letters(const struct pen *pen, int32_t y, int32_t row)
{
    return y >= 0 && row >= letters_top(pen, y) && row < letters_top(pen, y) + GLYPH_ROWS * pen->tall;
}

/* 1: the letters of these two lines would touch in the same columns */
static uint32_t letters_touch(const struct pen *pen, int32_t a, int32_t b)
{
    const int32_t apart = letters_top(pen, a) - letters_top(pen, b), high = GLYPH_ROWS * pen->tall;
    return a >= 0 && b >= 0 && apart <= high && -apart <= high;
}

/* Where a line in this row ends: before a name */
static int32_t line_end(const struct pen *pen, int32_t row)
{
    return row_is_in_letters(pen, pen->level[0], row) || row_is_in_letters(pen, pen->level[1], row) ? pen->names - TEXT_FROM : (int32_t)pen->columns;
}

/* 1: a number this long would reach into a name. Only the narrow Y of YPbPr has so little room */
static uint32_t number_meets_name(const struct pen *pen, int32_t y, uint32_t number)
{
    int32_t end = TEXT_FROM + letter_step(pen);
    for (; number >= 10u; number /= 10u)
        end += letter_step(pen);
    return end > pen->names && (letters_touch(pen, pen->level[0], y) || letters_touch(pen, pen->level[1], y));
}

#define REFERENCE_WHITE 203u    /* cd/m2: a line without a number, there would be no room for that of 100 or 300 */

/* A dashed line with its number at the left, whole at the ends of the scale. "above": the upper edge of the number below, or this one
 * would touch it and is left out. The answer is the new one */
static int32_t draw_value(struct pen *pen, uint32_t code, uint32_t number, uint32_t end, int32_t above)
{
    const int32_t y = line_of_code(pen, code);
    int32_t at = TEXT_FROM;
    if (y < 0)
        return above;
    const int32_t top = letters_top(pen, y);
    if (top + GLYPH_ROWS * pen->tall < above && number != REFERENCE_WHITE && !number_meets_name(pen, y, number))
    {
        for (uint32_t worth = 10000u; worth; worth /= 10u)
        {
            if (number < worth && worth != 1u)      /* no zeros before it */
                continue;
            draw_letter(pen, at, top, '0' + number / worth % 10u);
            at += letter_step(pen);
        }
        above = top;
        for (uint32_t i = 0; i < LENGTH(pen->level); i++)
            if (row_is_in_letters(pen, y, pen->level[i]) && pen->from[i] < at)
                pen->from[i] = at;
    }
    draw_line(pen, at, line_end(pen, y), y, end ? WHOLE : DASHED);
    return above;
}

/* The 10-bit code of a brightness in percent. whole: the signal has all codes, otherwise 64 to 940. */
static uint32_t code_of_percent(uint32_t percent, uint32_t whole)
{
    return whole ? 1023u * percent / 100u : (6400u + 876u * percent) / 100u;
}

/* Canon Log has black at 64 and 100 percent at 940, all other movies use all codes */
static void draw_percents(struct pen *pen, uint32_t curve)
{
    static const uint8_t steps[] = { 25, 10, 5 };
    int32_t above = INT32_MAX;
    for (uint32_t percent = 0; percent <= 100u; percent += steps[pen->gain])
        above = draw_value(pen, code_of_percent(percent, curve != CINE_CURVE_LOG && curve != CINE_CURVE_LOG_3), percent, !percent || percent == 100u, above);
}

/* Light in cd/m2 and its code: SMPTE ST 2084, and ITU-R BT.2100 for a screen of 1000 cd/m2. "always": also without gain */
static const struct light { uint16_t light, code; uint8_t always; } pq[] =
{
    { 0, 0, 1 }, { 3, 218, 0 }, { 10, 307, 1 }, { 30, 402, 0 }, { 100, 520, 1 }, { 203, 594, 1 }, { 500, 692, 0 }, { 1000, 769, 1 },
    { 3000, 892, 0 }, { 10000, 1023, 1 },
}, hlg[] =
{
    { 0, 0, 1 }, { 3, 157, 0 }, { 10, 260, 0 }, { 30, 411, 1 }, { 50, 509, 0 }, { 100, 644, 1 }, { 203, 767, 1 }, { 300, 832, 1 },
    { 500, 914, 0 }, { 1000, 1023, 1 },
};

/* Draws the lines for the light in cd/m2, for a movie in HDR PQ or HLG. Without gain only those that are marked "always", with gain all that are
 * in the map.
 * lights: the table for this curve, from dark to bright. many: its length. */
static void draw_lights(struct pen *pen, const struct light *lights, uint32_t many)
{
    int32_t above = INT32_MAX;
    for (uint32_t i = 0; i < many; i++)
        if (pen->gain || lights[i].always)
            above = draw_value(pen, lights[i].code, lights[i].light, !i || i == many - 1u, above);
}

/* Where Canon's zebra begins, also while its stripes are off, and the highest code of the picture. Canon's settings hold the number of a
 * row in its menu: level 1 from 5 percent in steps of 5, level 2 from 50 percent */
static void find_levels(struct pen *pen, uint32_t choice, const struct cine_picture *picture)
{
    const uint32_t *zebra = picture->zebra, whole = picture->range == 0 || picture->range == 3u;
    for (uint32_t i = 0; i < LENGTH(pen->level); i++)
    {
        pen->level[i] = -1;
        pen->from[i] = 0;
    }
    if (choice & CINE_CLIPPING)
        pen->level[2] = picture->highest == 0xFFFFu ? line_of_code(pen, 1023u) : picture->highest && picture->highest <= 1023u
            ? line_of_code(pen, picture->highest) : -1;
    if ((choice & CINE_ZEBRA) && picture->zebra_known && zebra[1] <= 2u)
    {
        if (zebra[1] != 1u && zebra[2] <= 18u)
            pen->level[0] = line_of_code(pen, code_of_percent(5u * zebra[2] + 5u, whole));
        if (zebra[1] && zebra[3] >= 10u && zebra[3] <= 20u)
            pen->level[1] = line_of_code(pen, code_of_percent(5u * zebra[3], whole));
    }
    /* Side by side when one would cover the other */
    pen->names = (int32_t)pen->columns - 2 * letter_step(pen) * (letters_touch(pen, pen->level[0], pen->level[1]) ? 2 : 1);
}

/* After the scale: then it is known how far its numbers reach */
static void draw_levels(struct pen *pen)
{
    for (int32_t i = 0; i < (int32_t)LENGTH(pen->level); i++)
    {
        const int32_t y = pen->level[i], x = i ? pen->names : (int32_t)pen->columns - 2 * letter_step(pen);
        if (y < 0)
            continue;
        draw_line(pen, pen->from[i], line_end(pen, y), y, i < 2 ? LONG_DASHES : WHOLE);
        if (i < 2)
        {
            draw_letter(pen, x, letters_top(pen, y), 'Z');
            draw_letter(pen, x + letter_step(pen), letters_top(pen, y), '1' + i);
        }
    }
}

/* Of Y, Pb and Pr only Y is a brightness. The two others get a line where there is no color */
static void draw_waveform(struct pen *pen, uint32_t kind, uint32_t choice, const struct cine_picture *picture)
{
    const uint32_t all = pen->columns;
    if (kind == CINE_UNIT_KIND_YPBPR)
        pen->columns = all / 3u;
    find_levels(pen, choice, picture);
    if (!(choice & CINE_SCALE))
    {
        draw_levels(pen);
        return;
    }
    if ((choice & CINE_LIGHT) && picture->curve == CINE_CURVE_PQ)
        draw_lights(pen, pq, LENGTH(pq));
    else if ((choice & CINE_LIGHT) && picture->curve == CINE_CURVE_HLG)
        draw_lights(pen, hlg, LENGTH(hlg));
    else
        draw_percents(pen, picture->curve);
    draw_levels(pen);
    if (kind == CINE_UNIT_KIND_YPBPR)
    {
        const int32_t from = (int32_t)pen->columns, y = line_of_code(pen, 512u);
        pen->columns = all;
        if (y >= 0)
            draw_line(pen, from, (int32_t)all, y, DASHED);
    }
}

/* ---- vectorscope ---- */

#define MIDDLE_X 128
#define MIDDLE_Y 127
#define COLUMN(cb) ((512 + (cb)) >> 2)          /* the unit counts a point in this column */
#define LINE(cr) (255 - ((512 + (cr)) >> 2))    /* and in this line */
#define RADIUS 125      /* cells: nearly the strongest blue or red difference that a signal can have */
#define BOX 5           /* cells from its middle to its side */
#define TEXT_AWAY 15    /* from the middle of a box to the middle of its letters */

/* The letters stand on the side of their box that is free of the cross and of the circle */
static const struct target { uint8_t red, green, blue; int8_t text; char name[3]; } targets[] =
{
    { 1, 0, 0,  TEXT_AWAY, "R" },  { 1, 0, 1,  TEXT_AWAY, "Mg" }, { 0, 0, 1,  TEXT_AWAY, "B" },
    { 0, 1, 1, -TEXT_AWAY, "Cy" }, { 0, 1, 0, -TEXT_AWAY, "G" },  { 1, 1, 0, -TEXT_AWAY, "Yl" },
};

/* Times 4096: how much red, green and blue there is in Y, then the factors of Cb = (B - Y) / (2 - 2 blue) and Cr = (R - Y) / (2 - 2 red) */
static const struct standard { int16_t red, green, blue, cb, cr; } standards[] =
{
    { 871, 2929, 296, 2207, 2601 },     /* BT.709: 0.2126, 0.7152, 0.0722 */
    { 1076, 2777, 243, 2177, 2778 },    /* BT.2020: 0.2627, 0.6780, 0.0593: Canon Log, Canon Log 3 and HDR PQ */
};

/* Draws the box and the letters for one color of a 75 % color bar. A color bar in the picture has to put its points into these boxes.
 * t: the color. curve: the curve of the movie. Canon Log, Canon Log 3 and HDR PQ use the factors of BT.2020. */
static void draw_target(struct pen *pen, const struct target *t, uint32_t curve)
{
    const uint32_t log = curve == CINE_CURVE_LOG || curve == CINE_CURVE_LOG_3;
    const struct standard *s = &standards[log || curve == CINE_CURVE_PQ];
    const int32_t full = (log ? 896 : 1023) * 3 / 4;    /* 75 percent; the color differences of Canon Log go from 64 to 960 */
    const int32_t red = t->red * full, green = t->green * full, blue = t->blue * full;
    const int32_t luma = (s->red * red + s->green * green + s->blue * blue + 2048) >> 12;
    const int32_t x = COLUMN(((blue - luma) * s->cb + 2048) >> 12), y = LINE(((red - luma) * s->cr + 2048) >> 12);
    for (int32_t i = -BOX; i <= BOX; i++)
    {
        plot_cell(pen, x + i, y - BOX);
        plot_cell(pen, x + i, y + BOX);
        plot_cell(pen, x - BOX, y + i);
        plot_cell(pen, x + BOX, y + i);
    }
    const int32_t step = letter_step(pen), wide = (t->name[1] ? step : 0) + (GLYPH_COLUMNS << pen->wide);
    for (int32_t i = 0; i < 2 && t->name[i]; i++)
        draw_letter(pen, x - (wide >> 1) + i * step, y + t->text - GLYPH_ROWS, t->name[i]);
}

/* In whole numbers: from the side up to the diagonal, and each point eight times. "off" is how far the point is outside */
static void draw_circle(struct pen *pen)
{
    int32_t x = RADIUS, y = 0, off = 1 - RADIUS;
    while (y <= x)
    {
        for (uint32_t i = 0; i < 4; i++)
        {
            const int32_t sx = i & 1u ? -1 : 1, sy = i & 2u ? -1 : 1;
            plot_cell(pen, MIDDLE_X + sx * x, MIDDLE_Y + sy * y);
            plot_cell(pen, MIDDLE_X + sx * y, MIDDLE_Y + sy * x);
        }
        y++;
        if (off > 0)
            off -= 2 * --x;
        off += 2 * y + 1;
    }
}

/* Draws the scale of the vectorscope: the cross on gray, and the boxes of the six colors. */
static void draw_cross_and_boxes(struct pen *pen, uint32_t curve)
{
    for (int32_t i = -RADIUS; i <= RADIUS; i++)
    {
        plot_cell(pen, MIDDLE_X + i, MIDDLE_Y);
        plot_cell(pen, MIDDLE_X, MIDDLE_Y + i);
    }
    for (uint32_t i = 0; i < LENGTH(targets); i++)
        draw_target(pen, &targets[i], curve);
}

/* Draws the line of skin tones in the vectorscope, from the middle to the upper left. */
static void draw_skin_line(struct pen *pen)
{
    /* Skin of every kind has nearly the same hue. 117 cells times sine and cosine of 33 degrees, in 128 steps, times 4096 */
    for (int32_t i = 0; i < 128; i++)
        plot_cell(pen, MIDDLE_X - ((2039 * i + 2048) >> 12), MIDDLE_Y - ((3140 * i + 2048) >> 12));
}

/* ---- CIE diagram ---- */

#define MARK 5                              /* cells of a mark on an axis */
#define FIFTH (CINE_CIE_UNIT / 5)         /* cells for 0.2 */

/* 0.2 to 0.8 on both axes; the last one at the lower side has no room */
static void draw_axes(struct pen *pen)
{
    const int32_t side = (int32_t)CINE_CIE_SIDE, x0 = CINE_CIE_X0, y0 = CINE_CIE_Y0, wide = 3 * letter_step(pen), high = GLYPH_ROWS * pen->tall;
    for (int32_t i = 0; i < side; i++)
    {
        plot_cell(pen, i, y0);
        plot_cell(pen, x0, i);
    }
    for (int32_t i = 1; i <= 4; i++)
    {
        const int32_t x = x0 + i * FIFTH, y = y0 - i * FIFTH;
        const char number[3] = { '0', '.', '0' + 2 * i };
        for (int32_t j = 0; j < MARK; j++)
        {
            plot_cell(pen, x0 + j, y);
            plot_cell(pen, x, y0 - j);
        }
        for (int32_t j = 0; j < 3; j++)
        {
            draw_letter(pen, x0 + MARK + 3 + j * letter_step(pen), y - high / 2, number[j]);
            if (i < 4)
                draw_letter(pen, x - wide / 2 + j * letter_step(pen), y0 - MARK - 3 - high, number[j]);
        }
    }
}

/* Draws the two axes of the CIE diagram with their numbers into a finished map, before the display gets it.
 * plan: tells how large a cell is on the display, so the letters have the right size. */
void cine_scopes_lines_cie_draw(const struct cine_plan *plan, volatile uint32_t *map)
{
    struct pen pen =
    {
        .map = map,
        .line_words = CINE_CIE_SIDE * CELL_BITS / WORD_BITS,
        .columns = CINE_CIE_SIDE,
        .lines = CINE_CIE_SIDE,
        .mark = CINE_BESIDE_SPOT << 2,    /* the second color belongs to the triangles */
        .wide = plan->layer[CINE_LAYER_LARGER] ? 0 : 1,
        .tall = plan->layer[CINE_LAYER_LARGER] ? 1 : 2,
        .at = { NOWHERE, NOWHERE },
    };
    draw_axes(&pen);
    write_back(&pen, 0);
    write_back(&pen, 1);
}

/* Draws the scale of a waveform or a vectorscope into a finished map, before the display gets it. Which parts it has, the user's choice says:
 * numbers, circle and line of skin tones, levels of the zebra, clipping.
 * plan: the plan with which the map was counted. picture: what Canon says about the live picture. The curve decides which numbers are right. */
void cine_scopes_lines_draw(const struct cine_plan *plan, uint32_t choice, const struct cine_picture *picture, volatile uint32_t *map)
{
    /* The lowest code in the map by gain and Y Position, as Canon's function for the levels has it */
    static const uint16_t firsts[][7] = { { 0 }, { 0, 152, 306, 459, 511 }, { 0, 150, 304, 458, 510, 612, 766 } };
    const uint32_t *layer = plan->layer, vector = plan->area[6] == CINE_UNIT_KIND_VECTOR;
    const uint32_t larger = layer[CINE_LAYER_LARGER], half = larger == CINE_HALF_AS_WIDE;
    struct pen pen =
    {
        .map = map,
        .line_words = layer[4] * CELL_BITS / WORD_BITS,
        .columns = layer[6] + layer[CINE_LAYER_COLUMNS],      /* of the vectorscope the middle may be shown alone */
        .lines = layer[7] + layer[CINE_LAYER_LINES],
        .mark = (plan->spot ? CINE_BESIDE_SPOT : CINE_SECOND) << 2,
        .wide = half || larger == CINE_FOUR_HIGH ? 2 : 1,
        .tall = half || vector ? 2 : 1,
        .gain = plan->levels[0],
        .first = firsts[plan->levels[0]][CINE_CHOICE_Y(choice)],
        .at = { NOWHERE, NOWHERE },
    };
    if (!vector)
        draw_waveform(&pen, plan->area[6], choice, picture);
    else
    {
        if (choice & CINE_SCALE)
            draw_cross_and_boxes(&pen, picture->curve);
        if (choice & CINE_CIRCLE)
        {
            draw_circle(&pen);
            draw_skin_line(&pen);
        }
    }
    write_back(&pen, 0);
    write_back(&pen, 1);
}
