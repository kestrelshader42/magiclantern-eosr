#ifndef _cine_waveform_h_
#define _cine_waveform_h_

/* A waveform or a vectorscope that the camera's own chip counts (DIGIC X), over the live picture of a movie, on every picture and
 * without load for the processor. Canon's firmware has the unit and a display layer for it, but does not use them in these cameras.
 *
 *   cine_waveform.c        may a diagram be over the picture now, and if not, why
 *   cine_waveform_driver.c the unit: each call for it, the steps from the live view to the map on the display and back
 *   cine_waveform_layer_driver.c   the layer of the display on which a diagram stands
 *   cine_waveform_program.c    is Canon's program the known one, and the right of the unit to write into memory
 *   cine_waveform_open_driver.c    may the unit open with this live view? Asked by the hook, on core 1
 *   cine_waveform_plan.c   kind, size, place and colors of a diagram as numbers for the unit and for the display
 *   cine_scale.c           lines, numbers and letters in a finished map
 *   cine_trace.c           a brighter trace, and one that fades
 *   cine_drawn.c           two diagrams that the processor draws in the same window: histogram and CIE diagram (cine_cie.c)
 *   cine_playback.c        all of them for one picture in playback, counted by the processor
 *   cine_picture_lines_driver.c    copies the lines of that picture
 *   cine_canon_histogram.c hides Canon's own histogram meanwhile
 *   cine_false_color.c     colors by exposure, painted by the display itself; needs none of the above
 *   cine_level_ranges_driver.c     and puts their levels into the display
 *   cine_markers.h         lines and frames over the picture
 *   cine_memory.c          only reads: does Canon use the memory of the maps? The diagrams wait for its answer
 *   cine_canon_api.c       Canon's functions that all of these call
 *   cine_hooks_driver.c    the changes in Canon's program
 *   cine_waveform_task.c   the task: what is wanted, when the live view is stopped for a change, one step of everything at each tick
 *   cine_log.c             lines for ML/LOGS/DEBUG.LOG: what was wanted, what the camera answered
 *   cine_camera.h          which file has the addresses, picture sizes and places on the display: cine_r6_190.h
 *
 * Only files with a name that ends in _driver.c decide what a unit of the chip does and when. They call functions of Canon's for it, which write the
 * registers. _canon_api.c: the interface to Canon's program, which of its functions are called. All others calculate, or draw into a map in memory.
 *
 * The unit tests run all of these on a PC too, with a camera of their own behind them (tests/README.md). ARCHITECTURE.md shows how the parts of the
 * module work together. */

/* ---- what the unit needs of the camera ----
 *
 * Picture    comes straight from the live view, inside the chip. No EDMAC channel, no copy of the picture.
 * Maps       the unit writes them into memory by itself: 0x14000 bytes for each picture, 2.5 MB a second at 30p, 5 MB at 60p.
 *            Four of them (CINE_MAPS_MANY), so that it never writes into one that a display may still show. They are not allocated:
 *            the place is fixed (CINE_MAPS), and "Memory Check" looks whether Canon uses it.
 * The right  each memory window has a list of the parts of the chip that may use it. The writer of this unit (number 0x46) is in
 * to write   none, and Canon stops the camera when it writes all the same. So Canon gets a copy of the lists with it in window 2.
 * Interrupts 0x1C5 (the counter is empty) and 0x185 (a map is finished), with Canon's own handlers. Nobody else may have them.
 * Power      units 8, 3, 9 and 4 of the chip have to be on, as Canon has them in the live view of a movie. They are only looked at,
 *            never switched on. In photo mode Canon leaves 9 and 4 off: this is why there is no waveform.
 * Core       Canon opens and closes the unit on core 1, so each call for it is made there.
 * Display    one layer that Canon has for this diagram and does not use.
 * Program    two changes, both only in RAM: the hook at CINE_HOOK and the address of the lists at CINE_LIST_WORD.
 *
 * Another camera needs a file of its own like cine_r6_190.h: the addresses, the check sums, the picture sizes that the unit takes, and
 * memory for the maps that belongs to nobody. */

#include <stdint.h>
#include "cine_camera.h"
#include "cine_parts.h"
#include "cine_pointer.h"

/* ---- what the user chooses, in one word, so that a change is seen at once ---- */

enum { CINE_LINE, CINE_RGB, CINE_YPBPR, CINE_VECTOR, CINE_SELECT,     /* vectorscope; one line of the picture */
       CINE_HISTOGRAM, CINE_HISTOGRAM_RGB, CINE_CIE };                    /* from here on drawn by the processor (cine_drawn.c) */
