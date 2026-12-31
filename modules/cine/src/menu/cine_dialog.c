/* No hardware: works with Canon's functions and memory.
 * When a dialog of Magic Lantern is made and removed (cine_dialog.h).
 *
 * One request at a time: the worker writes down what it wants and gives the request a number; Canon's timer calls cine_live_dialog_apply() on
 * Canon's GUI task, which deletes the old dialog, makes the new one and answers with the number. A refusal is never the end: the worker
 * asks again after a pause, for as long as the camera runs. */
#include "cine_waveform.h"
#include "cine_dialog.h"

#define TIMER_MS 10u
/* Ticks */
#define SHORT_PAUSE 5u  /* between two dialogs */
#define FEW_PAUSE 25u   /* too few timers are free */
#define LONG_PAUSE 250u /* after a refusal, 5 s */
#define LOST_AFTER 250u /* a timer that is never called */
/* Canon's events for a dialog */
#define EVENT_END 0x804u    /* the live view ends, and Canon deletes the dialog after our answer */
#define EVENT_DELETE 0x805u /* a dialog is to go: "argument" says which */
#define PASS_ON 1u
/* CINE_OVER */
#define OVER_QUICK_CONTROL 3u
#define OVER_MESSAGE 61u
/* The place in a dialog of Canon's, in bytes: its event function, as it was given to Canon. The first word is a mark that every dialog has for as
 * long as it exists */
#define DIALOG_EVENT 0x54u

/* The other task sees what was written before this point first */
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)

/* Reads a word of Canon's memory. */
static uint32_t word(uint32_t address)
{
    return cine_live_dialog_api.read(address);
}

/* Do these two views look the same on the screen? 1: yes, no new dialog is needed. */
static uint32_t views_are_same(const uint32_t *a, const uint32_t *b)
{
    uint32_t other = 0u;
    for (uint32_t i = 0u; i < LIVE_VIEW_WORDS; ++i)
        other |= a[i] ^ b[i];
    return !other;
}

/* Keeps a view, so that the next one can be compared with it. */
static void copy_view(uint32_t *to, const uint32_t *from)
{
    for (uint32_t i = 0u; i < LIVE_VIEW_WORDS; ++i)
        to[i] = from[i];
}

/* Is the live picture on this display with nothing of Canon's over it? The quick row asks this before it shows itself and before it takes a button
 * or a finger.
 * display: 0 rear screen, 1 viewfinder.
 * Returns 1: yes. 0: another display is in use, or a menu, playback, Quick Control or a message is there. */
uint32_t cine_live_dialog_picture_is_free(uint32_t display)
{
    const uint32_t over = word(CINE_OVER);
    return !word(CINE_GUI_MODE) && word(CANON_LIVE_VIEW_DIALOG) && over != OVER_QUICK_CONTROL && over != OVER_MESSAGE &&
           word(CANON_GUI_DISPLAY) == display;
}

/* 1: at this address is still the dialog that we made. Canon can have deleted it without telling and made one of its own at the same
 * address. The mark alone would then be right, and we would delete Canon's dialog. Number and event function alone can be left over from
 * the deleted one, because Canon clears only the mark. So all three count. On the worker the answer is only a hint. */
static uint32_t dialog_is_own(const struct live_dialog_owner *owner, uint32_t dialog)
{
    return word(dialog) == word(CINE_DIALOG_TAG) && word(dialog + LIVE_DIALOG_NUMBER) == cine_live_table_number(owner->number) &&
           word(dialog + DIALOG_EVENT) == (uint32_t)(uintptr_t)owner->event;
}

/* ---- on Canon's GUI task ---- */

/* The worker gives up a request that is not called for five seconds. "begun" and "posted" are written and read crosswise with a barrier
 * between, so at least one of the two tasks sees the other. Returns 0 when the request has been given up: then nothing may be touched. */
uint32_t cine_live_request_claim(struct live_dialog *d, uint32_t request)
{
    d->begun = request;
    BARRIER();
    if (request == d->posted)
        return 1u;
    d->begun = 0u;
    return 0u;
}

/* Ends a request: tells the worker that it was dealt with. Canon's task calls this last, after everything else of the request.
 * why: enum live_dialog_why, how it went. request: its number. */
void cine_live_request_answer(struct live_dialog *d, uint32_t why, uint32_t request)
{
    d->why = why;
    BARRIER(); /* the answer before its number */
    d->served = request;
}

/* Canon stops the camera when it is to delete something that is no dialog any more. So an address where ours is no longer is only
 * forgotten. Look and call are in one go on Canon's task, where it makes and deletes its dialogs too, so nothing comes between. */
