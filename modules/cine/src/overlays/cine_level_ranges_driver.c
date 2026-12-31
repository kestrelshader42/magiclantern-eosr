/* The ranges of brightness in the display unit, for false color: puts them in, takes them out, and answers Canon for each picture whether they are on.
 * Which levels and when: cine_false_color.c, where the order that protects the picture is explained too. */
#include "cine_waveform.h"

/* Red, green and blue of the look: B200FE, 0000FF, 00FF00, FFB2B2, FFFF00, FF0000. As Y, Cb, Cr by BT.709, 8 bits, narrow range */
static const uint8_t colours[CINE_FALSE_RANGES][3] =
{
    [CINE_PURPLE] = {  64, 222, 196 },
    [CINE_BLUE]   = {  32, 240, 118 },
    [CINE_GREEN]  = { 173,  42,  26 },
    [CINE_PINK]   = { 183, 120, 162 },
    [CINE_YELLOW] = { 219,  16, 138 },
    [CINE_RED]    = {  63, 102, 240 },
};

/* Four settings of a range beside its two levels. With these the colors came and went on an EOS R5. Canon's
 * highlight alert has mode 0; what the other three do is not known */
#define RANGE_MODE 2u
#define RANGE_DIRECTION 0u
#define RANGE_C 1u
#define RANGE_WIDTH 7u

#define CANONS_CODE 0xE0000000u         /* our own calls come from below */

/* Shall the display paint its ranges of brightness for this picture? Canon writes "on" or "off" for each picture, as its own zebra needs it. The
 * hook at CINE_LEVEL_HOOK asks here first, in Canon's task for the display.
 * display: 0 rear screen, 1 viewfinder. on: what Canon wants to write. from: who has called Canon's function. That tells a call for a picture from
 * one that switches the display off or belongs to the highlight alert.
 * Returns what is written: 1 while our colors are in this display and nothing stands over the picture, otherwise Canon's own word. */
uint32_t cine_false_color_unit_override(uint32_t display, uint32_t on, uint32_t from)
{
    if (display >= CINE_FALSE_DISPLAYS || from < CANONS_CODE)
        return on;
    cine_false_color.canons[display] = on;
    if (from != CINE_LEVEL_PICTURE)
    {
        /* Canon's highlight alert goes on or off, or Canon ends its work with this display, before it switches the clock off */
        cine_false_color.dark[display] = !on;
        cine_false_color.others[display]++;
        cine_false_color.switched = 1;
        return on;
    }
    cine_false_color.dark[display] = 0;
    cine_false_color.pictures[display]++;
    if (!cine_false_color.ready[display] || !cine_false_color.live)
        return on;
    cine_false_color.painted[display] = 1;
    return 1;
}

/* Switches one range of a display on or off, and notes it, because the display itself cannot be asked.
 * i: number of the range, CINE_PURPLE to CINE_RED. Returns 1: Canon has refused it. 0: done. */
static uint32_t switch_range(uint32_t display, uint32_t i, uint32_t on)
{
    if (cine_canon.range_on(display, i, on))
        return 1;
    cine_false_color.on[display] = (cine_false_color.on[display] & ~(1u << i)) | on << i;
    return 0;
}

/* Canon's functions ask whether the display is on, and then write. No task may switch it off in between, so nobody else runs on this core
 * meanwhile, and "dark" is asked once more. Not 0: not now */
static uint32_t try_lock(uint32_t display)
{
    if (cine_canon.others_wait())
        return 1;
    if (!cine_false_color.dark[display])
        return 0;
    cine_canon.others_go();
    return 1;
}

/* Takes our six ranges out of a display, and gives its unit Canon's own word back. Only under the lock of try_lock().
 * Returns 1: not all of it is done, the next tick has to try again. 0: nothing of ours is left. */
static uint32_t remove_ranges(uint32_t display)
{
    for (uint32_t i = CINE_PURPLE + 1u; i < CINE_FALSE_RANGES; i++)
        if (switch_range(display, i, 0))
            return 1;
    /* Range 0 stays when Canon's highlight alert has it: then Canon has called since we have painted */
    if (!(cine_canon.read(CINE_HIGHLIGHT_ALERT) && cine_false_color.others[display] != cine_false_color.others_painted[display]) && switch_range(display, CINE_PURPLE, 0))
        return 1;
    const uint32_t on = cine_false_color.canons[display];          /* no picture may come any more: the unit gets Canon's last word */
    return cine_canon.level_unit(display, on, 0) || on != cine_false_color.canons[display];
}

/* Takes our colors out of one display, again in each tick until nothing of ours is left. While the display is off it waits */
void cine_level_ranges_leave(uint32_t display)
{
    cine_false_color.ready[display] = cine_false_color.painted[display] = 0;      /* the next picture is Canon's again */
    if (cine_false_color.dark[display] || try_lock(display))
        return;
    cine_false_color.used[display] = remove_ranges(display);
    cine_canon.others_go();
}

/* Gives the display six ranges: the old ones off, then all levels and colors, and only then all on. Not 0: Canon refused */
static uint32_t write_all_ranges(uint32_t display)
{
    for (uint32_t i = 0; i < CINE_FALSE_RANGES; i++)
        if (switch_range(display, i, 0))
            return 1;
    for (uint32_t i = 0; i < CINE_FALSE_RANGES; i++)
        if (cine_canon.range(display, i, RANGE_MODE, RANGE_DIRECTION, RANGE_C, RANGE_WIDTH, cine_false_color.now[i].from, cine_false_color.now[i].to)
            || cine_canon.range_colour(display, i, colours[i][0], colours[i][1], colours[i][2]))
            return 1;
    for (uint32_t i = 0; i < CINE_FALSE_RANGES; i++)
        if (switch_range(display, i, 1))
            return 1;
    return 0;
}

/* All six into this display. Not 0: Canon refused */
uint32_t cine_level_ranges_paint(uint32_t display)
{
    if (try_lock(display))
        return 1;
    cine_false_color.others_painted[display] = cine_false_color.others[display];
    const uint32_t refused = write_all_ranges(display);
    cine_canon.others_go();
    return refused;
}
