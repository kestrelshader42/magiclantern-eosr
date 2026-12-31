#ifndef _cine_quick_h_
#define _cine_quick_h_
#include <stdint.h>
#include "cine_dialog.h"
#include "cine_menu_canon_api.h"
#include "cine_menu_settings.h"
#include "cine_parts.h"
#include "cine_pointer.h"
/* The quick row: the most used settings of the diagrams as a row of buttons over the live picture, in standby and while recording, without
 * the menu. Movie mode only, and not on the empty INFO page, which belongs to Magic Lantern's own displays.
 *
 *   rear screen   a button with a small histogram in the lowest line. A tap on it opens the row, a tap on a button chooses, an X in its place
 *                 closes. The row has a second line above the first when it is full. "Quick Bar: Off" takes the button away
 *   viewfinder    the depth-of-field button, or another one if so chosen in the menu, held for one second, opens and closes the row;
 *                 the dials or the joystick go from button to button, SET chooses. The row closes by itself after 8 seconds without an
 *                 input. The button opens the row on the rear screen too. The row "Button Switches" of the menu gives it something else to
 *                 do: the diagram, false color or the markers off, and on again as they were; the last two also over the live view for photos
 *
 * The first row: Off, Wave, Vector, Histogram, CIE, Marks (the framing lines), Place, the side, the size, Menu. Wave and Vector, pressed
 * again, open a row of their own, with the types and the gain. There Select Line, pressed again, opens one more: Up and Down move the line by
 * 10 or by 1, and go on by themselves while they are held; the button between them shows its number and puts it in the middle. Place says
 * Locked, and after a press Free: then a finger on the diagram moves it, on the rear screen; a tap on it changes its size, when the menu says so. It is
 * locked again when the row closes. In the viewfinder dials and joystick move it then: the main dial to the sides, the others up and down, and SET or MENU
 * locks it. Each display has a place of its own. Histogram and CIE stand in the viewfinder in the row of Vector. Fullscreen has one place, so there is no side and no
 * lock. Each button changes a setting of the menu (cine_menu_settings.h), so menu and row always agree and the choice stays after power off.
 *
 *   cine_quick_row.c      when the row is there, and what a button does; worker, and Canon's GUI task for the dialog
 *   cine_quick_items.c    which buttons, where, and their words
 *   cine_quick_line.c     the buttons that move the line of Select Line
 *   cine_quick_touch.c    which finger is ours: asked by cine.c for each event before Canon gets it
 *   cine_quick_keys.c     the depth-of-field button, and dials, joystick and SET for the viewfinder
 *   cine_quick_hold.c     another key in place of the depth-of-field button
 *   cine_quick_hint.c     the hint in the viewfinder which button opens the row
 *   cine_quick_drag.c     the diagram follows a finger, or the dials
 *   cine_quick_tap.c      a tap on the diagram changes its size, when the menu says so
 *   cine_quick_menu.c     the button Menu: Canon's menu, and Magic Lantern's page in it
 *   cine_panel*.c         the same button while a clip is recorded: the pages as a panel in place of the row (cine_panel.h)
 *
 * Nothing of Canon's is changed for it. A finger that goes down on a field of ours never reaches Canon, every other one does. The same for the
 * key that was chosen in place of the depth-of-field button, while it is held; a short press of it reaches Canon when it is let go.
 * The task of the waveform is called the worker here; it ticks every 20 ms. */

/* ---- the buttons (cine_quick_items.c) ---- */
enum { QUICK_CLOSED, QUICK_FIRST, QUICK_WAVEFORM, QUICK_VECTOR, QUICK_LINE_NUMBER, /* the rows. The last one belongs to Select Line */
       QUICK_PANEL }; /* and in their place the panel with the pages of the menu (cine_panel.h) */
