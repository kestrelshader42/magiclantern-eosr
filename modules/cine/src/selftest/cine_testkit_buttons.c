/* Runs in the camera: the buttons of the self-tests (page Debug) and of the Memory Check (page Cine). They press them for the user, and see which one the user presses. See cine_testkit.h. */
#include "dryos.h"
#include "bmp.h"
#include "menu.h"
#include "property.h"
#include "cine_ml.h"
#include "cine_waveform.h"
#include "cine_testkit.h"

#define OWN_MOST 3000               /* ms: so late our own button can still come by */
static volatile int own_key, own_at, user_key, free_key, set_is, set_pressed;
static volatile int keys_are_free;  /* CINE_KEYS_FREE and so on */
static volatile int user_rec;       /* kept whatever comes after it: from then on nobody knows whose clip runs */

/* On Canon's task for buttons. Only presses: a release, a dial of the display or a message of Canon's is no wish to stop */
int cine_testkit_key_take(int code)
{
    static const uint8_t presses[] = { 0, 1, 8, 9, CINE_KEY_SET, CINE_KEY_MENU, CINE_KEY_INFO, CINE_KEY_PLAY, 0x14, 0x1C, 0x2B, CINE_KEY_REC, 0x32, 0x44,
        0x77, 0x78, 0x79, 0x7A, 0x7B, 0x7C, 0x7D, 0x7E, 0x7F, 0x9F };
    if (!cine_testkit_running)
        return 0;
    if (own_key && code == own_key && (int)get_ms_clock() - own_at < OWN_MOST)
    {
        own_key = 0;
        return 0;
    }
    if (set_is && (code == CINE_KEY_SET || code == CINE_KEY_SET + 1))
    {
        set_pressed |= set_is == CINE_SET_SKIPS && code == CINE_KEY_SET;
        return 1;
    }
    const int own_wish = code == CINE_KEY_REC && !(keys_are_free & CINE_REC_TOO);   /* also when another button was asked for */
    user_rec |= own_wish;
    for (int i = 0; i < COUNT(presses); i++)
        if (code == presses[i])
            *(keys_are_free && !own_wish ? &free_key : &user_key) = code + 1;
    return 0;
}

/* Which button has the user pressed, without being asked? That ends a self-test. Returns Canon's number of the press + 1, or 0: none. */
int cine_testkit_user_key_read(void)       { return user_key; }

/* Has the user pressed REC without being asked? Then nobody knows whose clip runs, and the test presses REC no more. */
int cine_testkit_user_has_pressed_rec(void)       { return user_rec; }

/* Which button has the user pressed since cine_testkit_key_policy_set() allowed it? Returns Canon's number of the press + 1, or 0: none. */
int cine_testkit_free_key_read(void)       { return free_key; }

/* Is the user being asked for a button just now? Then the words also stand over Canon's own pages. */
int cine_testkit_is_asking_for_key(void)   { return (keys_are_free & 3) == CINE_KEYS_ASKED; }

/* What does a button of the user mean from now on? free: CINE_KEYS_COUNT, it ends the test. CINE_KEYS_FREE or CINE_KEYS_ASKED, it does not; with
 * CINE_REC_TOO this holds for REC too. */
void cine_testkit_key_policy_set(int free)
{
    free_key = 0;
    keys_are_free = free;
}

/* Has the user pressed SET since cine_testkit_set_button_define()? Only while SET has the meaning CINE_SET_SKIPS. */
int cine_testkit_set_was_pressed(void)    { return set_pressed; }

/* What is the user's SET for from now on? what: CINE_SET_USUAL, CINE_SET_IGNORED or CINE_SET_SKIPS. */
void cine_testkit_set_button_define(int what)
{
    set_pressed = 0;
    set_is = what;
}

/* Canon empties its list of events now and then, and a button in it would be lost: the two counts are the same when it is done */
static int wait_for_event_queue(void)
{
    for (int i = 0; i < 300; i++)
    {
        if (cine_canon.read(CANON_GUI_QUEUE) == cine_canon.read(CANON_GUI_QUEUE + 8u))
            return 1;
        msleep(10);
    }
    return 0;
}

/* Says that a button of our own comes now, so that it does not count as one of the user. code: Canon's number of the press. */
void cine_testkit_own_key_expect(int code)
{
    own_at = get_ms_clock();
    own_key = code;
}

/* Is there a clip, by Canon's word and by Magic Lantern's? Only to see whether it has changed. */
static uint32_t clip_state(void) { return cine_canon.read(CINE_CLIP) << 1 | (RECORDING != 0); }

/* Presses a button for the user and lets it go again. code: Canon's number of the press. ms: how long it is held.
 * Returns 0: it was not pressed. Either Canon takes no buttons now. Or it is REC, and the user has pressed REC, or a clip has begun or ended
 * meanwhile: then REC could do the opposite. */
int cine_testkit_button_press(int code, int ms)
{
    const uint32_t clip = clip_state();
    if (!wait_for_event_queue())
        return 0;
    if (code == CINE_KEY_REC && (user_rec || clip_state() != clip))
        return 0;                       /* something has happened meanwhile: a REC meant to begin a clip would stop one, or the other way round */
    cine_testkit_own_key_expect(code);
    gui_enqueue_message(0, code, 0, 1);
    msleep(ms);
    (void)wait_for_event_queue();             /* a press without its release would stay down, so that is sent in any case */
    gui_enqueue_message(0, code == CINE_KEY_STICK_RIGHT ? CINE_KEY_STICK_FREE : code + 1, 0, 1);
    msleep(100);
    return 1;
}

/* Has the button that was pressed for the user come by? */
int cine_testkit_button_has_arrived(void) { return !own_key; }

/* Forgets all buttons of before, once Magic Lantern's menu is closed. */
void cine_testkit_buttons_begin(void)
{
    own_key = user_key = user_rec = keys_are_free = 0;
    cine_testkit_set_button_define(CINE_SET_USUAL);
    for (int i = 0; i < 50 && gui_menu_shown(); i++)     /* it closes: its last button is none for the test */
        msleep(100);
    user_key = 0;
}