static void delete_dialog(struct live_dialog *d, const struct live_dialog_owner *owner)
{
    const uint32_t dialog = d->dialog;
    d->dialog = 0u;
    if (dialog && dialog_is_own(owner, dialog))
        cine_live_dialog_api.destroy(dialog);
}

/* Makes the dialog that was asked for. The view is asked once more, because the live picture or the display can have changed since. */
static uint32_t make_dialog(struct live_dialog *d, const struct live_dialog_owner *owner)
{
    uint32_t now[LIVE_VIEW_WORDS];
    if (!owner->wanted(now) || !views_are_same(now, d->asked))
        return LIVE_NOT_WANTED;
    if (!owner->write(d->asked)) /* the old dialog is gone, so nobody reads it */
        return LIVE_NO_FORM;
    cine_live_table_entry_write(owner->number, owner->resource);
    if (!cine_live_table_is_active()) /* right before the call: with an unknown number Canon makes an empty dialog and says nothing */
        return LIVE_NO_TABLE;
    const uint32_t dialog = cine_live_dialog_api.create(0u, 0u, owner->event, cine_live_table_number(owner->number), 0u);
    if (!dialog || (dialog & 1u))
        return LIVE_REFUSED;
    if (!dialog_is_own(owner, dialog)) {
        /* It was made just now, so it is ours for sure. If it does not say so, we could never tell it from one of Canon's later, and each new one
         * would stay for ever. So it goes now, before anybody has seen it. */
        cine_live_dialog_api.destroy(dialog);
        return LIVE_UNKNOWN;
    }
    cine_live_dialog_api.pass_keys(dialog, 0u); /* without it the dialog would swallow the cross keys */
    cine_live_dialog_api.place(dialog, d->asked[0]);
    copy_view(d->drawn, d->asked);
    d->dialog = dialog;
    d->made = d->made + 1u;
    cine_live_dialog_api.show(dialog);
    cine_live_dialog_api.draw(dialog);
    return LIVE_FINE;
}

/* Does what the worker has asked for: takes the old dialog away and makes the new one, if one is wanted. Canon's timer calls this on Canon's GUI
 * task, through the owner's function "apply".
 * request: the number that the worker gave. One that was given up does nothing. */
void cine_live_dialog_apply(struct live_dialog *d, const struct live_dialog_owner *owner, uint32_t request)
{
    if (!cine_live_request_claim(d, request))
        return;
    delete_dialog(d, owner);
    cine_live_request_answer(d, d->asked_on ? make_dialog(d, owner) : LIVE_FINE, request);
}

/* Canon has thrown the timer away without running it. The worker gets the answer "not wanted" and compares again. Canon's GUI task, through the
 * owner's function "cancelled". */
void cine_live_dialog_cancel(struct live_dialog *d, uint32_t request)
{
    if (cine_live_request_claim(d, request))
        cine_live_request_answer(d, LIVE_NOT_WANTED, request);
}

/* Canon tells our dialog that something happened. Only two things matter here: the dialog ends with the live view, or it is to be deleted. Canon's
 * GUI task, through the owner's function "event".
 * dialog: which dialog Canon means. argument: for a deletion, the dialog that has to go.
 * Returns 0: the deletion was ours and is done. 1: Canon goes on with the event itself. */
uint32_t cine_live_dialog_event_take(struct live_dialog *d, const struct live_dialog_owner *owner, uint32_t dialog, uint32_t event, uint32_t argument)
{
    if (!dialog || dialog != d->dialog) /* an event for one that is no longer ours */
        return PASS_ON;
    if (event == EVENT_END)
        d->dialog = 0u;
    if (event != EVENT_DELETE)
        return PASS_ON;
    delete_dialog(d, owner);
    return argument == dialog ? 0u : PASS_ON;
}

/* ---- on the worker ---- */

/* Notes why it did not work, and waits a while before the next try. why: enum live_dialog_why. ticks: how long. */
static void pause_after_refusal(struct live_dialog *d, uint32_t why, uint32_t ticks)
{
    d->refused = why;
    d->pause = ticks;
}

/* Gives up a request that Canon has not called for five seconds. The number goes on, so a call that comes later does nothing. A call that
 * has begun is never given up. */
static void give_up_request(struct live_dialog *d)
{
    const uint32_t request = d->posted;
    d->posted = request + 1u;
    BARRIER(); /* see cine_live_request_claim() */
    if (d->begun == request) {
        d->posted = request;
        return;
    }
    d->served = d->seen = request + 1u;
    d->waited = 0u;
    pause_after_refusal(d, LIVE_LOST, LONG_PAUSE);
}