enum quick_button {
    QUICK_NONE, /* this place is empty now */
    QUICK_OFF, QUICK_WAVE, QUICK_VECT, QUICK_MARKS, QUICK_LOCK, QUICK_SIDE, QUICK_SIZE,
    QUICK_BACK, QUICK_LINE, QUICK_LINE_SPOT, QUICK_ONE_LINE, QUICK_RGB, QUICK_YPBPR, /* the types in the order of CINE_SET_WAVEFORM_TYPE */
    QUICK_NORMAL, QUICK_SPOT, /* and of CINE_SET_VECTOR_TYPE */
    QUICK_LINES,
    QUICK_GAIN, /* of the diagram that is chosen, as QUICK_SIZE */
    QUICK_MENU,
    QUICK_HISTOGRAM,
    QUICK_CIE,
    QUICK_UP_10, QUICK_UP_1, QUICK_MIDDLE, QUICK_DOWN_1, QUICK_DOWN_10, /* of QUICK_LINE_NUMBER. Middle shows the number of the line */
};
/* All that the picture of the row depends on, in one word: the second one of its view (cine_dialog.h). The first one is the display, and the third one the number
 * of the line while the row for it is open. The panel has words of its own (cine_panel.h). */
#define LOOK_ROW 7u           /* the row, bits 0 to 2 */
#define LOOK_ON 0x8u          /* the diagram is on, on this display */
#define LOOK_VECTOR 0x10u     /* the vectorscope is chosen */
#define LOOK_LEFT 0x20u       /* it stands at the left */
#define LOOK_SIZE_AT 6u       /* 2 bits: size of the diagram that is chosen */
#define LOOK_TYPE_AT 8u       /* 3 bits: CINE_SET_WAVEFORM_TYPE */
#define LOOK_MARKS 0x800u     /* framing lines */
#define LOOK_CLIP 0x1000u     /* recording: Canon opens no menu, so the button Menu opens the panel */
#define LOOK_FOCUS_AT 13u     /* 4 bits: 1 + the place that SET presses, 0: rear screen */
#define LOOK_FREE 0x20000u    /* a finger moves the diagram, or the dials */
#define LOOK_FULL 0x40000u    /* the diagram has the size Fullscreen, and so one place */
#define LOOK_SOLID 0x80000u   /* the diagram can lie under the row: the buttons have a ground through which it is not seen */
#define LOOK_LINES 0x100000u  /* circle, cross, boxes and skin line of the vectorscope */
#define LOOK_SPOT 0x200000u   /* its spot */
#define LOOK_GAIN_AT 22u      /* 2 bits: gain of the diagram that is chosen */
#define LOOK_HISTOGRAM 0x40000000u /* the histogram is chosen, which has the place of the waveform, */
#define LOOK_CIE 0x20000000u       /* or the CIE diagram, with LOOK_VECTOR: it has the place of the vectorscope */
#define LOOK_COUNTED (LOOK_HISTOGRAM | LOOK_CIE)
/* 1: the button of the waveform or of the vectorscope stands for what is chosen. On the rear screen the other diagrams have buttons beside these two; the
 * one line of the viewfinder has no room for them, so there they stand in the row of the vectorscope. LOOK_VECTOR_ROW tells which of the two buttons. */
#define LOOK_OF_BUTTON(look) (!((look) & LOOK_COUNTED) || ((look) & 15u << LOOK_FOCUS_AT))
#define LOOK_VECTOR_ROW (LOOK_VECTOR | LOOK_COUNTED)
#define QUICK_PLACES 10u /* the most of a row */
#define QUICK_HISTOGRAM_PLACE 4u /* in the vectorscope's row of the viewfinder */
#define QUICK_CIE_PLACE (QUICK_HISTOGRAM_PLACE + 1u)
#define QUICK_LINE_PLACES 7u  /* and of one line of it; the others stand above, at the right */
#define QUICK_FINDER_PLACES 8u /* the viewfinder has one line */
/* Places in 720 x 480 steps, those for the finger multiples of 4 (cine_quick_touch.c). The symbol stands between Canon's touch fields for exposure compensation, up to 486, and
 * ISO, from 563 on; the row between those of the AF method, up to 103, and the magnifier, from 632 on, and above the exposure. */
