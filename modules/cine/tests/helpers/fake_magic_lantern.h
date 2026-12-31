/* The parts of Magic Lantern around the page Cine, as far as its files call them: a clock that the test moves, a menu that keeps the rows it
 * gets, and a screen that keeps what was written. */
#ifndef CINE_FAKE_MAGIC_LANTERN_H
#define CINE_FAKE_MAGIC_LANTERN_H

#include <stdint.h>
#ifdef __cplusplus
struct menu_entry;
#else
#include "menu.h"
#endif

/* gui-common.h is a C header. Keep the real event on the C side of the module callback. */
struct event;
struct event *ml_event(int type, int code);
int *ml_event_code(struct event *event);
int ml_event_type(const struct event *event);
void *ml_event_object(const struct event *event);
int ml_event_argument(const struct event *event);

struct ml
{
    int clock;                      /* ms. msleep() moves it on, */
    void (*slept)(void);            /* and then calls this, or nothing */
    int menu_open, movie, idle, global_draw;
    uint32_t menus_closed, boxes, redraws;
    char box[200];                  /* the last text of NotifyBox() */
    uint32_t prints, fills;         /* how often something was written or filled */
    char printed[4][100];           /* the last four texts, the newest one first */
    int fill_colour, fill_x, print_y;
    uint32_t menu_presses;          /* the button Menu of the quick row */
    void *started;                  /* the last function that began in a task of its own, and how many did */
    uint32_t starts;
};
extern struct ml ml;
void ml_begin(void);
extern int config_dirty;            /* 1: Magic Lantern saves the settings with its next look */
int ml_row_hidden(const char *name);        /* on the page Overlay: this row does not show. -1: there is none */

/* What the settings ask of the camera's side (modules/cine/src/cine_canon_api.c), and what that side answers */
struct ml_wants
{
    uint32_t level, choice, no_histogram, times;        /* cine_waveform_want() */
    uint32_t colours, levels;                           /* cine_false_color_want() */
    const struct cine_marker_settings *markers;       /* cine_markers_want() */
    uint32_t entry, row;                                /* cine_menu_want() */
    uint32_t status, colours_status, markers_status, menu_status, hooks;        /* the answers, hooks: the entry in Canon's menu is ours */
};
extern struct ml_wants ml_wants;

/* The pages that were given to menu_add() */
struct ml_page { const char *name; struct menu_entry *rows; int count; };
extern struct ml_page ml_pages[8];
extern uint32_t ml_pages_many;
/* The row with this name, on a page or below it; 0: there is none. from: 0 for all pages, or the row whose own rows are meant */
struct menu_entry *ml_row(const struct menu_entry *from, const char *name);
int ml_cine_row_hidden(const char *name);  /* -1 if the page has no such row */
const char *ml_row_help(const char *name);
/* What the menu would show in the row: value, help text and warning */
struct ml_look { char value[50], help[200], warning[120]; int level; };
void ml_row_look(struct menu_entry *row, struct ml_look *look);
extern uint32_t ml_row_faults;       /* rows that say something else when they are not the selected one, or write over a warning that weighs more */

/* Rows by their names, as on the page: the value, and the warning that is seen now ("" without one). below: 0, or the row that opens the submenu */
int *ml_value(const char *below, const char *name);
const char *ml_warning(const char *below, const char *name);
/* The settings of a new camera: kept once after menu_add(), and put back */
void ml_keep_settings(void);
void ml_first_settings(void);

#endif
