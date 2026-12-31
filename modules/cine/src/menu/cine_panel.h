#ifndef _cine_panel_h_
#define _cine_panel_h_
#include <stdint.h>
#include "cine_dialog.h"
#include "cine_menu.h"
/* The settings as a panel over the live picture while a clip is recorded. Canon opens no menu then, so the button Menu of the quick row
 * (cine_quick.h) shows the pages of Canon's menu in this way; without a clip it opens Canon's menu as always.
 *
 * The panel has no list of its own: it shows cine_pages[] (cine_menu_rows.c) with the same names, values and reasons, so a new row of the menu is
 * in the panel too. Only a gray row can look different: the panel still shows the value that is set, the menu shows "---" for a number and for a
 * long list. The line of Select Line is "---" in both. Behind the rows of the first page stands Extended Settings, which is a tab in the menu.
 *
 *   a list of up to three values   a tap or SET takes the next value
 *   a longer list                  opens as lines, with a mark at the value in use; a tap or SET takes one and goes back
 *   a page                         opens; Back goes to the page before
 *   a gray row                     shows for two seconds why it has no effect now, in its own place
 *   Select Line                    closes the panel and opens the row of the quick row that moves the line
 *   Reset Position                 puts the diagrams back; the row is there only while one was moved
 *   any other row                  needs a page of Canon's menu, so the panel says that this is set before the clip: a typed number, and the
 *                                  user markers, whose page stands for all three of them
 *
 *   cine_panel.c        what it shows now, its side, its place for the finger, and the changes
 *   cine_panel_go.c     what a key or a finger does: the way through the pages. It changes no setting, it says what is to be done
 *   cine_panel_lines.c  which line stands where, and its words
 *
 * The quick row has the dialog, and the panel is one more picture of it. So all ways out are those of the row: the panel closes with its X, with the
 * button of the row, by itself after 8 seconds without an input, and half a second after the live picture went away. On the rear screen only fingers
 * on the panel are ours, and all keys stay with Canon. */

/* Places in 720 x 480 steps on the rear screen, 720 x 540 in the viewfinder. The panel is a head and up to CINE_PANEL_LINES lines, each of them
 * CINE_PANEL_PITCH high. It stands between Canon's touch fields and above the sound level on the rear screen, between Canon's columns of signs in
 * the viewfinder. */
#define CINE_PANEL_LINES 5u
#define CINE_PANEL_WIDTH 344u
#define CINE_PANEL_PITCH 40u
#define CINE_PANEL_LEFT 4u    /* rear screen: at the left, at the right, and its upper edge. Multiples of 4 for the finger (cine_quick_touch.c) */
#define CINE_PANEL_RIGHT 248u
#define CINE_PANEL_TOP 72u
#define CINE_PANEL_FINDER_LEFT 46u
#define CINE_PANEL_FINDER_RIGHT 332u
#define CINE_PANEL_FINDER_TOP 92u

/* ---- the lines (cine_panel_lines.c) ---- */
/* Ground, five buttons with their labels in the head, five rows with two texts each. One row can show a reason instead */
#define CINE_PANEL_ITEMS 26u
#define CINE_PANEL_RESOURCE_BYTES 2548u
#define CINE_PANEL_REASON_LETTERS 40u /* the most in the first line of a reason, */
#define CINE_PANEL_REASON_MOST 64u    /* and in both */
#define CINE_PANEL_HEAD 31u           /* of "focus": Back, or on the first page the X */
union cine_panel_view { /* all that the picture of the panel depends on, but for the values of the settings, the display and the line of Select Line */
    uint32_t word;             /* the second word of the view of the quick row */
    struct {
        uint32_t page : 6;     /* CINE_PAGE_... */
        uint32_t list : 4;     /* 1 + the row whose values are the lines, 0: the lines are the rows of the page */
        uint32_t first : 5;    /* the first line that is shown */
        uint32_t focus : 5;    /* the line that SET takes, or CINE_PANEL_HEAD */
        uint32_t note : 4;     /* 1 + the row that shows why it is gray, 0: none */
        uint32_t right : 1;    /* it stands at the right */
        uint32_t solid : 1;    /* a diagram can lie under it, so nothing shines through. In the viewfinder always */
        uint32_t unused : 5;
        uint32_t panel : 1;    /* always 1: no other view of the quick row has this bit */
    };
};
#define CINE_PANEL_WORD 0x80000000u  /* "panel" */
#define CINE_PANEL_MARKS 0x00FF8000u /* "focus" and "note": they change no place of a line */
_Static_assert(sizeof(union cine_panel_view) == 4u, "one word, so Canon's task never sees half a step");

