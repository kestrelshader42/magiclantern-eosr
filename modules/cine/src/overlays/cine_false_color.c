/* False color: the live picture painted by exposure, by the display itself. Canon shows the live view for photos through the same unit.
 *
 * The display of a DIGIC X camera compares each point of the live picture with eight ranges of brightness and paints it in the color of
 * the range. Canon's zebra uses two of them (6 and 7) and leaves six free: these are ours. No picture is read or counted, so it costs no
 * time and works in a clip too. Canon writes the word that switches the ranges on for each picture, and writes "off" while its zebra is
 * off; a hook there (cine_hooks_driver.c) asks cine_false_color_unit_override() what to write.
 *
 * The order protects the picture: "ready" is set after the last range is in, and taken back before the first one goes out. Canon can
 * refuse any call, for example while the display goes dark, so a refusal ends the work of that tick and a later one goes on.
 *
 * No register of the display is read here: a display that Canon has just switched off has no clock, and a read could then stop the camera.
 * What the ranges are is known from what Canon's functions have taken from us, and from what the hook sees of Canon's own calls: a picture
 * says that the display is on, a call that is for no picture says that Canon has changed range 0 or switches the display off. */
#include "cine_waveform.h"

struct cine_false_color cine_false_color;
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)

/* ---- the levels: which brightness gets which color, for each kind of picture ---- */

/* The picture has 10 bits (codes 0 to 1023), the display compares with 12 bits: one code is four steps. The first and the last of them */
#define FIRST(code) (4u * (code))
#define LAST(code) (4u * (code) + 3u)
#define BRIGHTEST 4095u

/* A highest code of the picture is believed from here on. Every pink range ends below it */
#define HIGHEST_LEAST 613u
#define HIGHEST_MOST 1023u

enum { STANDARD, CANON_LOG, CANON_LOG_3, HDR_PQ, CURVES };

struct curve
{
    uint16_t highest;                   /* the usual highest code: counts when that of the picture is not usable */
    struct cine_range green, pink;    /* 12 bits */
    uint16_t purple_to, blue_to;        /* 12 bits */
    uint16_t yellow_below, red_below;   /* yellow and red begin so many codes below the highest one */
};

static const struct curve curves[CURVES] =
{
    /* The camera's own tone curve is not published: these numbers are the look, not proven with a gray card */
    [STANDARD]    = { 1023, { FIRST(391), LAST(426) }, { FIRST(572), LAST(608) }, LAST(27), LAST(31), 1023 - 969, 1023 - 1003 },
    /* V = 0.45310179 log10(10.1596 x + 1) + 0.12512248, x = 1 at 90 % reflection. Green: x = 0.2, pink: x = 0.4, each 0.1 stop less to
     * 0.1 stop more */
    [CANON_LOG]   = { 1020, { FIRST(342), LAST(361) }, { FIRST(443), LAST(466) }, LAST(133), LAST(141), 46, 17 },
    /* Green and pink: x = 0.2 and 0.4, each 7.5 % of the light less to 7.5 % more. The ends stand in log3_ends */
    [CANON_LOG_3] = { 1020, { 1367, 1441 }, { 1727, 1811 }, 0, 0, 0, 0 },
    /* SMPTE ST 2084, full range: black below about 0.0015 nit, low below 0.014 nit, green 23 to 28 nit, pink 55 to 67 nit, yellow from
     * about 68 % and red from about 84 % of the light at which the picture clips */
    [HDR_PQ]      = { 732, { FIRST(379), LAST(396) }, { FIRST(460), LAST(478) }, LAST(7), LAST(25), 43, 20 },
};

/* The ends of Canon Log 3. The light X at which the picture clips depends on the ISO speed, in ten steps of a third of a stop:
 * X = 16 * 2^((k - 9) / 3); the highest code is 685 at k = 0 and about 37 more for each step. Purple goes to 0.00015 X, blue to
 * 0.0004 X, yellow begins at 0.75 X, red at 0.90 X, each as 4 * 1023 * V with
 * V = 0.36726845 log10(14.98325 x + 1) + 0.12240537 above x = 0.014, V = 1.9754798 x + 0.12512219 below */
#define LOG3_STEPS 10u
#define LOG3_FIRST 685u
#define LOG3_STEP 37u
static const struct { uint16_t purple_to, blue_to, yellow_from, red_from; } log3_ends[LOG3_STEPS] =
{
    { 514, 518, 2561, 2675 }, { 515, 520, 2706, 2821 }, { 516, 522, 2852, 2968 }, { 517, 525, 2999, 3116 }, { 518, 528, 3147, 3264 },
    { 520, 533, 3295, 3413 }, { 522, 538, 3444, 3562 }, { 524, 545, 3594, 3712 }, { 527, 553, 3743, 3862 }, { 531, 564, 3893, 4012 },
};

