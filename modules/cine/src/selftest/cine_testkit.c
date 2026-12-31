/* Runs in the camera: what the self-tests (page Debug) and the Memory Check (page Cine) share: large text over the live picture, the task, begin and end. See cine_testkit.h. The log is in
 * cine_testkit_card.c, the buttons are in cine_testkit_buttons.c. */
#include "dryos.h"
#include "bmp.h"
#include "menu.h"
#include "property.h"
#include "lens.h"
#include "powersave.h"
#include "version.h"
#include "cine_ml.h"
#include "cine_waveform.h"
#include "cine_testkit.h"

int cine_testkit_running = 0;

/* ---- the text ---- */

#define LINE_LETTERS 42

/* Written again and again, because Canon's and our own drawing clears it */
void cine_testkit_lines_draw(int color, const char *title, const char *text, const char *last)
{
    const int font = FONT(FONT_LARGE, color, COLOR_BLACK);
    if ((!lv || CURRENT_GUI_MODE || RECORDING) && !cine_testkit_is_asking_for_key())
        return;
    bmp_printf(font, 30, 60, "%s   ", title);
    bmp_printf(font, 30, 96, "%s   ", text);
    if (last[0])
        bmp_printf(font, 30, 132, "%s   ", last);
}

/* Writes a small line below the live picture. Not over a menu or playback. */
void cine_testkit_small_text_draw(const char *text)
{
    if (lv && !CURRENT_GUI_MODE)
        bmp_printf(FONT(FONT_MED, COLOR_WHITE, COLOR_BLACK), 30, 456, "%s  ", text);
}

/* Shows large words: a title, and a text that is broken at a space into two lines when it is long. */
void cine_testkit_text_draw(int color, const char *title, const char *text)
{
    int first = strlen(text);
    if (first > LINE_LETTERS)
    {
        first = LINE_LETTERS;
        while (first > 1 && text[first] != ' ')
            first--;
    }
    char line[LINE_LETTERS + 1];
    memcpy(line, text, first);
    line[first] = 0;
    cine_testkit_lines_draw(color, title, line, text[first] ? text + first + 1 : "");
}

/* Waits until something is so, with words on the display. For Memory Check, the rows of a self-test have cine_selftest_wait_until(). good: 1 when
 * it is. ms: at most so long. Returns 0: not in this time. */
int cine_testkit_wait_until(int (*good)(void), int ms, const char *title, const char *text)
{
    const int start = get_ms_clock();
    while (!good())
    {
        if (get_ms_clock() - start > ms)
            return 0;
        cine_testkit_text_draw(COLOR_WHITE, title, text);
        msleep(100);
    }
    return 1;
}

/* ---- the live view ---- */

/* Is the live picture of a movie there, and could a diagram stand over it? */
int cine_testkit_view_is_fine(void)
{
    const struct cine_camera camera = { .movie = is_movie_mode(), .live = lv != 0, .idle = lv && liveview_display_idle() };
    return cine_view_check(&camera) == CINE_FINE;
}

/* It has been off for half a second */
static int watch_live_view_stop(void)
{
    static int since;
    if (lv)
    {
        since = 0;
        return 0;
    }
    if (!since)
        since = get_ms_clock() | 1;
    if ((int)get_ms_clock() - since < 500)
        return 0;
    since = 0;
    return 1;
}

/* Stops the live view for a moment, it comes back by itself. Returns 0: that is not possible now. */
int cine_testkit_live_view_stop(void)
{
    return lv_stop_request("cine check", watch_live_view_stop, 3000);
}

/* Can a test begin: movie mode, no clip, and a card that takes the log? Returns 0: yes. Otherwise what is missing, in words for the user. */
const char *cine_testkit_check_ready(void)
{
    if (!is_movie_mode())
        return "Switch to movie mode first.";
    if (RECORDING || cine_camera_is_busy())
        return "Stop the clip first.";
    return cine_testkit_log_save() ? 0 : "The card takes no log: full or locked?";
}

/* ---- the task ---- */

#define STACK_MARK 0x19980218u          /* as DryOS marks a stack that nobody has used */
static uint32_t stack[0x2000 / 4] __attribute__((aligned(8)));
static void (*volatile wanted)(void);

/* How many bytes of the stack of this task nobody has used so far. It counts the marks that are still there. */
int cine_testkit_stack_left(void)
{
    int words = 0;
    while (words < COUNT(stack) && stack[words] == STACK_MARK)
        words++;
    return 4 * words;
}

/* Canon does not switch itself off while a test runs */
void cine_testkit_tick(void)
{
    cine_testkit_log_tick();
    if (!wanted)
        return;
    powersave_prohibit();
    wanted();
    powersave_permit();
    wanted = 0;
}

/* The task of the tests: it does nothing until a test is asked for. */
static void check_task(void *unused)
{
    TASK_LOOP
    {
        cine_testkit_tick();
        msleep(200);
    }
}

/* Makes the task of the tests, with a stack of our own. cine_init() calls this. Returns 0: Canon has refused it. */
int cine_testkit_task_create(void)
{
    for (int i = 0; i < COUNT(stack); i++)
        stack[i] = STACK_MARK;
    const uint32_t task = (uint32_t)task_create_with_stack("cine_check", 0x1a, stack, sizeof(stack), check_task, 0);
    return task && !(task & 1);         /* odd: an error of Canon's */
}

/* SET on a row that starts a test: closes Magic Lantern's menu, and the task of the tests does the rest. what: the function of the test. While one
 * is still waiting, another one does not count. */
void cine_testkit_request(void *what, int unused)
{
    gui_stop_menu();
    if (!wanted)
        wanted = (void (*)(void))what;
}

/* ---- begin and end ---- */

/* Every test calls this first: takes the tools away from the page Cine, begins the log, and listens to the buttons.
 * name: for the log. file: its file on the card. Returns 0: a test runs already, there is no memory, or the last log is not saved yet. */
int cine_testkit_begin(const char *name, const char *file)
{
    int nobody = 0;
    if (!cine_testkit_log_finish_last())
        return 0;
    if (!__atomic_compare_exchange_n(&cine_testkit_running, &nobody, 1, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
        return 0;
    if (!cine_testkit_log_begin(file))
    {
        cine_testkit_running = 0;
        NotifyBox(3000, "No memory for the log.");
        return 0;
    }
    cine_testkit_buttons_begin();
    cine_testkit_log_write("%s, EOS %s %s, Magic Lantern %s, build %x\n", name, CINE_CAMERA, CINE_FIRMWARE, build_version, cine_build_signature());
    msleep(50);         /* the page Cine has seen the word above now and wants nothing any more */
    cine_waveform_want(CINE_WANT_OFF, 0, 0);
    cine_false_color_want(0, 0);
    cine_markers_want(0);
    return 1;
}

/* Every test calls this last: saves the log, switches all tools off and gives them back to the page Cine. */
void cine_testkit_end(void)
{
    cine_testkit_log_end();
    cine_testkit_set_button_define(CINE_SET_USUAL);
    cine_waveform_want(CINE_WANT_OFF, 0, 0);
    cine_false_color_want(0, 0);
    cine_markers_want(0);
    cine_testkit_running = 0;          /* the page Cine shows again what was chosen there */
    redraw();
    cine_testkit_log_free();
}
