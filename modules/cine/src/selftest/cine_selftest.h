#ifndef _cine_selftest_h_
#define _cine_selftest_h_

/* Runs in the camera: the two self-tests on the page Debug. "Cine self-test" takes two minutes for the most important tools, "Cine self-test, long" tests all
 * that needs no finger. Both run by themselves. cine_selftest_run.c has the run, cine_selftest.c the rows for both and those of the short one, cine_selftest_clip.c the clips, and
 * cine_selftest_long.c the rows of the long one.
 *
 * A row says "bad" only with two proofs: the tool was asked for, nothing was in its way, and it did not do its work. When Canon takes no button, a card
 * is too slow, or somebody looks into the viewfinder, the row is "not checked" and says why. That does not make the result bad. */

#include <stdint.h>

struct cine_selftest_row { const char *name; void (*run)(int with); int with, seconds; };
extern const struct cine_selftest_row cine_selftest_long_rows[];
extern const int cine_selftest_long_count;

/* ---- the run ---- */

/* All rows, the log in this file, and the result until a button is pressed. about: what it does, for the first five seconds */
void cine_selftest_run(const char *name, const char *file, const char *about, const struct cine_selftest_row *rows, int count);
int cine_selftest_minutes(const struct cine_selftest_row *rows, int count);

/* The row that runs */
enum { CINE_ROW_GOOD, CINE_ROW_NOT_CHECKED, CINE_ROW_BAD };
extern struct cine_selftest
{
    int verdict;
    char why[96];
    const char *ended;          /* the whole test ends: the reason */
    int display, moved_at;      /* the display that belongs to it, and when the test itself has changed that */
    int disturbed;              /* somebody else has changed it */
    int asked;                  /* the user was asked for a button: not a second time */
    int until;                  /* cine_selftest_tools_watch() ends then, 0: no such time */
    uint32_t maps, pictures;    /* of the last watch: new maps of the unit, live pictures, while it was there */
} cine_selftest;

/* The first of them counts, and "bad" before "not checked". Both answer 0 */
int cine_selftest_bad(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
int cine_selftest_not_checked(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

int cine_selftest_tick(const char *text);                               /* a moment. 0: the test ends */
int cine_selftest_ms_since(int from);                                      /* ms */
/* What ends the whole test, 0: nothing. still: the live view shows no new picture */
const char *cine_selftest_end_reason(int user_key, uint32_t error, uint32_t heat, int still);
/* After a try of a row: the next row, or the same once more? proven_before: an earlier try was bad, and nothing was in its way */
enum { CINE_ONCE_MORE, CINE_NEXT_ROW, CINE_NEXT_ROW_PROVEN /* bad twice */, CINE_NEXT_ROW_UNDECIDED /* never a clear answer */ };
int cine_selftest_next_decide(const struct cine_selftest *t, int seconds, int tries, int proven_before);
/* What the run asks of cine_selftest.c: everything off after a row that was not good and at the end, Canon's pages of displays as before (0: no), and a sum over
 * all settings, the same before and after */
void cine_selftest_all_restore(void);
int cine_selftest_all_pages_restore(void);
uint32_t cine_selftest_settings_sum(void);
void cine_selftest_pause(int ms, const char *text);
int cine_selftest_wait_until(int (*good)(void), int ms, const char *text);    /* 0: not in this time, or the test ends */

/* ---- for the rows ---- */

/* Is it something outside of our tools that keeps them away? Then there is no proof against them. 0: nothing */
const char *cine_selftest_outside_reason(uint32_t why);

/* Presses a button until good(). When it does nothing the user is asked for this one button. 0: not checked */
int cine_selftest_button_press(int key, const char *name, int (*good)(void), int ms);

/* What has to be on the screen from now on. choice 0: no diagram; markers: 0 none, otherwise one of three sets */
void cine_selftest_tools_choose(uint32_t choice, int colors, int markers);
/* Is it there, all of it, for so long, with a new map for nearly every live picture? 0: no, and the row knows why */
int cine_selftest_tools_watch(int ms, const char *text);
int cine_selftest_all_is_there(void);          /* just now, and it is exactly what was asked for */
/* The live view alone, then a small waveform. 0: not there */
int cine_selftest_row_begin(void);

int cine_selftest_live_view_is_free(void);           /* the live picture of a movie, and nothing over it */
int cine_selftest_no_stop_is_pending(void);        /* no stop of the live view is under way */
int cine_selftest_is_playback(void);
int cine_selftest_is_canon_menu(void);
int cine_selftest_diagram_is_gone(void);         /* no diagram, and the unit counts nothing */
int cine_selftest_live_view_reopen(void);     /* the live view stops for a moment and comes back. 0: not checked, or bad */
/* Before the test presses INFO, in the live view or in playback: which of Canon's pages the user has there. They come back at the latest at the end of the
 * test, and when that does not work the result is not good */
void cine_selftest_page_keep(void);
int cine_selftest_page_restore(void);     /* 1: all of them */
int cine_selftest_colors_are_gone(void);
int cine_selftest_markers_are_gone(void);

/* The settings of the page Cine that a row changes: kept once, put back at the end of the row at the latest */
void cine_selftest_settings_keep(void);
void cine_selftest_settings_restore(void);

/* In a clip the live view cannot be stopped, so all that it needs is prepared before: from here on, until 0 or the next cine_selftest_row_begin() */
void cine_selftest_unit_keep_open(int on);
/* A clip of the test. begins: 0, not checked. ends: 1 when it is on the card */
int cine_selftest_clip_start(void);
int cine_selftest_clip_is_recording(void);
int cine_selftest_clip_end_check(void);      /* 1: Canon has ended it, and the row is "not checked" for that */
int cine_selftest_clip_stop(void);
int cine_selftest_clip_ms(void);        /* since it began */
int cine_selftest_clip_clock(int ms);   /* what the clock shows when it is so old */
extern int cine_selftest_rec_at;        /* the last REC that can still begin a clip: ours, or the one that the user was asked for */
int cine_selftest_free_space_mb(void);           /* on the card for clips, in MB */
extern int cine_selftest_mb_per_minute; /* what the last clip has needed there */
void cine_selftest_clip_hint_set(const char *text);     /* small, below the picture, 0: none */
int cine_selftest_has_clip_hint(void);

/* rows for both */
void cine_selftest_row_conditions(int unused);
void cine_selftest_row_open_close(int unused);
void cine_selftest_row_diagrams(int set);
void cine_selftest_row_drawn(int both);
void cine_selftest_row_colors(int levels);
void cine_selftest_row_markers(int sets);
void cine_selftest_row_stops(int times);
void cine_selftest_row_clip(int how);
enum { CINE_CLIP_SECONDS = 0xFF, CINE_CLIP_LATE = 0x100 /* switched on when it runs */, CINE_CLIP_CHANGES = 0x200 /* other diagrams in it */ };

#define CINE_SELFTEST_LINE (CINE_CHOICE_MAKE(CINE_LINE, CINE_SIZE_NORMAL, 0, 0) | CINE_SCALE)

#endif /* _cine_selftest_h_ */
