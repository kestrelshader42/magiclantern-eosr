/* Runs in the camera: the Memory Check, as the user sees it. Its row on the page Cine, and the buttons that it presses for the user. cine_memory.c looks. */
#include "dryos.h"
#include "bmp.h"
#include "menu.h"
#include "property.h"
#include "propvalues.h"
#include "cine_ml.h"
#include "cine_waveform.h"
#include "cine_testkit.h"

/* Is the waveform unit closed, and the live picture back? As long as it is open it may write its own maps there. */
static int unit_has_closed(void) { return !cine_unit_is_open() && cine_testkit_view_is_fine(); }

/* The check presses the buttons itself. Only Wi-Fi is the user's part, right at the beginning. When a button does nothing, the user is asked for
 * just this one */
enum { WIFI, PLAYBACK, CLIP };              /* the order in cine_memory.c */
static const struct { int key, there_ms; const char *ask; } visits[CINE_MEMORY_ASKS] =
{
    [WIFI]     = { CINE_KEY_MENU, 90000, "Please press MENU, use Wi-Fi, come back" },
    [PLAYBACK] = { CINE_KEY_PLAY, 5000,  "Please press PLAY, and again after 5 s" },
    [CLIP]     = { CINE_KEY_REC,  5000,  "Please press REC, and again after 5 s" },
};
enum { READING, GOING, ASKING, THERE, LEAVING };
#define READ_MS 5000                        /* the user reads what to do */
#define GO_MS 5000                          /* so long a button may take */
#define ASK_MS 20000                        /* so long the user has */
static int visit, stage, stage_since, presses;
static const char *memory_title;

/* Shows a text of the check. While the user is asked for a button, that request stands there instead. */
static void show_text(const char *text) { cine_testkit_text_draw(COLOR_WHITE, memory_title, stage == ASKING ? visits[visit].ask : text); }

/* Goes on to the next step of a visit, READING to LEAVING, and notes when. */
static void enter_stage(int next)
{
    stage = next;
    stage_since = get_ms_clock();
}

/* Begins the next visit: Canon's menu, playback or a clip. First the user has time to read what comes. which: WIFI, PLAYBACK or CLIP. */
static void begin_visit(int which)
{
    visit = which;
    presses = 0;
    cine_testkit_key_policy_set(CINE_KEYS_FREE);
    enter_stage(READING);
}

/* Is the camera now where this visit wants it? */
static int visit_is_there(void)
{
    return visit == WIFI ? CURRENT_GUI_MODE == GUIMODE_MENU && !gui_menu_shown() : visit == PLAYBACK ? CURRENT_GUI_MODE == GUIMODE_PLAY : RECORDING != 0;
}

/* Presses the button that leads there, for the user. */
static void press_visit_button(void)
{
    presses++;
    cine_testkit_button_press(visits[visit].key, 100);
    enter_stage(GOING);
}

/* The button did nothing: once more, then the user is asked for it */
static void try_again(void)
{
    enter_stage(presses < 2 ? READING : ASKING);
    if (visit == CLIP && stage == ASKING)
        cine_testkit_key_policy_set(CINE_KEYS_FREE | CINE_REC_TOO);    /* from here on REC belongs to the check */
}

/* It was there long enough. 1: the check ends */
static int end_visit(void)
{
    if (visit == WIFI && !cine_testkit_free_key_read())    /* nobody is there: the menu alone uses no Wi-Fi */
    {
        cine_testkit_button_press(CINE_KEY_MENU, 100);
        return 1;
    }
    cine_testkit_button_press(visits[visit].key, 100);
    enter_stage(THERE);
    stage_since -= visits[visit].there_ms - GO_MS;    /* once more after a while */
    return 0;
}