#define QUICK_SYMBOL_LEFT 488u
#define QUICK_SYMBOL_TOP 420u
#define QUICK_SYMBOL_HEIGHT 56u
#define QUICK_WIDTH 72u       /* of a button with the gap behind it, and of the symbol */
#define QUICK_HEIGHT 52u
#define QUICK_RIGHT 608u      /* end of the row on the rear screen */
#define QUICK_TOP 368u
#define QUICK_UPPER_TOP 316u  /* of the second line */
uint32_t cine_quick_row_places_count(uint32_t look);                /* how many places the row in "look" has, empty ones too */
uint32_t cine_quick_row_button_at(uint32_t look, uint32_t place); /* enum quick_button */
uint32_t cine_quick_row_items_make(uint32_t display, uint32_t look, uint32_t line, struct live_dialog_item *out); /* returns how many, QUICK_ITEMS at most */
/* Three grounds, the symbol and its picture, and for each place a button and two words. The viewfinder has no symbol, but a bar under two buttons at most */
#define QUICK_ITEMS (5u + 3u * QUICK_PLACES)
#define QUICK_RESOURCE_BYTES (LIVE_DIALOG_HEAD_BYTES + 3u * LIVE_FIELD_BYTES + LIVE_BUTTON_BYTES + LIVE_PICTURE_BYTES + \
                              QUICK_PLACES * (LIVE_BUTTON_BYTES + 2u * LIVE_WORD_BYTES))

/* ---- the finger (cine_quick_touch.c) ---- */
enum { QUICK_AT_SYMBOL, QUICK_AT_ROW, QUICK_AT_UPPER, QUICK_AT_PANEL, QUICK_AT_DIAGRAM, QUICK_AREAS }; /* the first one that has the finger gets it */
#define QUICK_BOX(x, y, w, h) ((x) / 4u | (y) / 4u << 8 | (w) / 4u << 16 | (h) / 4u << 24) /* one word, so the hook never sees half of it */
struct quick_touch_state {
    volatile uint32_t box[QUICK_AREAS]; /* worker: where a finger is ours, 0: nowhere */
    volatile uint32_t ticks;            /* worker */
    uint32_t seen;                      /* worker: the last tap it has carried out */
    /* the hook, on the task that hands out Canon's events */
    volatile uint32_t contact;          /* the last contact, ours or Canon's: area + 1 (3 bits), number (10), y (9), x (10) where it began */
    volatile uint32_t point;            /* and where our finger is now: QUICK_FINGER_DOWN, the same number, y, x. Written before "contact" */
    volatile uint32_t tapped;           /* the last contact of ours that was a tap */
    volatile uint32_t menu;             /* 1: Magic Lantern's menu is on the screen. What is down stays whose it was, nothing new is ours */
    uint32_t phase, ours, finger, began, began_in, no_tap;
    uint32_t down;    /* one bit for each finger that is down, as far as is known */
    uint32_t doubted; /* those of them that have not moved since another one went up: their own release may be lost */
};
extern struct quick_touch_state cine_quick_touch_state;
#define QUICK_CONTACT_AREA(contact) (((contact) >> 29) - 1u)
#define QUICK_CONTACT_NUMBER(contact) ((contact) >> 19 & 1023u)
#define QUICK_CONTACT_X(contact) ((contact) & 1023u)
#define QUICK_CONTACT_Y(contact) ((contact) >> 10 & 511u)
#define QUICK_FINGER_DOWN 0x80000000u
uint32_t cine_quick_touch_claim(const volatile uint32_t *slot); /* hook, for each event {class, code, two arguments}: 1, Canon must not get it */
uint32_t cine_quick_event_claim(const volatile uint32_t *slot, uint32_t menu); /* the same. menu: 1, Magic Lantern's menu is on the screen */
uint32_t cine_quick_touch_tick(void);                           /* worker, once in each tick: the contact that was a tap, or 0 */

/* ---- the diagram follows a finger, or the dials (cine_quick_drag.c) ---- */
struct quick_drag_state { /* worker */
    uint32_t contact;       /* the last one that was looked at */
    uint32_t held;          /* 1: it began on the diagram while that was free, and the finger is still down */
    uint32_t vector, moved; /* which diagram; 1: the finger has gone so far that it is no tap */
    uint32_t pause;         /* ticks until the next place */
    int32_t x, y;           /* the middle of the diagram when the finger came down */
};
extern struct quick_drag_state cine_quick_drag_state;
uint32_t cine_quick_drag_diagram_box(void);    /* where the diagram is on the rear screen, as a QUICK_BOX, 0: there is none */
uint32_t cine_quick_drag_box(void);        /* the same, but 0 for one that cannot be moved */
uint32_t cine_quick_drag_has_moved(uint32_t contact); /* 1: this contact has moved the diagram, or is not the last one: no tap */
void cine_quick_drag_tick(uint32_t free);  /* worker, every tick. free: the button Place says Free */
void cine_quick_drag_move_by_key(uint32_t key);      /* worker: enum quick_key, LEFT to DOWN: one step of the diagram in the viewfinder */