enum { CINE_SIZE_NORMAL, CINE_SIZE_TWICE, CINE_SIZE_FULL };      /* full: over the whole picture. A vectorscope with gain 4x is always normal */
#define CINE_CHOICE_MAKE(type, size, gain, left) ((type) | (size) << 4 | (gain) << 8 | (left) << 12)
#define CINE_CHOICE_TYPE(c)  ((c) & 15u)
#define CINE_CHOICE_SIZE(c)  ((c) >> 4 & 3u)
#define CINE_CHOICE_GAIN(c)  ((c) >> 8 & 3u)  /* 0: 1x, 1: 2x, 2: 4x; waveform: a part of the levels, vectorscope: its middle */
#define CINE_CHOICE_LEFT(c)  ((c) >> 12 & 1u)
#define CINE_SCALE (1u << 13)         /* with lines, numbers and letters */
#define CINE_CIRCLE (1u << 14)        /* and in the vectorscope the circle and the line of skin tones */
#define CINE_SPOT (1u << 15)          /* the square in the middle of the picture once more, in red: line and vectorscope */
#define CINE_LIGHT (1u << 16)         /* the numbers are the light of HDR PQ or HLG in cd/m2, not percent, when the movie has that curve */
#define CINE_ZEBRA (1u << 17)         /* lines at the levels of Canon's zebra */
#define CINE_CLIPPING (1u << 18)      /* and at the highest code that this picture can have */
#define CINE_NOT_REAR (1u << 19)      /* nothing on the rear screen */
#define CINE_NOT_FINDER (1u << 20)    /* nothing in the viewfinder */
#define CINE_Y(n) ((n) << 21)         /* with gain: where the part of the levels begins, 0 to 6 for 0, 15, 30, 45, 50, 60, 75 percent */
#define CINE_CHOICE_Y(c) ((c) >> 21 & 7u)
#define CINE_Y_TWICE_MOST 4u          /* the highest one with gain 2x: above it Canon's function stops the camera */
#define CINE_OPACITY(n) ((n) << 24)   /* 0 to 5 for standard, 100, 80, 60, 40, 20 percent */
#define CINE_CHOICE_OPACITY(c) ((c) >> 24 & 7u)
#define CINE_ATTACK(n) ((n) << 27)    /* 0 to 2: a brighter trace */
#define CINE_CHOICE_ATTACK(c) ((c) >> 27 & 3u)
#define CINE_FADE(n) ((n) << 29)      /* 0 to 2: the trace of the map before fades */
#define CINE_CHOICE_FADE(c) ((c) >> 29 & 3u)
/* For CINE_SELECT: the place in the height, 0 to 65535 */
extern volatile uint32_t cine_selected_line;

/* off; the unit is opened with the live view, but counts nothing; the waveform is seen */
enum { CINE_WANT_OFF, CINE_WANT_ONLY_OPEN, CINE_WANT_SHOW };
/* Together with one of them: the unit opens with each live view that comes anyway, also while no diagram is on. In a clip the live view
 * cannot be stopped, so this is the only way to switch a diagram on then */
#define CINE_READY_FOR_CLIP 4u

/* ---- why there is no waveform ---- */

enum cine_why
{
    CINE_FINE,
    CINE_NOT_WANTED,
    CINE_NEXT_LIVE_VIEW,
    CINE_PHOTO,
    CINE_CABLE,
    CINE_HOT,
    CINE_CANON_ERROR,
    CINE_MAGNIFIED,
    CINE_COVERED,         /* a menu or a message of Canon's, only for a moment */
    CINE_CLIP_FIRST,      /* the card is too slow for the clip: until its end the memory bus belongs to it alone */
    CINE_OTHER_PICTURE,
    CINE_OTHER_SIZE,
    CINE_HDR,
    CINE_NO_POWER,
    CINE_BUSY,
    CINE_OTHER_PROGRAM,
    CINE_NO_PATCH,
    CINE_NO_RIGHT,
    CINE_NO_START,        /* the unit is not left alone after the opening */
    CINE_NO_MAP,
    CINE_NO_LAYER,
    CINE_MEMORY_NOT_SEEN, /* cine_memory.c */
    CINE_MEMORY_TAKEN,
    CINE_NO_READ,         /* from here on only the diagrams that the processor draws */
    CINE_NO_COUNT,
    CINE_NO_PICTURE,
    CINE_OTHER_COLORS,
    CINE_NO_MEMORY,
    CINE_WHYS
};
const char *cine_reason_text(uint32_t why);

/* ---- the opening: written by the hook on core 1, read by everybody ---- */

