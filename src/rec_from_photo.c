/** \file
 * REC in photo mode with the movie settings.
 *
 * With the mode dial on a photo position, Canon's REC button records with
 * automatic exposure. With this option ON, REC first switches the camera to
 * movie, as if the dial had been turned there, then starts the recording:
 * Canon uses the movie mode's own settings (exposure mode, Tv, Av, ISO,
 * picture settings). When the clip is closed, the camera goes back to the
 * photo position the dial is on, with the photo settings.
 *
 * ML writes no exposure setting: Canon keeps one set for photo and one for
 * movie and swaps them at the mode change. The switch is in RAM only: the
 * real dial takes over again when it is turned.
 */

#include "dryos.h"
#include "menu.h"
#include "config.h"
#include "property.h"
#include "gui.h"
#include "gui-common.h"
#include "shoot.h"
#include "zebra.h"
#include "bmp.h"
#include "beep.h"
#include "debug.h"
#include "rec_from_photo.h"

#ifdef FEATURE_REC_FROM_PHOTO

#ifndef MVR_REC_STATE
#error "FEATURE_REC_FROM_PHOTO needs Canon's recording state, MVR_REC_STATE"
#endif

// movie LiveView must be there for this long before REC, with nobody asking for an
// LV stop: open gate asks for it about 0.1 s after the mode change
#define SETTLE_MS       500
// no movie LiveView after this long: give up and go back to photo
#define SWITCH_MAX_MS   10000
// a second REC press if Canon did not start; then give up
#define START_WAIT_MS   2000
#define START_TRIES     2
// after the clip is closed, before going back to photo
#define CLOSED_MS       500

static CONFIG_INT("movie.rec_from_photo", rec_from_photo, 0);

enum rp_state
{
    RP_IDLE,        // nothing to do, the dial is Canon's
    RP_SWITCH,      // REC was pressed in photo mode
    RP_WAIT,        // switched to movie, waiting for its LiveView
    RP_STARTING,    // REC sent to Canon (or to the RAW module)
    RP_ACTIVE,      // recording, or closing the file
    RP_BACK,        // back to photo at the next step
};

// written by the GUI task (IDLE -> SWITCH) and by the step (all the others)
static volatile enum rp_state rp_state;
static volatile int rp_cancel;      // REC pressed again before the recording
static int rp_dial;                 // the photo position to go back to
static uint32_t rp_physical;        // where the real dial was then

extern void press_rec_button(void);
extern int raw_take_running(void);
extern int lv_stop_pending(void);
extern void lv_stop_mode_changed(void);
extern int mov_time_limit_stop_pending(void);

static void rp_set_state(enum rp_state state, const char * why)
{
    rp_state = state;
    debug_log("rec_photo", "state %d, %s", state, why);
}

static int rp_running(void)
{
    return MVR_REC_STATE || raw_take_running();
}

/* Since the switch, the user turned the real dial. To a photo position: Canon has changed mode.
 * To Movie: Canon's mode was already movie, only the physical position tells. */
static int rp_dial_turned(void)
{
    return MODE_SWITCH_DIAL != MODE_DIAL_MOVIE || !MODE_SWITCH_MOVIE
        || MODE_SWITCH_PHYSICAL != rp_physical;
}

/* What the real dial does: Canon's bytes, then its events. */
static void rp_set_dial(int dial)
{
    int movie = dial == MODE_DIAL_MOVIE;
    MODE_SWITCH_DIAL = dial;
    MODE_SWITCH_POST(MODE_SWITCH_EVENT_DIAL);
    MODE_SWITCH_MOVIE = movie;
    MODE_SWITCH_POST(movie ? MODE_SWITCH_EVENT_MOVIE : MODE_SWITCH_EVENT_PHOTO);
    MODE_SWITCH_SEND();
    lv_stop_mode_changed();
}

/* Only from the photo LiveView with nothing else going on. Elsewhere (menus,
 * playback) REC stays Canon's. */
static int rp_can_start(void)
{
    return rec_from_photo
        && MODE_SWITCH_READY
        && !MODE_SWITCH_MOVIE && MODE_SWITCH_DIAL != MODE_DIAL_MOVIE
        && MODE_SWITCH_PHYSICAL != MODE_DIAL_MOVIE
        && !is_movie_mode()
        && NOT_RECORDING && !rp_running()
        && liveview_display_idle();
}