/* ---- a tap on the diagram (cine_quick_tap.c) ---- */
struct quick_tap_state { /* worker */
    uint32_t box;  /* where a tap is ours */
    uint32_t away; /* ticks without a diagram */
};
extern struct quick_tap_state cine_quick_tap_state;
/* worker, every tick, for box[QUICK_AT_DIAGRAM]. rear: 1, the live picture is on the rear screen and nothing over it */
uint32_t cine_quick_tap_box_update(uint32_t rear);
void cine_quick_tap_resize(uint32_t contact);      /* worker: this contact was a tap on it. Normal, 2x and, if so chosen, Fullscreen, one after the other */

/* ---- the line of Select Line (cine_quick_line.c) ---- */
struct quick_line_state { /* worker */
    uint32_t place, by; /* the button that is held down, and by which contact or key */
    uint32_t ticks;     /* since it went down, or until it goes on */
    uint32_t again;     /* the contact or key that has gone on by itself: its release presses nothing more */
};
extern struct quick_line_state cine_quick_line_state;
#define QUICK_BY_KEY 1u                                 /* SET. No contact of a finger is 1 */
void cine_quick_line_press(uint32_t button);
uint32_t cine_quick_line_hold_count(uint32_t place, uint32_t by);  /* once in each tick. place: 1 + the one that is held down, or 0. 1: it is to go on now */
void cine_quick_line_repeat(uint32_t button);                 /* then this: one step more */
uint32_t cine_quick_line_hold_end(uint32_t by);              /* at the release. 1: it has gone on by itself, so the release is no press */

/* ---- the keys (cine_quick_keys.c) ---- */
/* PART: a press that is not over yet */
enum quick_key { QUICK_KEY_NONE, QUICK_KEY_PART, QUICK_KEY_LEFT, QUICK_KEY_RIGHT, QUICK_KEY_UP, QUICK_KEY_DOWN, QUICK_KEY_SET, QUICK_KEY_MENU };
/* a row of buttons; a list of lines, where up and down are the steps; a diagram, where all four count */
enum quick_keys_for { QUICK_KEYS_ROW, QUICK_KEYS_LIST, QUICK_KEYS_MOVE };
#define QUICK_LIST 8u
struct quick_key_list { /* one task puts in, the worker takes out */
    volatile uint32_t events[QUICK_LIST];
    volatile uint32_t put, got; /* so far */
};
struct quick_keys_state {
    struct quick_key_list keys, dials; /* SET and joystick, from the hook; dials, from Canon's task for dialogs */
    /* hook: who has the push of the joystick and the press of SET and of MENU that is not let go yet, enum in cine_quick_keys.c */
    uint32_t owner[3];
    uint32_t emptied;                  /* hook: how often Canon had emptied its list of events when the push of the joystick began */
    uint32_t push, set_down;           /* worker: how far the push is, enum in cine_quick_keys.c; 1: SET is down since the row is open */
    uint32_t waited;                   /* worker: it has seen the release at the head of the list, and acts on it at the next tick */
    uint32_t button_free, button_down; /* worker, depth-of-field button: it was seen released; ticks since the press */
};
extern struct quick_keys_state cine_quick_keys_state;
uint32_t cine_quick_keys_event_claim(const volatile uint32_t *slot); /* hook, for each event of class 0 that is no touch: 1, it is a key of the row */
uint32_t cine_quick_keys_dial_claim(uint32_t event);              /* Canon's task for dialogs, for an event of the row's dialog: 1, a dial, and it is ours */
uint32_t cine_quick_row_needs_keys(void);                   /* both of them ask: the row is open in the viewfinder, and nothing of Canon's is over it */
uint32_t cine_quick_row_can_move_diagram(void);                        /* 1: they move the diagram now, and MENU ends that */
void cine_quick_keys_clear(void);                           /* worker: the row opens, and nothing of before counts */
uint32_t cine_quick_keys_set_is_down(void);                    /* worker: 1, SET is held */
uint32_t cine_quick_keys_next_take(uint32_t what_for);           /* worker, in each tick until NONE: enum quick_key. what_for: enum quick_keys_for */
uint32_t cine_quick_keys_long_press_check(void);                      /* worker, once in each tick: 1 when the button has been held for a second */