const struct cine_row *cine_video_panel_row(uint32_t page, uint32_t n); /* 0: there is none */
uint32_t cine_video_panel_setting(const struct cine_row *row);          /* the setting whose values it lists, or CINE_NOTHING */
uint32_t cine_video_panel_count(union cine_panel_view v);               /* of the lines, as they are now: values that can be chosen, or rows */
const char *cine_video_panel_reason(const struct cine_row *row);        /* why it has no effect now, or 0 */
/* What lies at this point, counted from the upper left corner of the panel */
enum { CINE_PANEL_NOTHING, CINE_PANEL_BACK, CINE_PANEL_UP, CINE_PANEL_DOWN, CINE_PANEL_CLOSE, CINE_PANEL_LINE /* + n: the n-th line that is shown */ };
uint32_t cine_video_panel_hit_test(union cine_panel_view v, uint32_t x, uint32_t y);
uint32_t cine_video_panel_height(union cine_panel_view v); /* with the head */
/* The items for cine_live_dialog_write(). "words" is room for words that stand nowhere else; it has to stay until the dialog is written */
struct cine_panel_words { char upper[CINE_PANEL_REASON_LETTERS + 1u], number[8]; };
uint32_t cine_video_panel_items_make(union cine_panel_view v, uint32_t finder, uint32_t line, struct cine_panel_words *words, struct live_dialog_item *out);

/* ---- the way through the pages (cine_panel_go.c) ---- */
#define CINE_PANEL_DEPTH 4u /* pages one behind the other */
struct cine_panel_way {
    union cine_panel_view now;
    uint32_t depth;
    struct { uint8_t page, focus; } before[CINE_PANEL_DEPTH];
    uint32_t setting, value; /* for CINE_PANEL_CHOOSES */
};
enum cine_panel_does {
    CINE_PANEL_GOES_ON,    /* nothing to do but to draw it anew */
    CINE_PANEL_CHOOSES,    /* "setting" gets "value" */
    CINE_PANEL_RESETS,     /* both diagrams go back to their side */
    CINE_PANEL_OPENS_LINE, /* the panel closes, and the row for the line of Select Line opens */
    CINE_PANEL_CLOSES
};
uint32_t cine_video_panel_focus_press(struct cine_panel_way *way);            /* SET: what has the focus */
uint32_t cine_video_panel_place_tap(struct cine_panel_way *way, uint32_t at); /* a finger: "at" from cine_video_panel_hit_test() */
void cine_video_panel_focus_move(struct cine_panel_way *way, uint32_t down);  /* the focus: over the lines and the head, and round */
void cine_video_panel_focus_fit(struct cine_panel_way *way);                  /* the lines can have become fewer: focus and first line are there again */

/* ---- the panel as a row of the quick row (cine_panel.c). "display": 0 rear screen, 1 viewfinder ---- */
struct cine_panel_state {
    struct cine_panel_way way;     /* worker */
    uint32_t ticks;                /* worker: since the note came */
    volatile uint32_t word;        /* worker: what is wanted now, a cine_panel_view */
    struct cine_panel_words words; /* Canon's GUI task */
};
extern struct cine_panel_state cine_panel_state;
void cine_video_panel_open(uint32_t display);             /* worker, before the row opens */
void cine_video_panel_tick(uint32_t display);             /* worker, every tick while it is open, after all choices */
/* Worker: QUICK_KEY_LEFT goes up, QUICK_KEY_RIGHT down, or QUICK_KEY_SET; and a tap there, in 720 x 480 steps. Both make the change. What is left to
 * the quick row: CINE_PANEL_OPENS_LINE and CINE_PANEL_CLOSES */
uint32_t cine_video_panel_key_press(uint32_t key);
uint32_t cine_video_panel_finger_take(uint32_t x, uint32_t y);
uint32_t cine_video_panel_box(uint32_t word);             /* where a finger is its, as a QUICK_BOX */
/* Canon's GUI task. view: display, word, number of the line */
uint32_t cine_video_panel_draw(const uint32_t view[LIVE_VIEW_WORDS], struct live_dialog_item *out);
#endif