/* From the GUI task, before any other use of the button. 0 = keep it from Canon. */
int handle_rec_from_photo(struct event * event)
{
    static int eat_release;

    if (event->param == BGMT_UNPRESS_REC && eat_release)
    {
        eat_release = 0;
        return 0;
    }
    if (event->param != BGMT_PRESS_REC)
        return 1;

    eat_release = 0;
    switch (rp_state)
    {
        case RP_IDLE:
            if (!rp_can_start()) return 1;
            rp_cancel = 0;
            rp_state = RP_SWITCH;
            break;

        case RP_SWITCH:
        case RP_WAIT:
            // a second press before the recording: the user changed their mind
            rp_cancel = 1;
            break;

        case RP_STARTING:
            // ML's own press goes on; one from the user now would stop the clip at once
            if (IS_FAKE(event)) return 1;
            break;

        case RP_ACTIVE:
            return 1;

        case RP_BACK:
            break;
    }
    eat_release = 1;
    return 0;
}

static void rp_fail(const char * msg)
{
    NotifyBox(5000, "%s", msg);
    beep();
    rp_set_state(RP_BACK, msg);
}

/* From movtweak_step, every 50 ms. No long waits here: other features share the task. */
void rec_from_photo_step(void)
{
    static int since, switched_ms, press_ms, tries, last_ms;
    int now = get_ms_clock();
    // this task also does the LV stop: what happened meanwhile was not seen here
    int gap = now - last_ms > 300;
    last_ms = now;

    if (rp_state == RP_IDLE)
        return;

    // the user turned the real dial: it is Canon's again, stay where it is
    if (rp_state != RP_SWITCH && rp_dial_turned())
    {
        if (rp_state == RP_WAIT) NotifyBoxHide();
        rp_set_state(RP_IDLE, "dial turned");
        return;
    }

    switch (rp_state)
    {
        case RP_SWITCH:
            if (rp_cancel || is_movie_mode() || MODE_SWITCH_DIAL == MODE_DIAL_MOVIE)
            {
                rp_set_state(RP_IDLE, "cancelled before the switch");
                break;
            }
            rp_dial = MODE_SWITCH_DIAL;
            rp_physical = MODE_SWITCH_PHYSICAL;
            NotifyBox(SWITCH_MAX_MS, "REC: starting...");
            rp_set_dial(MODE_DIAL_MOVIE);
            since = switched_ms = now;
            tries = 0;
            rp_set_state(RP_WAIT, "switched to movie");
            break;

        case RP_WAIT:
            if (rp_cancel)
            {
                NotifyBoxHide();
                rp_set_state(RP_BACK, "cancelled");
                break;
            }
            if (now - switched_ms > SWITCH_MAX_MS)
            {
                rp_fail("REC: movie mode not ready");
                break;
            }
            // open gate and others may still ask for an LV stop after a mode change
            if (gap || !is_movie_mode() || lv_stop_pending() || !liveview_display_idle())
                since = now;
            if (now - since < SETTLE_MS)
                break;
            NotifyBoxHide();
            rp_set_state(RP_STARTING, "movie LiveView ready");
            break;

        case RP_STARTING:
            if (rp_running())
            {
                since = now;
                rp_set_state(RP_ACTIVE, "recording");
                break;
            }
            if (tries && now - press_ms < START_WAIT_MS)
                break;
            if (tries >= START_TRIES)
            {
                rp_fail("REC: recording did not start");
                break;
            }
            tries++;
            press_ms = now;
            press_rec_button();
            break;

        case RP_ACTIVE:
            // Movie Restart: the next clip is about to start
            if (rp_running() || mov_time_limit_stop_pending())
                since = now;
            // a Canon message (card full...) stays until the user closes it
            if (now - since >= CLOSED_MS && liveview_display_idle())
                rp_set_state(RP_BACK, "clip closed");
            break;

        case RP_BACK:
            // never while recording, whoever started it
            if (rp_running())
            {
                since = now;
                rp_set_state(RP_ACTIVE, "recording after all");
                break;
            }
            rp_set_dial(rp_dial);
            rp_set_state(RP_IDLE, "back to photo");
            break;

        case RP_IDLE:
            break;
    }
}

static struct menu_entry rec_from_photo_menu[] =
{
    {
        .name    = "REC in photo mode",
        .priv    = &rec_from_photo,
        .max     = 1,
        .choices = CHOICES("Canon", "Movie settings"),
        .help    = "Movie settings: REC in photo mode records as in movie mode,",
        .help2   = "with its exposure (also M), then goes back to photo.",
    },
};

static void rec_from_photo_init()
{
    menu_add("Movie", rec_from_photo_menu, COUNT(rec_from_photo_menu));
}

INIT_FUNC(__FILE__, rec_from_photo_init);

#endif // FEATURE_REC_FROM_PHOTO
