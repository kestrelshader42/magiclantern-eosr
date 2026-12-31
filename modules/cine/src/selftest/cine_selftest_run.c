/* Runs in the camera: the run of the two self-tests on the page Debug (cine_selftest.h). One row after the other, what each of them says, what ends the test, the
 * log, and the result on the screen. What the rows do with the camera stands in cine_selftest.c, cine_selftest_clip.c and cine_selftest_long.c.
 *
 * ML/LOGS/CINETEST.TXT or CINELONG.TXT has one line for each row: good, BAD or not checked, with the reason. It is written before each row, so also after
 * a freeze it says how far the test came. It holds numbers of the live view, the memory and the battery only: nothing about the owner, the camera body,
 * the lens, the time or the place. */
#include "dryos.h"
#include "bmp.h"
#include "menu.h"
#include "property.h"
#include "lens.h"
#include "tasks.h"
#include "battery.h"           /* GetBatteryLevel(), 0: not known yet */
#include "cine_ml.h"
#include "cine_waveform.h"
#include "cine_menu_hooks.h"
#include "cine_testkit.h"
#include "cine_selftest.h"

struct cine_selftest cine_selftest;

/* ---- what a row says ---- */

/* Keeps the result of the row and its reason. "Bad" goes before "not checked", and the first of the same kind counts. Always returns 0, so that a
 * row can end with it. */
static int set_verdict(int verdict, const char *fmt, va_list ap)
{
    if (cine_selftest.ended || cine_selftest.verdict >= verdict)    /* something else has ended the test: no fault of this row */
        return 0;
    cine_selftest.verdict = verdict;
    vsnprintf(cine_selftest.why, sizeof(cine_selftest.why) - 1, fmt, ap);     /* Canon's writes one byte more than it is told */
    return 0;
}

/* The row has found a fault of our tools. The words are for the user and the log, as with printf(). Always returns 0. */
int cine_selftest_bad(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    set_verdict(CINE_ROW_BAD, fmt, ap);
    va_end(ap);
    return 0;
}

/* The row could not test it, because of something outside of our tools. Otherwise as cine_selftest_bad(). */
int cine_selftest_not_checked(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    set_verdict(CINE_ROW_NOT_CHECKED, fmt, ap);
    va_end(ap);
    return 0;
}

/* ---- time, text, and what ends the test ---- */

static char title[48];
static const char *hint;                    /* in a clip */
static int seconds_left, row_began, row_seconds;

/* How many ms have gone since this time. from: of get_ms_clock(). */
int cine_selftest_ms_since(int from) { return (int)get_ms_clock() - from; }

/* Sets the small text below the picture during a clip. text: it has to stay where it is. 0: none. */
void cine_selftest_clip_hint_set(const char *text) { hint = text; }

/* Is there such a text? Only the long clip has one, and only there SET skips the rest. */
int cine_selftest_has_clip_hint(void) { return hint != 0; }

/* Five seconds without a new live picture, though the live view is there with our unit. Then nothing more is tried */
static int watch_live_view(void)
{
    static uint32_t seen;
    static int moved;
    if (!lv || CURRENT_GUI_MODE || !cine_unit_is_open() || cine_waveform_state.pictures != seen)
    {
        seen = cine_waveform_state.pictures;
        moved = get_ms_clock();
    }
    return cine_selftest_ms_since(moved) > 5000;
}

/* Why does the whole test have to end now? It only decides.
 * user_key: a button that the user has pressed. error, heat: Canon's words for them. still: the live view shows no new picture. Returns the words
 * for the user, or 0: it goes on. */
const char *cine_selftest_end_reason(int user_key, uint32_t error, uint32_t heat, int still)
{
    if (user_key)
        return "A button was pressed.";
    if (error)
        return "Canon reports an error.";
    if (heat)
        return "The camera is too warm.";
    return still ? "The live view stands still." : 0;
}