/* At every look. 1: it did not work, the check ends */
static int advance_visit(void)
{
    const int there = visit_is_there(), ms = get_ms_clock() - stage_since;
    if (cine_testkit_user_has_pressed_rec())      /* REC without being asked for it: that clip is the user's */
        return 1;
    if (there && stage < THERE)
    {
        enter_stage(THERE);
        return 0;
    }
    switch (stage)
    {
        case READING:
            if (visit != WIFI || ms >= READ_MS)
                press_visit_button();
            return 0;
        case GOING:
            if (ms >= GO_MS && !(visit == CLIP && cine_camera_is_busy()))   /* a second REC would stop a clip that begins late */
                try_again();
            return 0;
        case ASKING:
            return ms >= ASK_MS;
        case THERE:
            if (!there)
                enter_stage(LEAVING);
            else if (ms >= visits[visit].there_ms)
                return end_visit();
            return 0;
        default:
            return 0;
    }
}

/* Canon's menu alone proves nothing: only the user knows whether Wi-Fi ran, and without an answer it did not */
static int ask_user(int which)
{
    if (which != WIFI)
        return 1;
    cine_testkit_key_policy_set(CINE_KEYS_FREE);
    cine_testkit_set_button_define(CINE_SET_SKIPS);
    const int start = get_ms_clock();
    while (!cine_testkit_set_was_pressed() && !cine_testkit_free_key_read() && (int)get_ms_clock() - start < ASK_MS)
    {
        cine_testkit_text_draw(COLOR_WHITE, memory_title, "Was Wi-Fi connected? Then press SET");
        msleep(100);
    }
    const int yes = cine_testkit_set_was_pressed();
    cine_testkit_set_button_define(CINE_SET_USUAL);
    cine_testkit_log_write("  Wi-Fi: %s\n", yes ? "connected, says the user" : "not connected, or no answer");
    return yes;
}

/* When it has ended early: what our button has opened does not stay, also when it comes a moment later */
static void leave_visit(void)
{
    for (int i = 0; i < 30 && presses && stage == GOING && !visit_is_there(); i++)
        msleep(100);
    for (int i = 0; i < 3 && presses && visit_is_there(); i++)
    {
        cine_testkit_button_press(visits[visit].key, 100);
        for (int n = 0; n < 40 && visit_is_there(); n++)
            msleep(100);
    }
}

/* Runs Memory Check with its texts and buttons, and with the waveform unit closed. cine_testkit_begin() has to be called before.
 * title: the large words at the top. Returns 0: no change was seen. Otherwise why not, in words for the user. */
const char *cine_memory_check_run(const char *title)
{
    static const struct cine_memory_host host = { show_text, cine_testkit_log_write, begin_visit, advance_visit, ask_user };
    cine_waveform_want(CINE_WANT_OFF, 0, 0);
    if (cine_unit_is_open() && (!cine_testkit_live_view_stop() || !cine_testkit_wait_until(unit_has_closed, 15000, title, "Canon's menu opens for a moment")))
        return "The live view could not be stopped.";
    memory_title = title;
    presses = 0;
    const char *const why = cine_memory_watch_changes(&host);
    leave_visit();
    cine_testkit_key_policy_set(CINE_KEYS_COUNT);
    return why;
}

/* Memory Check from beginning to end, for its row on the page Cine: checks the conditions, runs it, saves the log and shows the result for eight
 * seconds. The task of the tests runs this. */
void cine_memory_check_task(void)
{
    static const char title[] = "Memory Check";
    if (!cine_testkit_begin(title, "ML/LOGS/CINEMEM.TXT"))
        return;
    const char *why = cine_testkit_check_ready();
    if (!why)
        why = cine_memory_check_run(title);
    cine_testkit_log_write("%s\n", why ? why : "NO CHANGE SEEN");
    for (int i = 0; i < 600 && !cine_testkit_view_is_fine(); i++)
        msleep(100);
    cine_testkit_log_save();
    for (int i = 0; i < 80; i++)        /* 8 seconds to read it */
    {
        cine_testkit_text_draw(why ? COLOR_RED : COLOR_GREEN1, title, why ? why : "No change seen in Wi-Fi, playback and a clip.");
        msleep(100);
    }
    cine_testkit_end();
}