/* ---- another key in place of the depth-of-field button (cine_quick_hold.c) ---- */
#define QUICK_CODE_SET 10u /* pressed; the next number: let go. Canon's numbers of the events of class 0, all even. Canon never repeats these */
#define QUICK_CODE_MENU 12u
#define QUICK_CODE_MAGNIFY 28u
enum { QUICK_HOLD_SET, QUICK_HOLD_MAGNIFY, QUICK_HOLD_KEYS };
struct quick_hold_state {
    volatile uint32_t code;  /* worker: the press that is ours now, 0: none */
    volatile uint32_t press; /* hook: number of our last press, and a bit while nobody has decided whether it is long or short. Whoever does clears it */
    volatile uint32_t key, began, recording; /* hook: its key, its tick, and CINE_CLIP at that time */
    uint32_t owner[QUICK_HOLD_KEYS]; /* hook: who has the press of each key that is not let go yet, enum in cine_quick_hold.c */
};
extern struct quick_hold_state cine_quick_hold_state;
uint32_t cine_quick_hold_event_claim(const volatile uint32_t *slot); /* hook, for each event of class 0 that is no touch: 1, Canon must not get it now */
uint32_t cine_quick_hold_tick(uint32_t code); /* worker, once in each tick: 1 when that key has been held for a second. code: 0, no key is ours now */

/* ---- the hint in the viewfinder (cine_quick_hint.c) ---- */
#define QUICK_HINT 0x10000000u /* in the second word of the view: the dialog is the hint, and the lowest bits are the button. No row has this bit */
struct quick_hint_state { /* worker */
    uint32_t ticks, looks; /* since the eye is there and nothing else is; how often it was shown */
    volatile uint32_t on;  /* 1: show it now */
};
extern struct quick_hint_state cine_quick_hint_state;
void cine_quick_hint_tick(uint32_t calm); /* every tick. calm: the live picture is in the viewfinder, the row is closed, and no clip is recorded */
/* Canon's GUI task; button: value of CINE_SET_QUICK_BUTTON. Returns how many */
uint32_t cine_quick_hint_items_make(uint32_t button, struct live_dialog_item *out);

/* ---- the button Menu (cine_quick_menu.c) ---- */
struct quick_menu_state {
    struct live_dialog request; /* only its request to Canon's GUI task is used, no dialog */
    uint32_t ticks;             /* worker: since the press, 0: nothing to do */
    uint32_t steady, asked;     /* worker: ticks for which Canon's menu stands; the request was made */
    volatile uint32_t wanted;   /* worker: the page may still open */
};
extern struct quick_menu_state cine_quick_menu_state;
#ifdef CONFIG_CINE_MENU
void cine_quick_menu_open(void);
void cine_quick_menu_tick(void);
uint32_t cine_quick_menu_is_busy(void); /* 1: a key is still held for Canon, or its GUI task has not answered: the steps have to go on */
#else /* the button is there only in a clip, where it opens the panel */

/* Without the Canon-style menu there is none to open. */
static inline void cine_quick_menu_open(void) {}

/* Without the Canon-style menu there is nothing to do. */
static inline void cine_quick_menu_tick(void) {}

/* Without the Canon-style menu nothing is ever on its way. */
static inline uint32_t cine_quick_menu_is_busy(void) { return 0u; }
#endif

/* ---- the row (cine_quick_row.c) ---- */
struct quick_row_state {
    struct live_dialog live;
    volatile uint32_t row;     /* worker: the row that is wanted */
    volatile uint32_t display; /* worker: where it was opened */
    volatile uint32_t focus;   /* worker, viewfinder: the place that SET presses */
    volatile uint32_t closing; /* worker: 1, it closes at the end of this tick and chooses nothing more */
    volatile uint32_t free;    /* worker: 1, a finger moves the diagram, or the dials */
    uint32_t away, idle;       /* worker: ticks without the live picture, ticks without a key */
    uint32_t made, made_look, old; /* worker: dialogs so far, where the buttons of the newest one are, and the last contact before it */
    /* worker: 1, the row was closed or away and has no new picture yet: no tap waits for it, and a finger that is down means nothing */
    uint32_t unseen;
    struct live_dialog_item items[QUICK_ITEMS]; /* Canon's GUI task */
    uint32_t resource[QUICK_RESOURCE_BYTES / 4u];
};
extern struct quick_row_state cine_quick_row_state;
void cine_quick_row_tick(void);                           /* worker, at each tick */
#endif
