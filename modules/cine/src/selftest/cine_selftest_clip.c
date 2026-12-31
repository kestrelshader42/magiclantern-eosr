/* Runs in the camera: a clip of the self-tests on the page Debug (cine_selftest.h): it begins and ends by the button REC, it never stays running, and one of the user is never ended. */
#include "dryos.h"
#include "bmp.h"
#include "menu.h"
#include "property.h"
#include "lens.h"
#include "battery.h"           /* GetBatteryLevel(), 0: not known yet */
#include "fio-ml.h"
#include "cine_ml.h"
#include "cine_waveform.h"
#include "cine_testkit.h"
#include "cine_selftest.h"

int cine_selftest_rec_at;
int cine_selftest_mb_per_minute;
static int clip_ours, clip_seen, clip_began, room_before;
#define BEGINS_LATE_MS 8000     /* so long after REC a clip may still begin */

/* How much room the card for clips has, in MB. */
int cine_selftest_free_space_mb(void)            { return get_free_space_32k(get_shooting_card()) / 32; }

/* Does Canon record a clip now? By Canon's own word for it. */
int cine_selftest_clip_is_recording(void)    { return cine_canon.read(CINE_CLIP) == CINE_CLIP_RECORDS; }

/* How old the clip is, in ms. */
int cine_selftest_clip_ms(void)         { return cine_selftest_ms_since(clip_began); }

/* What the clock shows when the clip is so old. ms: the age. */
int cine_selftest_clip_clock(int ms)    { return clip_began + ms; }

/* Begins a clip of the test, when the live view is free. Returns 1: Canon records. 0: not, and the row knows why. */
int cine_selftest_clip_start(void)
{
    if (!cine_selftest_wait_until(cine_selftest_live_view_is_free, 20000, "Before the clip") || !cine_selftest_wait_until(cine_selftest_no_stop_is_pending,
            10000, "Before the clip"))
        return cine_selftest_not_checked("The live view is not free.");
    room_before = cine_selftest_free_space_mb();
    clip_seen = 0;
    clip_began = get_ms_clock();
    clip_ours = 1;                      /* also when it comes late: the way back ends it */
    if (!cine_selftest_button_press(CINE_KEY_REC, "REC", cine_selftest_clip_is_recording, 6000))
        return 0;
    clip_seen = 1;
    clip_began = get_ms_clock();
    return 1;
}

/* Has Canon ended the clip by itself? Then the row is "not checked", with the reason as far as it is known: heat, a slow or full card, the
 * battery. Returns 1: yes. 0: it still records. */
int cine_selftest_clip_end_check(void)
{
    if (cine_selftest_clip_is_recording())
        return 0;
    const uint32_t most = cine_waveform_state.clip_most;
    cine_testkit_log_write("  Canon has ended the clip after %d ms, at most %d%s of its memory for it in use, battery %d%s, room %d MB\n",
        cine_selftest_clip_ms(), most, "%",
        GetBatteryLevel(), "%", cine_selftest_free_space_mb());
    cine_selftest_not_checked(cine_canon.read(CINE_HEAT) ? "Canon ended the clip: too warm." : most >= 70 ? "Card too slow: Canon ended the clip."
        : cine_selftest_free_space_mb() < 100 ? "Canon ended the clip: the card is full." : GetBatteryLevel() && GetBatteryLevel() < 5
            ? "Canon ended the clip: battery empty."
        : "Canon ended the clip.");
    return 1;
}

/* Is the clip over, and written to the card? */
static int card_has_clip(void) { return !cine_canon.read(CINE_CLIP) && !RECORDING && !cine_camera_is_busy(); }

/* It records, and the user has not pressed REC: then it would be theirs */
static int clip_is_still_ours(void) { return cine_selftest_clip_is_recording() && !cine_testkit_user_has_pressed_rec(); }

/* Ends the whole test, because a clip could not be ended. why: for the user. */
static void stop_test(const char *why)
{
    cine_selftest_not_checked("%s", why);
    if (!cine_selftest.ended)
        cine_selftest.ended = why;
}

/* Presses REC until the clip ends, four times at most, and only as long as it is surely the clip of the test. */
static void press_rec_to_stop(void)
{
    for (int i = 0; i < 4 && clip_is_still_ours(); i++)
    {
        cine_testkit_button_press(CINE_KEY_REC, 100);
        for (int n = 0; n < 50 && cine_selftest_clip_is_recording(); n++)
            msleep(100);
    }
}

/* It must not run on without anybody knowing */
static void ask_user_to_stop(void)
{
    stop_test("The button REC does not stop the clip.");
    cine_testkit_key_policy_set(CINE_KEYS_ASKED | CINE_REC_TOO);
    const int asked = get_ms_clock();       /* the word of Canon's could be wrong and stay so */
    while (cine_selftest_clip_is_recording() && cine_selftest_ms_since(asked) < 120000)
    {
        cine_testkit_lines_draw(COLOR_RED, "The clip of the test still runs", "Please press REC to stop it", "");
        msleep(300);
    }
    cine_testkit_key_policy_set(CINE_KEYS_COUNT);
}

/* A slow card can write for a long time after the clip */
static void wait_for_card(int clip_ms)
{
    const int start = get_ms_clock();
    while (!card_has_clip() && cine_selftest_ms_since(start) < 90000)
        msleep(100);
    cine_testkit_log_write("  the card had the clip after %d ms, at most %d%s of Canon's memory for it in use\n", cine_selftest_ms_since(start),
        cine_waveform_state.clip_most, "%");
    const int used = room_before - cine_selftest_free_space_mb();
    if (clip_ms > 8000 && used > 0)
        cine_selftest_mb_per_minute = used * 100 / (clip_ms / 600);
    cine_testkit_log_write("  %d MB for %d s\n", used, clip_ms / 1000);
}

/* On every way out, so it does not ask whether the test ends */
int cine_selftest_clip_stop(void)
{
    if (!clip_ours)
        return 1;
    while (!clip_seen && !cine_selftest_clip_is_recording() && cine_selftest_ms_since(cine_selftest_rec_at) < BEGINS_LATE_MS
            && !cine_testkit_user_has_pressed_rec())
        msleep(100);
    const int ms = cine_selftest_clip_ms();
    press_rec_to_stop();
    if (clip_is_still_ours())
        ask_user_to_stop();
    clip_ours = 0;
    if (cine_selftest_clip_is_recording())       /* the user has pressed REC, and this one is theirs. Or nobody could end it */
    {
        cine_testkit_log_write("  %sthe clip that runs is not ended\n", cine_testkit_user_has_pressed_rec() ? "REC was pressed: " : "");
        if (!cine_selftest.ended)
            cine_selftest.ended = "REC was pressed.";
        return 0;
    }
    wait_for_card(ms);
    if (card_has_clip())
        return 1;
    stop_test("The card does not take the clip.");
    return 0;
}