/* Asks at each step whether the test has to end, and notes the reason once. A live view that stands still makes the row "bad". */
static void check_for_end(void)
{
    const int still = watch_live_view(), user_key = cine_testkit_user_key_read();
    if (cine_selftest.ended)
        return;
    cine_selftest.ended = cine_selftest_end_reason(user_key, cine_canon.read(CINE_ERROR), cine_canon.read(CINE_HEAT), still);
    if (!cine_selftest.ended)
        return;
    cine_testkit_log_write("  ends here: %s Button %x\n", cine_selftest.ended, user_key);
    if (still && !user_key)
    {
        cine_selftest.verdict = CINE_ROW_BAD;
        snprintf(cine_selftest.why, sizeof(cine_selftest.why), "%s", cine_selftest.ended);
    }
}

/* Shows what is tested now, and how long the whole test still takes. */
static void show_time_left(const char *text)
{
    static int said;
    if (cine_selftest_ms_since(said) < 300)
        return;
    said = get_ms_clock();
    if (RECORDING && hint)
        cine_testkit_small_text_draw(hint);
    const int left = MAX(seconds_left + row_seconds - cine_selftest_ms_since(row_began) / 1000, seconds_left);
    char last[48];
    snprintf(last, sizeof(last), "%d:%02d left. Any button stops the test", left / 60, left % 60);
    cine_testkit_lines_draw(COLOR_WHITE, title, text, last);
}

/* One step of waiting, 50 ms: looks whether the test has to end, whether somebody has changed the display, and shows the text. Returns 0: the test
 * ends. */
int cine_selftest_tick(const char *text)
{
    check_for_end();
    if ((int)cine_canon.read(CINE_DISPLAY) != cine_selftest.display && cine_selftest_ms_since(cine_selftest.moved_at) > 3000)
        cine_selftest.disturbed = 1;
    show_time_left(text);
    msleep(50);
    return !cine_selftest.ended;
}

/* Waits until something is so. good: 1 when it is. ms: at most so long. text: for the display. Returns 0: not in this time, or the test ends. */
int cine_selftest_wait_until(int (*good)(void), int ms, const char *text)
{
    const int start = get_ms_clock();
    while (!good())
        if (cine_selftest_ms_since(start) > ms || !cine_selftest_tick(text))
            return 0;
    return 1;
}

/* Waits for so many ms, or until the test ends. */
void cine_selftest_pause(int ms, const char *text)
{
    const int start = get_ms_clock();
    while (cine_selftest_ms_since(start) < ms && cine_selftest_tick(text));
}

/* ---- one row ---- */

#define ONLY_ONCE 40        /* seconds: a longer row is not done a second time when something else was in its way, */
#define NEVER_TWICE 300     /* and one that is longer still never */
#define ROW_TRIES 3

/* While somebody is at the viewfinder nothing is a proof */
static int is_proof(const struct cine_selftest *t) { return t->verdict == CINE_ROW_BAD && !t->disturbed; }

/* What was bad is done once more, and is good when it works then. Only what was bad twice is bad: a second try that could not see the tool at all proves
 * nothing against it */
int cine_selftest_next_decide(const struct cine_selftest *t, int seconds, int tries, int proven_before)
{
    if (t->verdict == CINE_ROW_GOOD || t->ended || seconds >= NEVER_TWICE)
        return CINE_NEXT_ROW;
    if (is_proof(t) && proven_before)
        return CINE_NEXT_ROW_PROVEN;
    if (t->verdict == CINE_ROW_NOT_CHECKED && !proven_before && (tries > 1 || t->asked || seconds > ONLY_ONCE))
        return CINE_NEXT_ROW;
    return tries == ROW_TRIES ? CINE_NEXT_ROW_UNDECIDED : CINE_ONCE_MORE;
}

/* Runs a row once, and puts the settings back. When it was not good, everything goes back. */
static void try_row(const struct cine_selftest_row *row)
{
    cine_selftest.verdict = CINE_ROW_GOOD;
    cine_selftest.why[0] = 0;
    cine_selftest.disturbed = cine_selftest.asked = 0;
    cine_selftest.display = cine_canon.read(CINE_DISPLAY);
    cine_selftest.moved_at = get_ms_clock();
    row->run(row->with);
    cine_selftest_settings_restore();
    if (cine_selftest.verdict != CINE_ROW_GOOD || cine_selftest.ended)
        cine_selftest_all_restore();
}