enum
{
    CINE_LOG_MODE, CINE_LOG_WIDTH, CINE_LOG_HEIGHT,
    CINE_LOG_P10, CINE_LOG_P14, CINE_LOG_P18, CINE_LOG_P1C,
    CINE_LOG_POWER,                                   /* four words: units 8, 3, 9, 4 */
    CINE_LOG_CLEARED = CINE_LOG_POWER + 4,          /* handler, cores, receiver */
    CINE_LOG_FINISHED = CINE_LOG_CLEARED + 3,
    CINE_LOG_SET = CINE_LOG_FINISHED + 3, CINE_LOG_RIGHT,
    CINE_LOG_WORDS
};

struct cine_opening
{
    uint32_t wanted;        /* written by the task: the hook may say yes */
    uint32_t asked;         /* number of the live view that Canon prepares */
    uint32_t given;         /* and of the last one that got the unit */
    uint32_t answered;      /* the same as asked, when the words below belong to it */
    uint32_t why;           /* enum cine_why */
    uint32_t condition;     /* which one failed, 1 for the first of the table; 0: none */
    uint32_t value;         /* and what stood there */
    uint32_t parameters;    /* where Canon's parameters of this live view are */
    uint32_t core;          /* on which core the hook was, for the log */
    uint32_t log[CINE_LOG_WORDS];
};
extern struct cine_opening cine_opening;

/* ---- what the unit and its display layer get ---- */

struct cine_plan
{
    uint32_t area[8];       /* 0, 0, size that goes in, size that is counted, kind of diagram, cells in a line of the map */
    uint32_t levels[2];     /* range of levels: 0 all, 1 half, 2 a quarter; where it begins, in percent */
    uint32_t colour[25];    /* display, then six colours: background, lines, one for each quarter of a line of the map */
    uint32_t layer[14];
    uint32_t spot, edges[4];    /* 0x100: with the square; its first and last column, first and last line, in the size that is counted */
    uint32_t line;              /* the line that is counted, for CINE_SELECT */
    uint32_t opacity;           /* of the whole diagram, 255: nothing shines through */
    uint32_t moves, home[2];    /* CINE_MOVES_...: which of the places in cine_position counts; column and line without one */
};
/* The histogram with the waveform, the CIE diagram with the vectorscope; and the same two in the viewfinder */
enum { CINE_MOVES_WAVEFORM, CINE_MOVES_VECTOR, CINE_MOVES_FINDER, CINE_MOVES_NOT = 2 * CINE_MOVES_FINDER };
enum { CINE_LAYER_DISPLAY = 0, CINE_LAYER_LOW = 2, CINE_LAYER_HIGH = 3, CINE_LAYER_X = 8, CINE_LAYER_Y = 9,
       CINE_LAYER_COLUMNS = 10, CINE_LAYER_LINES = 11, CINE_LAYER_LARGER = 12 };
/* layer[CINE_LAYER_LARGER]: how many points a cell gets, across and down. None of them: one */
enum { CINE_TWICE_HIGH = 0x01, CINE_TWICE_WIDE = 0x02, CINE_FOUR_HIGH = 0x04, CINE_FOUR_WIDE = 0x08, CINE_HALF_AS_WIDE = 0x20 };
enum { CINE_UNIT_KIND_SELECT = 1, CINE_UNIT_KIND_YPBPR = 2, CINE_UNIT_KIND_RGB = 4, CINE_UNIT_KIND_VECTOR = 8 };    /* in area[6], Canon's numbers */

/* The live picture as Canon describes it to the display. It can change with each map, the ISO sets the highest code */
struct cine_picture
{
    uint32_t known;
    uint32_t matrix;        /* 0 BT.709, 1 BT.601, 2 BT.2020, 3 Cinema Gamut */
    uint32_t range;         /* 0 and 3: the codes 0 to 1023 */
    uint32_t curve;
    uint32_t highest;       /* the highest code that can be in it, 0xFFFF: all; 0: not known at the moment */
    uint32_t zebra[4];      /* Canon's setting: on, pattern (0, 1, or 2 for both), number of level 1 and of level 2 */
    uint32_t zebra_known;
};
enum { CINE_CURVE_LOG = 2, CINE_CURVE_PQ = 3, CINE_CURVE_HLG = 4, CINE_CURVE_LOG_3 = 5 };

/* The count that the display shows in the second color, for the scale and for the points of the square. The unit itself writes it only
 * for these; a trace ends at 254. With the square the scale has to leave it alone and takes another count, one that no trace gets */
#define CINE_SECOND 255u
#define CINE_BESIDE_SPOT 171u

