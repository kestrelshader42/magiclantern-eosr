#ifndef _cine_hooks_h_
#define _cine_hooks_h_

/* Between the three files of Canon's side: cine_canon_api.c has the functions of Canon's that we call, cine_hooks_driver.c the changes in Canon's program,
 * and the task in cine_waveform_task.c says when they are made. */

#include <stdint.h>

/* Asked once, before the first change and the first call of a function of Canon's: afterwards the program has our changes in it */
uint32_t cine_canon_is_known(void);
uint32_t cine_playback_is_known(void);   /* and Canon's functions for the diagrams in playback too. Without them only these are missing */

/* A menu holds the live view off. Canon leaves its menu mode first and opens the live view after that. Playback and the review of a picture
 * do not count: there Canon's highlight alert switches the ranges of the display on and off */
int cine_hooks_live_view_is_held(void);

/* The last change that Magic Lantern refused, for the log: at which step, where, and the number of the error */
struct cine_refused { volatile uint32_t step, address; volatile int error; };
extern struct cine_refused cine_refused;

/* False color and markers: one hook each, which stays. Without a wish it answers what Canon wanted. The entry in Canon's menu needs two; they are
 * no reason to stop the live view, so they come with the first menu that is opened */
enum { CINE_HOOK_COLOURS, CINE_HOOK_MARKERS, CINE_HOOK_MENU_TEXT, CINE_HOOK_MENU_START, CINE_HOOKS };
struct cine_hook
{
    void (*const target)(void);
    const uint32_t address;
    const char *const description;
    volatile uint32_t wanted, in, why;
};
extern struct cine_hook cine_hooks[CINE_HOOKS];

/* Only while the live view is held off. The answer is an enum cine_why; CINE_NEXT_LIVE_VIEW: not now, ask again */
uint32_t cine_hooks_waveform_apply(void);
uint32_t cine_hooks_hook_apply(uint32_t i);

#endif