/* first: what was bad once, "" when nothing was */
static void mark_undecided(const char *first)
{
    static const char once[] = "Only once: ";
    cine_selftest.verdict = CINE_ROW_NOT_CHECKED;
    if (first[0])
    {
        memcpy(cine_selftest.why, once, sizeof(once) - 1);
        memcpy(cine_selftest.why + sizeof(once) - 1, first, sizeof(cine_selftest.why) - sizeof(once));      /* a long one is cut at its end */
        cine_selftest.why[sizeof(cine_selftest.why) - 1] = 0;
    }
    else
        snprintf(cine_selftest.why, sizeof(cine_selftest.why), "The display changes. Is something at the viewfinder?");
}

/* Runs a row, and once more when its answer was not clear or its fault needs a second proof: see cine_selftest_next_decide(). */
static void run_row(const struct cine_selftest_row *row)
{
    char first[sizeof(cine_selftest.why)] = "";         /* the reason of the first proof */
    int next = CINE_ONCE_MORE;
    for (int tries = 1; next == CINE_ONCE_MORE; tries++)
    {
        try_row(row);
        next = cine_selftest_next_decide(&cine_selftest, row->seconds, tries, first[0]);
        if (next != CINE_ONCE_MORE)
            break;
        cine_testkit_log_write("  %s Once more%s\n", cine_selftest.why, cine_selftest.disturbed ? ", because the display has changed" : "");
        if (is_proof(&cine_selftest))
            memcpy(first, cine_selftest.why, sizeof(first));
    }
    if (next == CINE_NEXT_ROW_PROVEN)
        memcpy(cine_selftest.why, first, sizeof(first));
    else if (next == CINE_NEXT_ROW_UNDECIDED)
        mark_undecided(first);
}

/* ---- all of them ---- */

struct result
{
    int many[3];                /* rows that are good, not checked, bad */
    char bad[40];               /* the numbers of the bad ones */
    int core, settings;         /* these two belong to no row: maps from the wrong core, everything is back */
};

/* How long these rows take, in seconds. */
static int sum_seconds(const struct cine_selftest_row *rows, int count)
{
    int seconds = 0;
    for (int i = 0; i < count; i++)
        seconds += rows[i].seconds;
    return seconds;
}

/* How long these rows take in minutes, rounded up. For the menu. */
int cine_selftest_minutes(const struct cine_selftest_row *rows, int count)
{
    return (sum_seconds(rows, count) + 59) / 60;
}

/* Shows for five seconds what comes now. about: what the test does. */
static void show_start(const char *name, const char *about)
{
    char line[48];
    snprintf(line, sizeof(line), "%s: %d minutes", name, (seconds_left + 59) / 60);
    for (int i = 0; i < 50; i++)
    {
        cine_testkit_text_draw(COLOR_WHITE, line, about);
        msleep(100);
    }
}

/* The line of the log, and the row counts for the result. runs 0: the test had ended before it */
static void judge_row(int number, const struct cine_selftest_row *row, int runs, struct result *result)
{
    /* a row that the end has interrupted is not checked, unless the end is its fault */
    const int verdict = !runs || (cine_selftest.ended && cine_selftest.verdict != CINE_ROW_BAD) ? CINE_ROW_NOT_CHECKED : cine_selftest.verdict;
    result->many[verdict]++;
    cine_testkit_log_write("%d %s: %s%s%s, %d s\n", number, row->name, verdict == CINE_ROW_GOOD ? "good" : verdict == CINE_ROW_BAD ? "BAD" : "not checked",
        verdict ? ", " : "",
        !verdict ? "" : runs && cine_selftest.why[0] ? cine_selftest.why : cine_selftest.ended, runs ? cine_selftest_ms_since(row_began) / 1000 : 0);
    if (verdict == CINE_ROW_BAD && strlen(result->bad) < 24)
        snprintf(result->bad + strlen(result->bad), sizeof(result->bad) - strlen(result->bad), " %d", number);
    if (number == 1 && verdict && !cine_selftest.ended)
    {
        static char reason[sizeof(cine_selftest.why)];
        memcpy(reason, cine_selftest.why, sizeof(reason));
        cine_selftest.ended = reason;               /* without the conditions nothing can be tested */
    }
}

/* Runs all rows one after the other. The log goes to the card before each row. When the test has ended early, the rows that are left are only
 * noted. */