/* cine_scale.c. map: a map of this plan that the unit has finished */
void cine_scopes_lines_draw(const struct cine_plan *plan, uint32_t choice, const struct cine_picture *picture, volatile uint32_t *map);
/* cine_trace.c. A brighter trace, and the one of the map before fades into it. before: 0, or the map that the display shows */
void cine_scopes_trace_draw(uint32_t choice, volatile uint32_t *map, const volatile uint32_t *before);

void cine_picture_read(uint32_t display, struct cine_picture *picture);

/* ---- the steps ---- */

enum { CINE_CLOSED, CINE_SETTLING, CINE_LEAVING, CINE_READY, CINE_COUNTING, CINE_STOPPING, CINE_LOST };

struct cine_waveform_state
{
    uint32_t state, since;      /* since: ticks */
    uint32_t opening;           /* number of the opening that these words belong to */
    uint32_t why;               /* fault of the unit, until the next good map */
    uint32_t tries;             /* faults since the last time that all was good */
    uint32_t pictures, place;   /* looks since the start that found a new live picture, Canon's place in its ring of them */
    uint32_t passed;            /* for the log: live pictures since the start, also those between two looks */
    uint32_t clip_first;        /* this clip needs the memory for itself */
    uint32_t in_clip, clip_now, clip_most;  /* a clip runs; how much of Canon's memory for it is in use, in percent, and the most so far */
    uint32_t still, still_at;   /* ticks of a live view without a new picture there, and their number then */
    uint32_t wait;              /* number of a picture or map */
    uint32_t left, to_stop, away;
    uint32_t choice, width, height;
    uint32_t writing, finishing, last[2];   /* maps; last: the one shown last on each display */
    uint32_t shown, hidden[2];
    uint32_t seen, quiet, maps;
    volatile uint32_t done;     /* finished maps since the start, counted by Canon's interrupt */
    uint32_t finished_at, shortest, longest;    /* microseconds between two finished maps */
    uint32_t elsewhere;         /* for the log: calls that found themselves on the wrong core */
    uint32_t took[8];           /* and the longest time in microseconds, interrupts in between included, of the calls for: receiver, area,
                                 * levels, matrix, spot, line, address of a map, stop */
    uint32_t drawing, drawing_least, drawn;     /* the longest and the shortest time for the drawing in one map, and in how many maps */
    uint32_t state_at_close;
    struct cine_plan plan;
};
extern struct cine_waveform_state cine_waveform_state;

/* What Magic Lantern knows about the camera */
struct cine_camera { uint32_t movie, live, idle; };

/* CINE_FINE: the waveform belongs over the picture now */
uint32_t cine_view_check(const struct cine_camera *camera);
/* Every 20 ms, on core 0. show: the waveform belongs over the picture */
void cine_waveform_tick(uint32_t show, uint32_t choice);
/* After each step. live: the picture of a movie is on the display. 1: since a second not one of its pictures has passed the unit */
uint32_t cine_view_other_way_check(uint32_t live);
/* 1: a clip runs, or a photo or a clip is written */
uint32_t cine_camera_is_busy(void);
/* 1: Canon has the unit open, and it is an opening of ours */
uint32_t cine_unit_is_open(void);
/* The hook asks this on Canon's task. 1: the unit opens together with this live view */
uint32_t cine_opening_decide(uint32_t parameters, uint32_t zero, uint32_t one);

/* Before the two changes. 1: Canon's program is the known one, and cine_lists is ready */
uint32_t cine_program_is_known(void);
uint32_t cine_program_difference(void);     /* for the log: where the first part begins that is another one, 0: none */
struct cine_region { uint32_t address, bytes, crc; };     /* a part of Canon's program and its CRC-32 */
uint32_t cine_regions_are_known(const struct cine_region *regions, uint32_t count);
uint32_t cine_lists_make(void);
#define CINE_LISTS_WORDS 211u
extern uint32_t cine_lists[CINE_LISTS_WORDS];

/* The line of a picture of this height for a place, 0 to 65535 */
uint32_t cine_plan_line(uint32_t place, uint32_t height);
/* 0: no plan for this picture or this choice */
uint32_t cine_plan_make(uint32_t choice, uint32_t width, uint32_t height, uint32_t display, struct cine_plan *plan);
/* Width and height of a diagram in points of the display */
void cine_plan_size(const struct cine_plan *plan, uint32_t size[2]);

/* ---- the maps and the layer, for those who draw without the unit ---- */

