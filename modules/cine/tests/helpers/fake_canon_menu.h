/* A model of Canon's menu, of its dialogs over the live picture and of its timers, for the PC tests of the Canon-style menu and of the quick
 * row. It reads the descriptions that our code writes, as Canon does, and keeps what is on the screen, so a test can look at it as a user would.
 *
 * Everything that the camera can refuse is refused here when the test says so: once, a few times or for ever, with 0 or with an odd number. What
 * would stop a camera (a dialog deleted twice, a value that a list does not have, a description with a wrong length) counts as a fault: each test
 * asks for canon.faults at its end. fake_canon_dialog.c has the dialogs, their descriptions and the timers, fake_canon_menu.c the pages. All numbers and texts in the descriptions of "Canon" are made up here; only their form is Canon's. */
#ifndef CINE_FAKE_CANON_MENU_H
#define CINE_FAKE_CANON_MENU_H

#include <stdint.h>
#include "cine_dialog.h"
#include "cine_menu_canon_api.h"

struct refusal { int times; uint32_t answer; };     /* so many calls more, -1: for ever, and what Canon answers then */

struct canon_item
{
    uint32_t kind, number, visible, grey, look;
    int x, y, w, h;
    uint32_t room, values, value;                   /* of a row with a list */
    uint32_t form;                                  /* address of its description */
};
struct canon_dialog
{
    uint32_t made;                                  /* a number that no other dialog has had */
    uint32_t address, number, items, shown, drawn, display, passes_keys;
    live_dialog_handler event;                      /* 0: it belongs to a page */
    uint32_t touch_kinds, touch_fields;
    struct canon_item item[48];
};
struct canon_page
{
    uint32_t handle, focus, list, fields, menu_field, shown, rows;
    struct canon_dialog *dialog, *title;
    cine_menu_event event;
    void (*end)(void);
    cine_menu_press press;
    uint32_t (*opens)(void), (*closes)(uint32_t reason);
    uint32_t (*frames)[4], frames_many;
};

struct canon
{
    uint32_t known;                                 /* Canon's program is the one that we know */
    uint32_t movie, photo, touch;                   /* a movie mode, or photo mode: neither while Magic Lantern's menu is open; touch is switched on in the camera */
    struct refusal make, page_dialog, title_dialog, reason, create, timer, count, room, get;
    uint32_t spare;                                 /* timers that are free */
    uint32_t other_layout;                          /* the number of a dialog stands somewhere else than we think */
    uint32_t finger;                                /* what Canon's functions say about the finger */
    uint32_t faults;
    uint32_t made, drawing;                         /* dialogs so far; 0 free, 1 the drawing is locked, 2 and held, 3 unlocked */
    struct canon_page page[12];                     /* the open ones, the last one on top */
    uint32_t pages, screens;                        /* screens: how often the picture has changed */
    struct { uint32_t event_class, code; } posted[64];
    uint32_t posts;
    uint32_t handled[4], handles;                   /* events that were given on to Canon */
};
extern struct canon canon;
void canon_begin(void);
#define CANON_FAULT(...) do { canon.faults++; printf("  CANON WOULD STOP: " __VA_ARGS__); printf("\n"); } while (0)

uint32_t *canon_ram(uint32_t address);              /* a word of the camera */
uint32_t *canon_rom(uint32_t address);              /* and of its program: the descriptions of Canon's own dialogs */
uint32_t *canon_form(uint32_t number);              /* the description of this dialog of Canon's */

/* ---- what the user does ---- */
void canon_menu_opens(void);                        /* the key MENU over the live picture */
void canon_menu_closes(void);                       /* half pressed shutter button: all pages go, each one with a call */
void canon_pages_lost(void);                        /* the same without a call */
uint32_t canon_entry(void);                         /* SET on the entry "Battery info.": 1, ours has opened something */
struct canon_page *canon_top(void);                 /* the uppermost page, or 0 */
uint32_t canon_event(uint32_t event, uint32_t a, uint32_t b);       /* to the uppermost page; its answer */
void canon_back(void);                              /* the key MENU inside the menu: an open list closes, or the page */
void canon_set(uint32_t item);                      /* SET on a row, a finger with its answer in canon.finger: canon_event() */
void canon_take(uint32_t value);                    /* in the open list */

/* ---- what the user sees on the uppermost page ---- */
struct canon_item *canon_item(uint32_t number);     /* 0: there is none */
struct canon_item *canon_row(const char *name);     /* the row with this name; 0: there is none that can be seen */
const char *canon_name(const struct canon_item *row);
const char *canon_value(const struct canon_item *row);
const char *canon_title(void);
const char *canon_text(const struct canon_dialog *dialog, uint32_t item, uint32_t property);    /* 0: was never set */
uint32_t canon_number(const struct canon_dialog *dialog, uint32_t item, uint32_t property);
uint32_t canon_other_page(uint32_t number);         /* Canon opens a page of its own above all others: its handle */

/* ---- dialogs over the live picture, and timers ---- */
struct canon_dialog *canon_dialog_at(uint32_t address);     /* 0: there is none any more */
uint32_t canon_dialogs(void);                       /* how many there are */
uint32_t canon_form_value(const struct canon_item *item, uint32_t property, uint32_t none);     /* from the description */
const char *canon_word(const struct canon_item *item);      /* its letters in the description, "" without */
void canon_delete(uint32_t dialog);                 /* Canon deletes a dialog without telling */
uint32_t canon_timers(void);                        /* runs those that wait: how many */
uint32_t canon_timers_cancel(void);
uint32_t canon_timers_wait(void);                   /* how many wait */

/* ---- between fake_canon_dialog.c and fake_canon_menu.c ---- */
uint32_t canon_refuses(struct refusal *r);
uint32_t canon_read(uint32_t address);
void canon_write(uint32_t address, uint32_t value);
struct canon_dialog *canon_living(uint32_t address, const char *what);
struct canon_dialog *canon_new_dialog(uint32_t number);
struct canon_dialog *canon_dialog_from_table(uint32_t number);
void canon_add_item(struct canon_dialog *d, uint32_t kind, uint32_t number);
struct canon_item *canon_item_of(struct canon_dialog *d, uint32_t number);
struct canon_item *canon_known_item(uint32_t dialog, uint32_t number, const char *what);
void canon_draw(uint32_t dialog);

#endif
