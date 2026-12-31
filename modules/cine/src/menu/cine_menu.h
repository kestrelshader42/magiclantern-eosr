#ifndef _cine_menu_h_
#define _cine_menu_h_
#include <stdint.h>
#include "cine_menu_canon_api.h"
#include "cine_parts.h"
/* The Canon-style menu: pages of Magic Lantern in the look of Canon's menu, where the video tools are set with the keys, dials and touch of the camera. The same settings as
 * on Magic Lantern's page Cine: see cine_menu_settings.h.
 *
 * The entry "Battery info." of the Setup menu is called "Assistance Functions" and opens the page. Canon's own page behind it, the health
 * of the battery, cannot be opened meanwhile; a row of the page Cine gives it back. Most rows are lists: SET opens one in its place, SET
 * takes a value, MENU leaves the old one. Some rows open a page of their own, and MENU comes back from there. A row that has no effect now
 * is grey, and SET on it says why. The words are English in every language of the menu.
 *
 * Two pages stand side by side, each with the names of both as tabs in its title line: the diagrams, and all else. The main dial and quick
 * control dial 2 go to the right or left one, and so does a finger on a tab.
 *
 * Canon's own code draws the page, moves the focus, opens the lists and closes the page. Magic Lantern describes it, as Canon describes its
 * own pages, and is called when something is chosen. No table of Canon's menu is changed.
 *
 * A build can do without it: CONFIG_CINE_MENU=n. What it shares with the panel (cine_panel.h) stays, the rows and the settings.
 *
 *   cine_menu_canon_api.c  Canon's functions, and the two changes in its program: Canon asks for a text of its menu, and what an
 *                          entry starts. When something there is not as expected, Canon's menu stays as it is
 *   cine_menu.c            the entry, opening the page, and what Canon calls while it is open; on Canon's GUI task
 *   cine_menu_form.c       the description of the page, made once in the camera from the rows of a page of Canon's
 *   cine_menu_rows.c       the rows: their words, and which setting they change
 *   cine_menu_number.c     the page for a number of four digits (cine_menu_number.h)
 *   cine_dialog_table.c    the table in which Canon finds the description */

/* ---- the pages and their rows (cine_menu_rows.c) ---- */
enum {
    CINE_PAGE_FIRST, CINE_PAGE_WAVEFORM, CINE_PAGE_VECTOR, CINE_PAGE_EXTENDED, CINE_PAGE_TRACE,
    CINE_PAGE_TOUCH, /* buttons and touch over the live picture */
    CINE_PAGE_FALSE_COLOR,
    CINE_PAGE_MARKERS, CINE_PAGE_CENTER, CINE_PAGE_FRAMES, CINE_PAGE_USERS,
    CINE_PAGE_USER, CINE_PAGE_USER_SIZE, CINE_PAGE_USER_PLACE, /* the same three for each of the user markers */
    CINE_PAGE_CHOICES, /* the values of a row that has more than a list can show */
    CINE_PAGE_NUMBER, CINE_PAGES
};
#define CINE_ROW_PAGES CINE_PAGE_NUMBER /* those before it have rows; that one is made by cine_menu_number.c */
#define CINE_HAS_TABS(page) ((page) == CINE_PAGE_FIRST || (page) == CINE_PAGE_EXTENDED)
#define CINE_TABS 2u
#define CINE_TAB_ITEM 10u    /* of the first tab, behind all possible rows */
#define CINE_ROWS_MOST 8u    /* a page or a list with more would run into the field "MENU" */
#define CINE_WORDS_BYTES 28u /* of a name or a value, with the zero at its end */
#define CINE_OPENS 0x100u    /* + a page: the row opens it. Else the row is a list */
#define CINE_NUMBER 0x1FFu   /* SET opens the page for the line of the picture; the row shows its number */
#define CINE_TYPED 0x300u    /* + enum cine_marker_number: the same for a number of the markers */
#define CINE_LONG 0x400u     /* + a setting with more values than a list has: SET opens a page with them */
#define CINE_USER 0x500u     /* + 0 to 2: the pages of this user marker */
#define CINE_CHOICE 0x600u   /* + a place on that page with the values */
#define CINE_KIND(setting) ((setting) & 0xF00u)
#define CINE_KIND_OPENS 0x100u
#define CINE_RESETS 0x200u   /* SET puts the diagrams back that a finger has moved. The last row of a page, and there only while one stands somewhere else */
struct cine_row {
    uint32_t setting; /* enum cine_setting, or one of the kinds above */
    char name[CINE_WORDS_BYTES];
    /* as many as cine_setting_choices_count() says. Of a row that opens a page: those of the value that it shows, or 0 */
    const char (*values)[CINE_WORDS_BYTES];
};
struct cine_menu_rows {
    char title[CINE_WORDS_BYTES]; /* empty: the name of the entry */
    const struct cine_row *rows;
    uint32_t count;
};
extern const struct cine_menu_rows cine_pages[CINE_ROW_PAGES];
#define CINE_CHOICES 6u /* values on the page of a long list. The row behind them goes on to the next ones */
/* How many rows all pages have, with a list and without one */
#define CINE_LIST_ROWS 41u
#define CINE_PLAIN_ROWS 37u
#define CINE_ALL_ROWS (CINE_LIST_ROWS + CINE_PLAIN_ROWS)
/* The rows of user marker 1 stand for 2 and 3 too. This gives what a row means for "user", 0 to 2, and it is what the next two take */
uint32_t cine_row_setting_for_marker(uint32_t setting, uint32_t user);
const char *cine_row_why_disabled(uint32_t setting); /* why this row has no effect now, or 0. On Canon's GUI task */
#define CINE_NOTHING UINT32_MAX
uint32_t cine_row_value_setting(uint32_t setting); /* of a row without a list: the setting whose value it shows, or CINE_NOTHING */