#define CINE_MAPS_MANY 4u
volatile uint32_t *cine_map_address(uint32_t map);
/* 1: the unit writes into no map and shows none. Two pictures later the last one is written */
uint32_t cine_maps_are_free(void);
/* 1: Canon refused it. The map is noted in cine_waveform_state.last: nobody writes into it until both displays have another one */
uint32_t cine_layer_show(struct cine_plan *plan, uint32_t map);
uint32_t cine_layer_prepare(uint32_t display, const struct cine_plan *plan);  /* its colors, before the first map. Not 0: Canon has refused it */
void cine_layer_hide(uint32_t display);

/* Where the user has put a diagram, for each of CINE_MOVES_...: its middle, x / 4 and y / 4 in points of the rear screen, in two bytes, or x / 8 and
 * y / 8 in the viewfinder; 0: at the right or left. It counts from the next map on, so nothing begins anew */
extern volatile uint32_t cine_position[CINE_MOVES_NOT];
/* The diagram that is on a display now, or 0; width and height of a diagram; the place whose middle is nearest to x, y */
const struct cine_plan *cine_displayed_plan(void);
void cine_plan_corner(const struct cine_plan *plan, uint32_t to[2]);   /* where it is to stand now */
uint32_t cine_plan_position_near(const struct cine_plan *plan, int32_t x, int32_t y);
/* The place so many steps beside this one, 0: beside the right or left. A step is as small as the display allows, 16 points */
uint32_t cine_plan_position_move(const struct cine_plan *plan, uint32_t place, int32_t right, int32_t down);
/* 1: this diagram is to stand somewhere else than it does */
uint32_t cine_plan_position_has_changed(const struct cine_plan *plan);

/* ---- histogram and CIE diagram: cine_drawn.c, cine_cie.c ---- */

struct cine_drawn
{
    uint32_t why, shown, display, choice;
    uint32_t map, at;           /* the map at work, and how much of it is done */
    uint32_t quiet, wait, bad;  /* ticks */
    uint32_t table, sum, still; /* Canon's histogram: the table seen last, its numbers, ticks without a change */
    uint32_t width, height, counted_lines, matrix, range, curve;    /* of the picture that is counted */
    uint32_t points, maps, longest;     /* for the log: points in Canon's count, maps shown, longest tick in microseconds */
    struct cine_plan plan;
};
extern struct cine_drawn cine_drawn;
/* Every 20 ms, before cine_waveform_tick() */
void cine_drawn_tick(uint32_t show, uint32_t choice);
/* Height of a column, 0 to 128 */
uint32_t cine_drawn_bar_height(uint32_t count, uint32_t points, uint32_t factor);
/* All columns, from numbers that stand one table behind the other: brightness, red, green, blue, 256 each. Then the light of a cell */
void cine_drawn_bars_make(uint32_t (*number)(uint32_t n), uint32_t points, uint32_t colors);
uint32_t cine_drawn_histogram_cell(uint32_t x, uint32_t y);
/* "many" cells of 10 bits into the map: the number of the quarter of a line of 512, above it the light */
void cine_drawn_cells_write(volatile uint32_t *to, uint32_t many, uint32_t (*light)(uint32_t x, uint32_t y), uint32_t y);
/* 1: Canon's list of memory users lets this display read the memory of the maps */
uint32_t cine_drawn_display_can_read(uint32_t display);
/* A histogram as Canon's own one is set: brightness, or red, green and blue. Other choices stay as they are. settings: the word CINE_CANON_SETTINGS */
uint32_t cine_drawn_choice_as_canon(uint32_t choice, uint32_t settings);

#define CINE_CIE_SIDE 256u    /* cells and lines */
#define CINE_CIE_X0 8         /* x = y = 0 is this cell; 0.1 is 28 cells */
#define CINE_CIE_Y0 247
#define CINE_CIE_UNIT 280
/* 0: a matrix, range or curve that is not known. points: how many will be counted */
uint32_t cine_counted_cie_begin(const struct cine_picture *picture, uint32_t points);
/* Column and line for a color in codes of 10 bits, also outside of the diagram. 0: too dark for a color */
uint32_t cine_counted_cie_cell_find(uint32_t y, uint32_t cb, uint32_t cr, int32_t place[2]);
void cine_counted_cie_line_count(const volatile uint32_t *from, uint32_t pairs, uint8_t *counts);
/* The counts become light; in free cells the horseshoe, and in the second color BT.709 and BT.2020 */
void cine_counted_cie_map_finish(uint8_t *counts);
/* cine_scale.c: both axes with numbers */
void cine_scopes_lines_cie_draw(const struct cine_plan *plan, volatile uint32_t *map);