/* From Canon's word for the curve of the picture. curve_is_known() comes first: what is not known gets no colors in "Auto" */
static uint32_t curve_is_known(uint32_t word)
{
    return word <= CINE_CURVE_PQ || word == CINE_CURVE_LOG_3;     /* not HLG */
}

/* Which of our four curves belongs to Canon's word for the curve of the picture? Everything that is not Canon Log, Canon Log 3 or HDR PQ counts as
 * a standard picture. */
static uint32_t find_curve(uint32_t word)
{
    return word == CINE_CURVE_LOG ? CANON_LOG : word == CINE_CURVE_PQ ? HDR_PQ : word == CINE_CURVE_LOG_3 ? CANON_LOG_3 : STANDARD;
}

/* Which brightness gets which color? Calculates the six ranges for false color.
 * choice: CINE_LEVELS_AUTO takes the curve of the picture, the others name one. word: Canon's word for the curve of the picture. highest: the
 * highest code that the picture can have. It counts only for Canon Log, Canon Log 3 and HDR PQ, and only when that is the picture's own curve:
 * yellow and red then begin below it. Otherwise the usual highest code of the curve counts.
 * range: gets the first and the last level of each color, in 12 bits. No level has two colors. */
void cine_false_color_levels_make(uint32_t choice, uint32_t word, uint32_t highest, struct cine_range range[CINE_FALSE_RANGES])
{
    const uint32_t own = find_curve(word);
    const uint32_t number = choice == CINE_LEVELS_STANDARD ? STANDARD : choice == CINE_LEVELS_LOG_3 ? CANON_LOG_3
        : choice == CINE_LEVELS_PQ ? HDR_PQ : own;
    const struct curve *curve = &curves[number];
    /* The highest code of the picture says nothing about another curve, and Standard does not use it */
    const uint32_t top = number != STANDARD && number == own && highest >= HIGHEST_LEAST && highest <= HIGHEST_MOST ? highest : curve->highest;
    uint32_t purple_to = curve->purple_to, blue_to = curve->blue_to;
    uint32_t yellow_from = FIRST(top - curve->yellow_below), red_from = FIRST(top - curve->red_below);
    if (number == CANON_LOG_3)
    {
        /* The row whose highest code is nearest. Below the first one the first counts: yellow and red then begin above all codes */
        uint32_t k = 0;
        while (k < LOG3_STEPS - 1u && top >= LOG3_FIRST + LOG3_STEP * (k + 1u) - LOG3_STEP / 2u)
            k++;
        purple_to = log3_ends[k].purple_to;
        blue_to = log3_ends[k].blue_to;
        yellow_from = log3_ends[k].yellow_from;
        red_from = log3_ends[k].red_from;
    }
    /* Purple and blue touch each other, and so do yellow and red. No level has two colors */
    range[CINE_PURPLE] = (struct cine_range){ 0, purple_to };
    range[CINE_BLUE]   = (struct cine_range){ purple_to + 1u, blue_to };
    range[CINE_GREEN]  = curve->green;
    range[CINE_PINK]   = curve->pink;
    range[CINE_YELLOW] = (struct cine_range){ yellow_from, red_from - 1u };
    range[CINE_RED]    = (struct cine_range){ red_from, BRIGHTEST };
}

/* ---- when they are in the display: cine_level_ranges_driver.c puts them in ---- */

#define SECOND 50u                      /* ticks */
#define QUICK_TRIES 5u                  /* refusals in a row before the first pause */
#define STILL (SECOND / 2u)             /* no picture for so long: the display is off, or its picture stands */
#define SETTLE 3u                       /* Canon tells the unit first and changes range 0 after that: until then ours wait */
#define ALERT_SILENT (3u * SECOND)      /* Canon's highlight alert switches range 0 once in a second */

/* Reads a word of Canon's, through the table cine_canon. */
static uint32_t word(uint32_t address)
{
    return cine_canon.read(address);
}

/* Canon's highlight alert of the playback has range 0. When its word stays and Canon switches nothing for three seconds, it counts no
 * longer, until Canon switches again */
static uint32_t watch_alert(void)
{
    if (cine_false_color.switched || !word(CINE_HIGHLIGHT_ALERT))
        cine_false_color.switched = cine_false_color.silent = 0;
    else if (cine_false_color.silent < ALERT_SILENT)
        cine_false_color.silent++;
    return word(CINE_HIGHLIGHT_ALERT) && cine_false_color.silent < ALERT_SILENT;
}

/* Once in each tick: does this display get pictures, and has Canon changed something in it since the last tick? */
static void watch_display(uint32_t display)
{
    const uint32_t pictures = cine_false_color.pictures[display], others = cine_false_color.others[display];
    cine_false_color.still[display] = pictures != cine_false_color.pictures_seen[display] ? 0
        : cine_false_color.still[display] + (cine_false_color.still[display] < STILL);
    cine_false_color.pictures_seen[display] = pictures;
    cine_false_color.settle[display] -= cine_false_color.settle[display] != 0;
    if (others == cine_false_color.others_seen[display])
        return;
    cine_false_color.others_seen[display] = others;
    cine_false_color.settle[display] = SETTLE;
    cine_false_color.ready[display] = cine_false_color.painted[display] = 0;      /* range 0 is Canon's or off now: all six again after that */
    cine_false_color.on[display] &= ~(1u << CINE_PURPLE);
}

