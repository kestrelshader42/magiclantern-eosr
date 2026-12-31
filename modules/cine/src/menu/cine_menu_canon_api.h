#ifndef _cine_menu_canon_api_h_
#define _cine_menu_canon_api_h_

/* What the Canon-style menu (cine_menu.h), the quick row (cine_quick.h) and their dialogs (cine_dialog.h) need from outside: Canon's functions
 * and its memory. The camera's tables are in cine_dialog_canon_api.c and cine_menu_canon_api.c, a test puts in its own. Declarations only. */

#include <stdint.h>
#include "cine_camera.h"

/* The same numbers in every camera so far */
#define CANON_GUI_MODE_IS_MENU 0x2003u          /* value of CINE_GUI_MODE */
#define CANON_MENU_ENTRY_BATTERY_INFO 0x71u     /* the entry "Battery info." of the Setup menu, */
#define CANON_TEXT_ID_BATTERY_INFO 0x947u       /* and its text */
#define CANON_SETTING_MODE 0x1F8u               /* in the settings: the mode dial */
#define CANON_MODE_BASIC 0x32u                  /* here Canon shows its basic displays on every INFO page */
#define CANON_INFO_PAGES_MANY 4u

/* ---- dialogs ---- */

typedef void (*live_dialog_call)(uint32_t time, uint32_t request);
typedef uint32_t (*live_dialog_handler)(uint32_t dialog, uint32_t context, uint32_t event, uint32_t value, uint32_t argument);
struct live_dialog_api {
    uint32_t (*read)(uint32_t address);
    void (*write)(uint32_t address, uint32_t value);
    uint32_t (*count)(uint32_t queue, uint32_t *messages); /* 0: good */
    uint32_t (*timer)(uint32_t ms, live_dialog_call run, live_dialog_call cancelled, uint32_t request); /* odd or 0: refused */
    uint32_t (*create)(uint32_t zero, uint32_t zero2, live_dialog_handler event, uint32_t number, uint32_t context); /* the same */
    void (*pass_keys)(uint32_t dialog, uint32_t zero);
    void (*place)(uint32_t dialog, uint32_t display);
    void (*show)(uint32_t dialog);
    void (*draw)(uint32_t dialog);
    void (*destroy)(uint32_t dialog);
};
extern const struct live_dialog_api cine_live_dialog_api;

/* ---- pages of the menu ---- */