/* ---- the same diagrams in playback: cine_playback.c ---- */

#define CINE_STILL_WIDTH 1600u        /* points in the longest line of a picture in playback, */
#define CINE_STILL_BYTES (CINE_STILL_WIDTH / 2u * 5u + 32u)     /* and what one copy brings at most */
struct cine_still     /* a picture in Canon's memory, 10 bits, two points in 5 bytes. Only words: they are compared one by one */
{
    uint32_t low, high, pitch;          /* where its first line begins, and bytes from line to line */
    uint32_t x, y, width, height;       /* the part without black sides; x and width are multiples of 8 */
    uint32_t matrix, range, curve;      /* as in struct cine_picture */
    uint32_t number;                    /* Canon's word for this picture */
};
struct cine_playback
{
    uint32_t why, shown, display, choice, wanted;
    uint32_t phase, at, map;            /* the portion at work */
    uint32_t quiet, steady, bad, wait;  /* ticks */
    uint32_t step, points, columns, factor;
    uint32_t maps, longest;             /* for the log: diagrams shown, longest tick in microseconds */
    struct cine_still picture;
    struct cine_plan plan;
};
extern struct cine_playback cine_playback;
/* Every 20 ms, before cine_drawn_tick() */
void cine_playback_tick(uint32_t wanted, uint32_t choice);

/* ---- Canon's own histogram: cine_canon_histogram.c ---- */

struct cine_canon_histogram
{
    volatile uint32_t must_go, away, asked;     /* away: the dialog that we have hidden, 0: none */
    uint32_t gone, waited, since, pause;        /* ticks */
    /* for a test: steps so far, the last answer of Canon's timer, how often our function ran, how often it hid the dialog, and what was on the
     * screen right after that */
    volatile uint32_t steps, answer, runs, hidden, after;
};
extern struct cine_canon_histogram cine_canon_histogram;
/* 1: a diagram of this choice lies over it on the display in use, where it stands now or will stand; also while it is hidden */
uint32_t cine_canon_histogram_is_covered(uint32_t choice);
/* The words that say it: Canon's dialog, its first word, its window */
struct cine_histogram_words { uint32_t dialog, mark, window, state; };
struct cine_histogram_words cine_canon_histogram_read(void);
/* Is it on the screen? None: no live view, or an INFO page without it */
enum { CINE_HISTOGRAM_NONE, CINE_HISTOGRAM_HIDDEN, CINE_HISTOGRAM_SHOWN };
uint32_t cine_canon_histogram_state_read(void);
/* Canon has 30 timers for everybody in its GUI and stops the camera when somebody asks for one more. So they are counted before each request, and
 * the last 8 stay for Canon, also while we have ours. The count is no reservation, therefore so many. */
#define CINE_TIMERS 30u
#define CINE_TIMERS_FOR_CANON 8u
/* What Canon's timer answers: an even number that is not 0 when it has taken the call, an odd one when it has not */
static inline uint32_t cine_timer_is_refused(int answer) { return answer & 1; }
/* Every 20 ms, as long as a diagram is wanted or it is away. there: a diagram is on the display; coming: nothing is in its way */
void cine_canon_histogram_tick(uint32_t wanted, uint32_t there, uint32_t coming);

/* ---- false color: cine_false_color.c ---- */

/* From dark to bright, also the numbers of the ranges in the display */
enum { CINE_PURPLE, CINE_BLUE, CINE_GREEN, CINE_PINK, CINE_YELLOW, CINE_RED, CINE_FALSE_RANGES };
enum { CINE_LEVELS_AUTO, CINE_LEVELS_STANDARD, CINE_LEVELS_LOG_3, CINE_LEVELS_PQ };
struct cine_range { uint16_t from, to; };     /* both belong to the color; 12 bits */
/* word: Canon's word for the curve of the picture; highest: its highest code of 10 bits, 0xFFFF for none */
void cine_false_color_levels_make(uint32_t choice, uint32_t word, uint32_t highest, struct cine_range range[CINE_FALSE_RANGES]);