static void run_rows(const struct cine_selftest_row *rows, int count, struct result *result)
{
    for (int i = 0; i < count; i++)
    {
        snprintf(title, sizeof(title), "%d of %d: %s", i + 1, count, rows[i].name);
        row_seconds = rows[i].seconds;
        seconds_left -= row_seconds;
        row_began = get_ms_clock();
        const int runs = !cine_selftest.ended;
        if (runs)
        {
            cine_testkit_log_write("next: %s\n", rows[i].name);
            cine_testkit_log_save();
            run_row(&rows[i]);
        }
        judge_row(i + 1, &rows[i], runs, result);
    }
}

/* Does the result have a fault? A bad row, a call on the wrong core, or settings that are not back. */
static int has_fault(const struct result *result) { return result->many[CINE_ROW_BAD] || result->core || !result->settings; }

/* The result in one word. */
static const char *result_word(const struct result *result) { return has_fault(result) ? "NOT GOOD" : cine_selftest.ended ? "STOPPED" : "GOOD"; }

/* Writes the last lines of the log: the counts, and how much stack, memory and battery are left. */
static void log_result(const struct result *result)
{
    struct dryos_sysmem_info info;
    sysmem_get_info(&info);
    cine_testkit_log_write("wrong core %d, settings %s, stack left %d, %d, memory left %d KB, battery %d%s\n", result->core, result->settings ? "back"
        : "NOT back", cine_waveform_stack_left(),
        cine_testkit_stack_left(), info.free / 1024, GetBatteryLevel(), "%");
    cine_testkit_log_write("%s: %d good, %d bad, %d not checked\n", result_word(result), result->many[CINE_ROW_GOOD], result->many[CINE_ROW_BAD],
        result->many[CINE_ROW_NOT_CHECKED]);
}

/* For a minute, or until a button */
static void show_result(const char *name, const struct result *result, int saved)
{
    char first[48], text[64], last[80];
    snprintf(first, sizeof(first), "%s: %s", name, result_word(result));
    snprintf(text, sizeof(text), "%d good, %d bad, %d not checked", result->many[CINE_ROW_GOOD], result->many[CINE_ROW_BAD],
        result->many[CINE_ROW_NOT_CHECKED]);
    if (result->many[CINE_ROW_BAD])
        snprintf(last, sizeof(last), "Bad:%s. The log is on the card", result->bad);
    else
        snprintf(last, sizeof(last), "%s", result->core ? "It ran on the wrong core." : !result->settings ? "The settings are not back." : cine_selftest.ended
            ? cine_selftest.ended
            : saved ? "The log is on the card." : "The card took no log.");
    cine_testkit_key_policy_set(CINE_KEYS_FREE);
    for (int i = 0; i < 600 && !(i > 50 && cine_testkit_free_key_read()); i++)
    {
        cine_testkit_lines_draw(has_fault(result) ? COLOR_RED : cine_selftest.ended ? COLOR_WHITE : COLOR_GREEN1, first, text, last);
        msleep(100);
    }
}

/* Runs a self-test from beginning to end: log, rows, the way back, and the result on the display. The task of the tests runs this.
 * name: for the display and the log. file: the log on the card. about: what it does, for the first seconds. rows, count: what is tested. */
void cine_selftest_run(const char *name, const char *file, const char *about, const struct cine_selftest_row *rows, int count)
{
    struct result result = { { 0, 0, 0 }, "", 0, 0 };
    if (!cine_testkit_begin(name, file))
        return;
    const uint32_t before = cine_selftest_settings_sum(), wrong_core = cine_waveform_state.elsewhere;
    memset(&cine_selftest, 0, sizeof(cine_selftest));
    cine_menu_want(0, 0);
    cine_position[CINE_MOVES_WAVEFORM] = cine_position[CINE_MOVES_VECTOR] = 0;
    seconds_left = sum_seconds(rows, count);
    row_seconds = 0;
    snprintf(title, sizeof(title), "%s", name);
    show_start(name, about);
    run_rows(rows, count, &result);
    cine_selftest_all_restore();
    const int pages = cine_selftest_all_pages_restore();
    result.core = cine_waveform_state.elsewhere - wrong_core;
    result.settings = cine_selftest_settings_sum() == before && pages;
    log_result(&result);
    show_result(name, &result, cine_testkit_log_save());
    title[0] = 0;
    cine_testkit_end();
}
