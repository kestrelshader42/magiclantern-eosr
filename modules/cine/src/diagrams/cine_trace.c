/* Attack and Persistence for the camera's own waveform and vectorscope (cine_waveform.h): a finished map gets a brighter trace, and what
 * the map before it showed fades instead of going out at once. Both off: not one access to the map.
 *
 * The old picture needs no memory of its own: the map that is on the display still lies in the ring. This memory is not cached, so it is
 * read and written in pieces of 40 words, and a piece in which nothing changes is not written. Sixteen cells of 10 bits fill five words:
 * the smallest piece in which the cells lie the same way each time. */
#include "cine_waveform.h"

#define PIECE 40u               /* words: 128 cells */
#define GROUP 5u                /* 16 cells */
#define CELL_BITS 10u
#define MAP_WORDS (0x14000u / 4u)   /* 512 x 128 cells, and 256 x 256 as well */

static uint8_t bright[256];     /* the new count for each count */
static uint32_t bright_for;     /* 1 more than the choice of Attack that it was made for */

/* One step for each doubling of the count; Attack lifts it by two or four of them. A count that is brighter than its step stays, so the
 * second color stays too */
static void make_shades(uint32_t attack)
{
    static const uint8_t steps[8] = { 43, 64, 86, 107, 129, 150, 165, 179 }, lift[] = { 0, 2, 4 };
    for (uint32_t count = 1; count < 256u; count++)
    {
        const uint32_t step = 31u - (uint32_t)__builtin_clz(count) + lift[attack], as_step = steps[step < 7u ? step : 7u];
        bright[count] = attack && as_step > count ? as_step : count;
    }
    bright_for = attack + 1u;
}

/* The count that begins at this bit of a group; from place 25 on it goes on in the next word */
static uint32_t read_count(const uint32_t *words, uint32_t bit)
{
    const uint32_t at = bit / 32u, up = bit % 32u;
    return (words[at] >> up | (up > 24u ? words[at + 1u] << (32u - up) : 0)) & 0xFFu;
}

/* Not 0: one of these cells has a count. The masks leave out the two bits of each cell with the number of the quarter */
static uint32_t has_counts(const uint32_t *words)
{
    return (words[0] & 0x3FCFF3FCu) | (words[1] & 0xCFF3FCFFu) | (words[2] & 0xF3FCFF3Fu) | (words[3] & 0xFCFF3FCFu) | (words[4] & 0xFF3FCFF3u);
}

/* Each cell: the brighter one of its new count and what is left of the old one. keep: eighths of the old one. scale: the count of the old
 * scale, which is drawn anew into each map and does not fade */
static void write_group(uint32_t *now, const uint32_t *old, uint32_t keep, uint32_t scale)
{
    for (uint32_t bit = 2; bit < 16u * CELL_BITS; bit += CELL_BITS)
    {
        const uint32_t count = read_count(now, bit), was = read_count(old, bit);
        const uint32_t left = was == CINE_SECOND || was == scale ? 0 : was * keep >> 3;
        uint32_t want = bright[count];
        if (left > want)
            want = left;
        if (want == scale && want != CINE_SECOND)
            want++;             /* this count is the scale's alone */
        const uint32_t change = count ^ want, at = bit / 32u, up = bit % 32u;
        now[at] ^= change << up;
        if (up > 24u)
            now[at + 1u] ^= change >> (32u - up);
    }
}

/* Makes the trace of a finished map brighter (Attack), and lets the trace of the map before fade into it (Persistence). With both off it does
 * nothing.
 * choice: holds both settings. map: the new map, changed in place. before: the map that the display shows now, or 0 when there is none. */
void cine_scopes_trace_draw(uint32_t choice, volatile uint32_t *map, const volatile uint32_t *before)
{
    static const uint8_t eighths[] = { 0, 4, 7 };
    static uint32_t now[PIECE], old[PIECE];     /* only the task of the waveform comes here */
    const uint32_t attack = CINE_CHOICE_ATTACK(choice), fade = CINE_CHOICE_FADE(choice);
    const uint32_t keep = before && fade <= 2u ? eighths[fade] : 0, scale = choice & CINE_SPOT ? CINE_BESIDE_SPOT : CINE_SECOND;
    if (attack > 2u || (!attack && !fade))
        return;
    if (bright_for != attack + 1u)
        make_shades(attack);
    for (uint32_t i = 0; i < PIECE; i++)
        old[i] = 0;
    for (uint32_t at = 0; at < MAP_WORDS; at += PIECE)
    {
        uint32_t changed = 0;
        for (uint32_t i = 0; i < PIECE; i++)
            now[i] = map[at + i];
        if (keep)
            for (uint32_t i = 0; i < PIECE; i++)
                old[i] = before[at + i];
        for (uint32_t i = 0; i < PIECE; i += GROUP)
            if (has_counts(now + i) || has_counts(old + i))
            {
                write_group(now + i, old + i, keep, scale);
                changed = 1;
            }
        if (changed)
            for (uint32_t i = 0; i < PIECE; i++)
                map[at + i] = now[i];
    }
}