#define CINE_FALSE_DISPLAYS 2u  /* rear screen and viewfinder: the number of the display in all of these */
struct cine_false_color
{
    volatile uint32_t ready[2];     /* our ranges are in this display */
    volatile uint32_t live;         /* and nothing stands over the picture */
    volatile uint32_t canons[2];    /* from the hook: what Canon wanted last */
    volatile uint32_t painted[2];   /* a picture came with our colors */
    volatile uint32_t switched;     /* Canon has switched range 0 since the last look */
    volatile uint32_t pictures[2], others[2];   /* from the hook: how many pictures, and how many calls of Canon's for something else */
    volatile uint32_t dark[2];      /* from the hook: Canon's last call was "off" for no picture: the display goes dark */
    uint32_t pictures_seen[2], others_seen[2], others_painted[2], still[2], settle[2];
    uint32_t on[2];                 /* a bit for each range that Canon's functions have switched on for us */
    uint32_t used[2];               /* something of ours may be in this display */
    uint32_t why, shown, busy;      /* enum cine_why; colors are seen; something has to be taken out */
    uint32_t refused, pause, silent, show;
    struct cine_range now[CINE_FALSE_RANGES];
};
extern struct cine_false_color cine_false_color;
/* Every 20 ms. show: bit 0 rear screen, bit 1 viewfinder, and CINE_IN_PHOTOS: over the live view for photos too, not only for movies */
#define CINE_IN_PHOTOS 4u
#define CINE_COLOURS_READY 8u     /* a button can switch them on: the change in Canon's program is made before, because a clip allows none */
void cine_false_color_tick(const struct cine_camera *camera, uint32_t show, uint32_t levels);
/* The hook asks this on Canon's task for the display, for each picture. from: who has called Canon's function. The word for the unit */
uint32_t cine_false_color_unit_override(uint32_t display, uint32_t on, uint32_t from);
/* cine_level_ranges_driver.c: the six ranges into a display (not 0: refused), and out of it again */
uint32_t cine_level_ranges_paint(uint32_t display);
void cine_level_ranges_leave(uint32_t display);

/* ---- Canon's side: cine_canon_api.c on the camera, a camera of words in the test ---- */

struct cine_canon
{
    uint32_t (*read)(uint32_t address);
    void (*write)(uint32_t address, uint32_t value);
    volatile uint32_t *(*map)(uint32_t low);    /* a map as the processor sees it, not cached */
    uint32_t (*core)(void);
    int (*others_wait)(void);       /* no other task runs on this core from now on, interrupts do; not 0: refused, then no others_go() */
    int (*others_go)(void);
    void (*to_core)(uint32_t core);
    void (*on_done)(void (*done)(uint32_t), uint32_t argument);
    void (*area)(const uint32_t *words);
    void (*levels)(const uint32_t *words);
    void (*matrix)(uint32_t unit, const uint32_t *words);
    void (*spot)(uint32_t on, const uint32_t *edges);
    void (*line)(uint32_t line);
    void (*start)(const uint32_t *words);
    int (*colour)(const uint32_t *words);
    int (*opacity)(uint32_t display, uint32_t opacity);
    int (*show)(const uint32_t *words);
    uint32_t (*hide[2])(uint32_t who, uint32_t layer, uint32_t zero, uint32_t zero_too);
    uint32_t (*unhide[2])(uint32_t who, uint32_t layer, uint32_t zero, uint32_t zero_too);
    /* Magic Lantern's live view picture: two points in a word, Cb, Y, Cr, Y from the lowest byte on, Cb and Cr signed. 0: none now */
    const volatile uint32_t *(*picture)(uint32_t *width, uint32_t *height);
    uint8_t *(*counts)(uint32_t needed);        /* 65536 bytes, or 0. Not needed: given back */
    /* Canon's copy of so many bytes, a multiple of 32, from its picture memory. Valid until the next call; 0: refused */
    uint32_t *(*still_line)(uint32_t low, uint32_t high, uint32_t bytes);
    int (*live)(void);                          /* the live view is there */
    void (*histogram_show)(uint32_t on);        /* Canon's own histogram, only in Canon's task */
    int (*in_canons_task)(void (*function)(int, void *));   /* once, soon. Canon's answer: cine_timer_is_refused() */
    /* The ranges of brightness of a display. Not 0: refused, because the display is off or a number is too high */
    uint32_t (*level_unit)(uint32_t display, uint32_t on, uint32_t zero);
    uint32_t (*range)(uint32_t display, uint32_t range, uint32_t mode, uint32_t direction, uint32_t c, uint32_t width, uint32_t from, uint32_t to);
    uint32_t (*range_on)(uint32_t display, uint32_t range, uint32_t on);
    uint32_t (*range_colour)(uint32_t display, uint32_t range, uint32_t y, uint32_t cb, uint32_t cr);
};
extern const struct cine_canon cine_canon;
uint32_t *cine_picture_lines_copy(uint32_t low, uint32_t high, uint32_t bytes);    /* cine_picture_lines_driver.c, for .still_line of this table */
uint32_t cine_core_number(void);     /* cine_core.c, for .core of this table */