struct cine_menu_touch { uint32_t item, kind, zero; };
struct cine_menu_list { uint32_t item, two; };
typedef uint32_t (*cine_menu_event)(uint32_t event, uint32_t a, uint32_t b);
typedef void (*cine_menu_press)(uint32_t item, uint32_t b);
struct cine_menu_api {
    uint32_t (*read)(uint32_t address);
    void (*write)(uint32_t address, uint32_t value);
    uint32_t (*ask)(uint32_t function, uint32_t item, uint32_t action, uint32_t *state); /* calls the function in tab_touch */
    uint32_t (*active)(void); /* the entry of the menu may be ours: Canon's program is the known one */
    /* Canon's functions of a page; "page" is the number that make() has given */
    uint32_t (*make)(uint32_t number, cine_menu_event event, void (*end)(void)); /* odd or 0: refused */
    uint32_t (*dialog)(uint32_t page);                                           /* 0: the page is gone */
    void (*title)(uint32_t page, uint32_t text);
    void (*menu_field)(uint32_t page, uint32_t zero);
    void (*touch)(uint32_t page, uint32_t state[6], uint32_t six, uint32_t zero, uint32_t zero2, uint32_t zero3, cine_menu_press press);
    void (*rows)(uint32_t page, const uint16_t *items, uint32_t count, uint32_t zero);
    void (*touch_fields)(uint32_t page, const struct cine_menu_touch *fields, uint32_t count);
    void (*show)(uint32_t page);
    void (*remove)(uint32_t page);
    uint32_t (*row_event)(uint32_t page, uint32_t item, uint32_t a, uint32_t b);
    void (*list_opens)(uint32_t page);
    void (*list_closes)(uint32_t page);
    /* and of the items in its dialog */
    void (*lists)(uint32_t dialog, uint32_t (*opens)(void), uint32_t (*closes)(uint32_t reason), const struct cine_menu_list *lists, uint32_t count);
    void (*set)(uint32_t dialog, uint32_t property, const void *value, uint32_t bytes, uint32_t item);
    void (*get)(uint32_t dialog, uint32_t property, const void **value, uint16_t *bytes, uint32_t item);
    void (*focus)(uint32_t dialog, uint16_t *item);
    void (*value)(uint32_t dialog, uint32_t item, uint32_t value);
    void (*draw)(uint32_t dialog);
    void (*grey)(uint32_t dialog, uint32_t item, uint32_t values, uint32_t grey); /* of a list: how many values, 0 when it is grey */
    void (*visible)(uint32_t dialog, uint32_t item, uint32_t visible);
    uint32_t (*title_dialog)(uint32_t page); /* the window with the title, 0: the page is gone */
    /* Canon's screen that says why something cannot be used */
    void (*reason_make)(uint32_t *state, uint32_t one, uint32_t kind, uint32_t kind2);
    void (*reason_open)(uint32_t text, uint32_t zero, uint32_t *state);
    /* Fields for a finger that are no rows. "targets": item, kind, group */
    void (*touch_state)(uint32_t dialog, uint32_t kind, uint32_t state[6], uint32_t bytes, const struct cine_menu_touch *targets, uint32_t count);
    void (*touch_more)(uint32_t dialog, const struct cine_menu_touch *targets, uint32_t count);
    /* Canon's drawing. Lock and hold, then unlock and resume, in this order: after it the screen changes once. They do not count */
    void (*lock)(void);
    void (*hold)(void);
    void (*unlock)(void);
    void (*resume)(void);
};
extern const struct cine_menu_api cine_menu_api;
/* and for the page with a number */
struct cine_number_pair { uint32_t item, how; };
struct cine_number_api { /* more of Canon's functions than struct cine_menu_api has */
    uint32_t (*finger)(uint32_t function, uint32_t focus, uint32_t item, uint32_t action, uint32_t *state); /* calls the function for a digit or button */
    uint32_t (*arrow)(uint32_t function, uint32_t action, uint32_t *state);                                /* and for an arrow */
    void (*frames)(uint32_t page, uint32_t (*frames)[4], uint32_t count);
    void (*focus)(uint32_t page, uint32_t item);
    uint32_t (*touch_is_on)(void);
    void (*only_touch)(uint32_t dialog, const struct cine_number_pair *items, uint32_t count); /* 1: the item is seen only while touch is on in the camera */
    void (*look)(uint32_t dialog, uint32_t item, uint32_t free);                               /* a patch behind an arrow: 0 pressed */
    void (*move)(uint32_t dialog, uint32_t x, uint32_t y, uint32_t item);
};
extern const struct cine_number_api cine_number_api;
/* ---- the quick row ---- */

struct quick_row_api {
    uint32_t (*read)(uint32_t address);
    uint32_t (*active)(void);   /* wanted, and Canon's program is the known one */
    uint32_t (*movie)(void);    /* a movie mode, and nothing of Magic Lantern's is over the picture */
    uint32_t (*photo)(void);    /* the same in photo mode */
    void (*post)(uint32_t event_class, uint32_t code, uint32_t zero, uint32_t one); /* Canon's: a key for its GUI */
    void (*handle)(const uint32_t *slot); /* Canon's function for one event {class, code, two arguments}; only on the task that hands them out */
};
extern const struct quick_row_api cine_quick_row_api;

/* cine.c: a key that cine_quick_event_claim() has held back goes on after all, the way that each button goes in gui.c. Its task calls this */
void cine_event_deliver(const uint32_t *slot);

#endif /* _cine_menu_canon_api_h_ */