/* This display is on, as far as Canon has told */
static uint32_t display_is_alive(uint32_t display)
{
    return cine_false_color.pictures_seen[display] && !cine_false_color.dark[display] && cine_false_color.still[display] < STILL;
}

/* Only when the levels are new or when the ranges are not in, also because Canon has changed range 0: see watch_display() */
static void update_ranges(uint32_t display, uint32_t levels, uint32_t curve, uint32_t highest)
{
    struct cine_range next[CINE_FALSE_RANGES];
    uint32_t changed = 0;
    cine_false_color_levels_make(levels, curve, highest, next);
    for (uint32_t i = 0; i < CINE_FALSE_RANGES; i++)
    {
        changed |= next[i].from != cine_false_color.now[i].from || next[i].to != cine_false_color.now[i].to;
        cine_false_color.now[i] = next[i];
    }
    if (!changed && cine_false_color.ready[display])
        return;
    cine_false_color.used[display] = 1;                /* before the first write: whatever happens in it, cine_level_ranges_leave() has to come */
    cine_false_color.ready[display] = cine_false_color.painted[display] = 0;      /* no picture gets a mixture of old and new ones */
    BARRIER();
    if (cine_level_ranges_paint(display))
    {
        /* None, then 2, 5 and 10 seconds, without an end: a refusal never says that the hardware is lost */
        cine_false_color.refused++;
        cine_false_color.pause = cine_false_color.refused < QUICK_TRIES ? 0 : (cine_false_color.refused == QUICK_TRIES ? 2u
            : cine_false_color.refused == QUICK_TRIES + 1u ? 5u : 10u) * SECOND;
        cine_level_ranges_leave(display);
        return;
    }
    cine_false_color.refused = 0;
    BARRIER();
    cine_false_color.ready[display] = 1;
}

/* Why this display gets no colors now */
static uint32_t check_display(const struct cine_camera *camera, uint32_t display, uint32_t show, uint32_t levels, const struct cine_picture *picture)
{
    const uint32_t alert = watch_alert();
    if (!(show >> display & 1u))
        return CINE_NOT_WANTED;
    if (!camera->movie && !(show & CINE_IN_PHOTOS))
        return CINE_PHOTO;
    if (word(CINE_ERROR))
        return CINE_CANON_ERROR;
    if (word(CINE_OUTPUT) >= CINE_FALSE_DISPLAYS)
        return CINE_CABLE;
    if (!camera->live || !camera->idle || alert || cine_false_color.settle[display] || !display_is_alive(display))
        return CINE_COVERED;
    return !picture->known ? CINE_OTHER_PICTURE
        : levels == CINE_LEVELS_AUTO && !curve_is_known(picture->curve & 0xFFu) ? CINE_OTHER_COLORS : cine_false_color.pause ? CINE_NO_LAYER : CINE_FINE;
}

/* One step of false color: puts the ranges into the display in use when they belong there, and takes them out again when not. Our task calls this
 * at each tick, as soon as the change in Canon's program is made, also while false color is off.
 * camera: what Magic Lantern knows about the camera. show: where the colors are wanted, bit 0 rear screen, bit 1 viewfinder, and CINE_IN_PHOTOS.
 * levels: CINE_LEVELS_...
 * Afterwards cine_false_color.shown says whether the colors are seen, and cine_false_color.why what is in the way. */
void cine_false_color_tick(const struct cine_camera *camera, uint32_t show, uint32_t levels)
{
    const uint32_t display = word(CINE_DISPLAY) == 1u;
    struct cine_picture picture;
    cine_picture_read(display, &picture);
    for (uint32_t i = 0; i < CINE_FALSE_DISPLAYS; i++)
        watch_display(i);
    if (cine_false_color.used[!display])               /* only one display is in use, the other one gets Canon's own words back first */
        cine_level_ranges_leave(!display);
    cine_false_color.pause = cine_false_color.pause && show == cine_false_color.show ? cine_false_color.pause - 1u : 0;     /* a new choice is tried at once */
    cine_false_color.show = show;
    cine_false_color.why = check_display(camera, display, show, levels, &picture);
    cine_false_color.live = cine_false_color.why == CINE_FINE;
    if (cine_false_color.live)
        update_ranges(display, levels, picture.curve & 0xFFu, picture.highest);
    else if (cine_false_color.used[display])
        cine_level_ranges_leave(display);
    cine_false_color.shown = cine_false_color.live && cine_false_color.ready[display] && cine_false_color.painted[display];
    cine_false_color.busy = cine_false_color.used[0] || cine_false_color.used[1];
}