/* ---- the descriptions (cine_menu_form.c) ----
 * Places count from the upper left in 720 x 480 steps. */
#define CINE_FIRST_ITEM 2u /* the number of the first row in Canon's description */
#define CINE_ROWS_TOP 92u  /* of the first row */
struct cine_menu_columns { uint32_t value, list, list_width; }; /* where the values of the rows and the open lists stand */
#define CINE_FORM_HEAD_BYTES 76u
#define CINE_FORM_LIST_BYTES 156u /* a row with a list in Canon's page */
#define CINE_FORM_PLAIN_BYTES 68u /* a row without one */
uint32_t cine_video_row_height(uint32_t page); /* from row to row */
struct cine_menu_columns cine_video_page_columns(uint32_t page);
struct cine_menu_tab { uint32_t left, width; };
#define CINE_TAB_SPACE 16u /* left of the name in a tab, and none at its right. In a row of Canon's there is so much that the longer name was cut */
struct cine_menu_tab cine_video_page_tab(uint32_t n); /* of the tab 0 or 1 */
/* Writes the description of a page with rows. Returns its words, or 0: Canon's page is not as we know it, or there is no room. Then there is none. */
uint32_t cine_video_page_form_make(uint32_t page, uint32_t *out, uint32_t room);

/* ---- the page (cine_menu.c) ---- */
struct cine_menu_state {
    /* Canon's GUI task */
    volatile uint32_t page[CINE_PAGES]; /* Canon's numbers of the open pages, 0: not open. The first one is below the others */
    volatile uint32_t opened; /* how often the first one was opened */
    uint32_t sure[CINE_PAGES]; /* 1: the dialog of this page had our number where we look for it, when it was made */
    volatile uint32_t entering; /* 1: the first page is being opened */
    uint32_t list_open;       /* 1 + the page with an open list, whose rows must not be written; 0: none */
    uint32_t colour;          /* what CANON_MENU_COLOURS held before ours */
    uint32_t colour_ours;     /* 1: ours is in, and "colour" is to be put back */
    uint32_t shade;           /* the colours of all our pages now, as in menu_colours of cine_menu.c. Another choice counts from the next tab on */
    uint32_t changing;        /* 1: one of the two pages with tabs goes and the other one comes, so the colours stay */
    /* What Canon reads for as long as a page is open */
    uint32_t touch[CINE_ROW_PAGES][6];
    uint32_t tab_touch[6];    /* for the tabs of the one that is open. The last word: Canon's function that says what a finger means, 0: none */
    struct cine_menu_list lists[CINE_ROW_PAGES][CINE_ROWS_MOST];
    uint32_t reason[114];     /* Canon's state of the screen that says why a row is grey */
    uint32_t user;                   /* 0 to 2: whose pages are open */
    const struct cine_row *choices; /* the row whose values stand on the page of a long list */
    uint32_t first_choice, chosen;   /* the first value there; 1: one was taken, so the page goes */
    /* worker */
    volatile uint32_t lost;   /* "opened" of a page that went without a word */
    uint32_t live;            /* ticks with a live picture while a page counts as open */
    uint32_t look;            /* ticks until the next look at the table */
    volatile uint32_t ready;  /* 1: the descriptions are written, once for all */
};
extern struct cine_menu_state cine_menu_state;

/* For the page with a number, on Canon's GUI task */
uint32_t cine_video_page_make(uint32_t n, cine_menu_event event, void (*end)(void), uint32_t *dialog); /* Canon's number of the new page, 0: none was made */
uint32_t cine_video_page_dialog(uint32_t n); /* 0: the page is gone */
void cine_video_page_colors_reapply(void);          /* our colours again, when Canon has written its own group while a page of ours is open */
void cine_video_page_forget(uint32_t n);       /* Canon has closed it */
void cine_video_page_title_draw(uint32_t page, const char *words);
void cine_video_page_text_set(uint32_t dialog, uint32_t item, uint32_t property, const char *text);
void cine_video_page_number_set(uint32_t dialog, uint32_t item, uint32_t property, uint32_t value);

/* For the two changes in Canon's program (cine_menu_canon_api.c) */
const char *cine_video_menu_text(uint32_t text);
uint32_t cine_video_menu_record(uint32_t entry, uint32_t *record);
uint32_t *cine_video_page_memory_take(uint32_t bytes);   /* worker, once: memory for the descriptions, 0: not now */
uint32_t cine_video_page_is_open(void); /* 1: a page is open; on each task */
void cine_video_page_open(void); /* Canon's GUI task, while Canon's menu stands: opens the first page, as its entry does (cine_quick_menu.c) */
#ifdef CONFIG_CINE_MENU
void cine_video_page_tick(void);     /* worker, at each tick */
uint32_t cine_video_page_is_busy(void); /* 1: a page is open, or is being opened; worker */
#else
/* Without the Canon-style menu there is nothing to do. */
static inline void cine_video_page_tick(void) {}

/* Without the Canon-style menu no page is ever open. */
static inline uint32_t cine_video_page_is_busy(void) { return 0u; }
#endif
#endif