/* ---- for the menu ---- */

/* level: CINE_WANT_OFF ... From any task. The unit opens with the next live view; when Magic Lantern's menu is open that is the one after
 * the menu, otherwise the live view is stopped once for a moment. no_histogram: Canon's own histogram goes while a diagram is there */
void cine_waveform_want(uint32_t level, uint32_t choice, uint32_t no_histogram);
uint32_t cine_waveform_start(void);    /* once: the task that does it all. 0: there is none */
uint32_t cine_waveform_stack_left(void);   /* bytes of its stack that it has never used */
void cine_page_tick(void);  /* cine_page.c, at each tick of the task */
void cine_page_menu_add(void);   /* and once, at the start of the module */
/* What stands in the way: enum cine_why */
uint32_t cine_waveform_status(void);

/* False color and markers. Each has one change in Canon's program, made when it is switched on for the first time; that needs a moment
 * without live view too. The settings have to stay where they are */
struct cine_marker_settings;
void cine_false_color_want(uint32_t show, uint32_t levels);
void cine_markers_want(const struct cine_marker_settings *settings);
uint32_t cine_false_color_status(void);
uint32_t cine_markers_status(void);

/* ---- cine_memory.c: does Canon write into the memory of the maps on this camera? Only reads ---- */

#define CINE_MEMORY_BLOCKS 96
#define CINE_MEMORY_ASKS 3        /* Canon's menu for Wi-Fi, playback, a clip */
enum { CINE_MEMORY_UNKNOWN, CINE_MEMORY_NO_CHANGE, CINE_MEMORY_USED };    /* the last two count until the camera is switched off */
struct cine_memory
{
    int state;
    uint32_t looks, holds, changed;     /* whole looks; blocks that held something at the first one; blocks that Canon has written since */
    uint32_t used[CINE_MEMORY_BLOCKS / 32];
};
extern struct cine_memory cine_memory;
extern int cine_unchanged_build;  /* a setting, so that it is kept: cine_page.c */
struct cine_memory_host
{
    void (*say)(const char *text);              /* what the user shall do, over the live picture */
    void (*note)(const char *fmt, ...);         /* a line of the log */
    void (*help)(int ask);                      /* 0, or it does what is asked for in place of the user */
    int (*ended)(void);                         /* 0, or 1: give up */
    int (*sure)(int ask);                       /* 0, or asked after each visit. 0 back: what was asked for was not done there */
};
/* How long the camera did one thing that was asked for. All in ms, looked and looks in blocks */
struct cine_visit
{
    int last;               /* the clock at the step before */
    int there, seen;        /* it does it now, since when */
    int longest;            /* seen, the most of all tries */
    int done, back;         /* long enough with a look at every block, and how long the live view is free since then */
    uint32_t looked;        /* blocks, since it does it */
};
/* now: the clock. there: it does it now. free_view: the live view is free. ms, looks: what is long enough */
void cine_memory_visit_advance(struct cine_visit *visit, int now, int there, int free_view, int ms, uint32_t looks);
/* Only while the unit is closed. 0: no change was seen, otherwise the reason. That is no proof that the memory belongs to nobody */
const char *cine_memory_watch_changes(const struct cine_memory_host *host);
const char *cine_testkit_why_log_waits(void);     /* why the log of a test is not on the card yet */
/* Does something speak against writing a map? CINE_FINE, or what it is. And in words, for the row Memory Check and the log */
#ifdef CONFIG_CINE_MEMORY_CHECK
uint32_t cine_memory_why_not(void);
const char *cine_memory_state_text(void);
#elif defined CINE_MEMORY_PROVEN
/* The same two questions in a build without Memory Check. Only for a camera on which the unit has run already: nothing speaks against writing a
 * map. */
static inline uint32_t cine_memory_why_not(void) { return CINE_FINE; }

/* And what the row and the log say about it. */
static inline const char *cine_memory_state_text(void) { return "not needed"; }
#else
#error CONFIG_CINE_MEMORY_CHECK=n is only for a camera whose file says CINE_MEMORY_PROVEN. On this one nobody has seen yet that Canon leaves the memory of the diagrams alone
#endif
/* A number for this build and this firmware, never 0: what was seen good counts only for them */
int cine_build_signature(void);

/* ---- the sum over a part of Canon's program, of the memory, or of names: cine_crc.c. It begins with 0xFFFFFFFF ---- */

uint32_t cine_crc32_word_add(uint32_t crc, uint32_t word);
uint32_t cine_crc32_byte_add(uint32_t crc, uint32_t byte);

#endif /* _cine_waveform_h_ */