/* 1: no request is open, and a new one may be made. Canon frees a timer only after its call, so one tick later than the answer. */
uint32_t cine_live_request_finish(struct live_dialog *d)
{
    const uint32_t served = d->served;
    BARRIER();
    if (d->posted != served) {
        if (++d->waited >= LOST_AFTER)
            give_up_request(d);
        return 0u;
    }
    if (d->seen == served)
        return 1u;
    d->seen = served;
    d->waited = 0u;
    d->refused = LIVE_FINE;
    d->pause = d->why > LIVE_NOT_WANTED ? LONG_PAUSE : SHORT_PAUSE;
    return 0u;
}

/* Does Canon have enough free timers for one more request? Canon needs them itself, so the last ones are left to it. When not, it notes why and
 * starts a pause.
 * Returns 1: a request may be posted. */
uint32_t cine_live_request_timer_check(struct live_dialog *d)
{
    const uint32_t queue = word(CANON_GUI_TIMERS); /* Canon keeps the free ones as messages in a queue */
    uint32_t spare = 0u;
    if (!queue || (queue & 1u) || cine_live_dialog_api.count(queue, &spare) || spare > CINE_TIMERS) {
        pause_after_refusal(d, LIVE_NO_TIMER, LONG_PAUSE);
        return 0u;
    }
    if (spare <= CINE_TIMERS_FOR_CANON) {
        pause_after_refusal(d, LIVE_FEW_TIMERS, FEW_PAUSE);
        return 0u;
    }
    return 1u;
}

/* Hands a request to Canon's GUI task: gives it the next number and starts one of Canon's timers, which calls the owner's function "apply" with
 * that number. Ask cine_live_request_timer_check() before. When Canon gives no timer, the number goes back and a pause begins. */
void cine_live_request_post(struct live_dialog *d, const struct live_dialog_owner *owner)
{
    const uint32_t request = d->posted + 1u;
    d->posted = request;
    BARRIER();
    const uint32_t timer = cine_live_dialog_api.timer(TIMER_MS, owner->apply, owner->cancelled, request);
    if (timer && !(timer & 1u))
        return;
    d->posted = request - 1u;
    pause_after_refusal(d, LIVE_NO_TIMER, LONG_PAUSE);
}

/* 1: the screen shows what is wanted */
static uint32_t check_screen(struct live_dialog *d, const struct live_dialog_owner *owner, uint32_t on, const uint32_t *view)
{
    const uint32_t dialog = d->dialog;
    if (!on)
        return !dialog;
    if (!dialog)
        return 0u;
    if (dialog_is_own(owner, dialog))
        return views_are_same(view, d->drawn);
    if (d->refused != LIVE_GONE) /* a new one after the pause, not at once: it does not come and go ten times a second, whatever the reason */
        pause_after_refusal(d, LIVE_GONE, LONG_PAUSE);
    return 0u;
}

/* Compares what the owner wants with what is on the screen, and asks for a change when they differ. No other request may be open.
 * A new dialog waits for the end of a pause. One that has to go waits only after a refusal, and not at all when Canon could no longer find it in
 * our table. */
static void request_change(struct live_dialog *d, const struct live_dialog_owner *owner)
{
    uint32_t view[LIVE_VIEW_WORDS];
    const uint32_t lost = d->dialog && !cine_live_table_is_active(); /* and another one than Canon's is there: see cine_live_dialog_tick() */
    const uint32_t on = !lost && owner->wanted(view);
    if (check_screen(d, owner, on, view)) {
        d->refused = LIVE_FINE;
        return;
    }
    if (d->pause && !lost && (on || d->refused)) { /* what has to go goes without the short pause */
        --d->pause;
        return;
    }
    if (on && !cine_live_table_install()) {
        pause_after_refusal(d, LIVE_NO_TABLE, LONG_PAUSE);
        return;
    }
    if (!cine_live_request_timer_check(d))
        return;
    if (on)
        copy_view(d->asked, view);
    d->asked_on = on;
    cine_live_request_post(d, owner);
}

/* Keeps the dialog as its owner wants it. The worker calls this at each of its ticks, also when nothing is wanted: then the dialog goes. */
void cine_live_dialog_tick(struct live_dialog *d, const struct live_dialog_owner *owner)
{
    /* While a dialog of ours is open, Canon has to find its number: a change of the language would stop the camera (cine_dialog_table.c). So the
     * table goes in again at once, whatever else is open. If somebody has put a third table there, the dialog goes as soon as Canon's
     * task takes the request; calling the window system from here is not allowed. */
    if (d->dialog)
        (void)cine_live_table_install();
    if (cine_live_request_finish(d))
        request_change(d, owner);
}
