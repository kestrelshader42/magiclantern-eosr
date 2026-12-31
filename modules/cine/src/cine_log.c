/* What these tools did, for a report about a camera: with Debug > Debug logs on, ML/LOGS/DEBUG.LOG gets the lines "cine: ...". At the start they say
 * whether Canon's program is the known one, later what has changed: what is wanted, which changes went into Canon's program, how each opening of the
 * unit was answered and why, what is on the display, and why nothing is.
 *
 * It only reads, in the task of the driver: hooks and interrupts leave their numbers behind, and nobody waits for the card. Never a line for each
 * picture, never the same one twice in a row, and at most LINES_MOST in a minute. Nothing here names a person or a single camera. */
#include "dryos.h"
#include "module.h"
#include "property.h"
#include "lens.h"
#include "version.h"
#include "cine_ml.h"
#include "cine_waveform.h"
#include "cine_menu_canon_api.h"
#include "cine_log.h"

/* debug.c. 0 with an older Magic Lantern that has no such log */
extern WEAK_FUNC(ret_0) int debug_log_enabled(void);
extern WEAK_FUNC(ret_0) int debug_log_line(const char *who, const char *text);

#define LINES_MOST 200u     /* in a minute: something that changes all the time must not fill the card, and what comes later must not be missing */
#define MINUTE_MS 60000
#define LOOK_MS 100

/* What a line is about. Each kind is written again only when its text is another one than last time */
enum { CAMERA, WISH, CHANGE, HOOK, OPENING = HOOK + 4, PREPARED, UNIT, DIAGRAM, PLAYBACK, COLOURS, MARKERS, CANONS_HISTOGRAM, KINDS };
static uint32_t before[KINDS];

static uint32_t lines;      /* in this minute */
static int minute_at;

/* Writes one line into the log of Magic Lantern. After LINES_MOST in a minute it says so once, and is quiet until the next minute. */
static void append_text(const char *text)
{
    if (lines < LINES_MOST)
        debug_log_line("cine", text);
    else if (lines == LINES_MOST)
        debug_log_line("cine", "too many lines: the next ones come in a minute at most");
    lines += lines <= LINES_MOST;
}

/* After a minute with too many lines everything is written once more: what has changed meanwhile was not told */
static void begin_minute(int now)
{
    if (now - minute_at < MINUTE_MS)
        return;
    minute_at = now;
    if (lines > LINES_MOST)
        memset(before, 0, sizeof(before));
    lines = 0;
}

/* Writes a line, as printf() does it, also when it says the same as the one before. At most LINES_MOST lines go out in a minute. Nothing happens
 * while Debug logs is off. */
void cine_log_write(const char *format, ...)
{
    if (!debug_log_enabled())
        return;
    char text[240];
    va_list list;
    va_start(list, format);
    vsnprintf(text, sizeof(text) - 1, format, list);       /* Canon's writes one byte more than it is told */
    va_end(list);
    append_text(text);
}

/* Writes a line only when it says something else than the last one of its kind. It compares a sum over the text, not the text itself.
 * kind: what the line is about, CAMERA to CANONS_HISTOGRAM. */
static void __attribute__((format(printf, 2, 3))) write_if_changed(uint32_t kind, const char *format, ...)
{
    char text[240];
    va_list list;
    va_start(list, format);
    vsnprintf(text, sizeof(text) - 1, format, list);       /* Canon's writes one byte more than it is told */
    va_end(list);
    uint32_t sum = 2166136261u;
    for (const char *c = text; *c; c++)
        sum = (sum ^ (uint8_t)*c) * 16777619u;
    if (sum == before[kind])
        return;
    before[kind] = sum;
    append_text(text);
}

/* "yes" or "no" for a line of the log. */
static const char *yes_no(uint32_t yes) { return yes ? "yes" : "no"; }

/* "good", or the words that the menu shows too */
static const char *reason_or_good(uint32_t why) { return why ? cine_reason_text(why) : "good"; }

/* Once: is this the camera that the module knows? */
static void write_start(const struct cine_told *told)
{
    const uint32_t other = cine_program_difference();
    cine_log_write("EOS %s, firmware %s, Magic Lantern %s", CINE_CAMERA, CINE_FIRMWARE, build_version);
    if (other)
        cine_log_write("Canon's program is NOT the known one, first at %x: no diagram of the camera's chip", other);
    cine_log_write("Canon's functions known: diagrams %s, menu %s, playback %s; Memory Check: %s", yes_no(!other), yes_no(told->menu), yes_no(told->playback),
        cine_memory_state_text());
}

/* Mode, live view, clip, menu, and which display is in use. */
static void write_camera(void)
{
    write_if_changed(CAMERA, "%s, live view %s%s%s, %s", is_movie_mode() ? "movie" : "photo", lv ? "on" : "off", RECORDING ? ", clip" : "", gui_menu_shown()
        ? ", menu open" : "",
        *(volatile uint32_t *)CINE_DISPLAY ? "viewfinder" : "rear screen");
}

/* A slow card shows here: near 100 Canon ends the clip itself */
static void write_clip_end(void)
{
    static uint32_t was;
    const uint32_t runs = RECORDING != 0;
    if (was && !runs)
        cine_log_write("clip: over, at most %d percent of Canon's memory for it in use", cine_waveform_state.clip_most);
    was = runs;
}

/* The name of a diagram in the log. choice: as the page Cine stores it. */
static const char *diagram_name(uint32_t choice)
{
    static const char *const names[] = { "waveform", "RGB", "YPbPr", "vectorscope", "one line", "histogram", "RGB histogram", "CIE diagram" };
    return CINE_CHOICE_TYPE(choice) < COUNT(names) ? names[CINE_CHOICE_TYPE(choice)] : "?";
}

/* Whether a change in Canon's program is made, waits or was refused. Nothing is written for one that nobody wants.
 * i: CINE_HOOK_... refused: the text that says at which step and where, for a refused one. */
static void write_hook(const struct cine_told *told, uint32_t i, const char *refused)
{
    static const char *const names[] = { "false color", "markers", "entry in Canon's menu", "start of the Canon-style menu" };
    if (!told->wanted[i] && !told->in[i])
        return;
    const uint32_t why = told->why[i];
    write_if_changed(HOOK + i, "change for %s: %s%s%s", names[i], told->in[i] ? "in" : why ? "refused: " : "waits for a stop of the live view",
        why ? cine_reason_text(why) : "", why ? refused : "");
}

/* What was asked for, and what stands in Canon's program for it */
static void write_wish(const struct cine_told *told)
{
    if (told->drawn || told->level == CINE_WANT_SHOW)
        write_if_changed(WISH, "wanted: %s (%x)", diagram_name(told->choice), told->choice);
    else
        write_if_changed(WISH, "wanted: no diagram%s", told->ready ? ", but ready for one in a clip" : "");
    char refused[60] = "";
    if (told->refused)
        snprintf(refused, sizeof(refused), " (step %d, error %x, at %x)", told->refused, told->error, told->address);
    if (told->changed)
        write_if_changed(CHANGE, "change for the unit: in");
    else if (told->change_why)
        write_if_changed(CHANGE, "change for the unit: refused: %s%s", cine_reason_text(told->change_why), refused);
    else if (told->level)
        write_if_changed(CHANGE, "change for the unit: waits for a stop of the live view, asked for %d times", told->stops);
    for (uint32_t i = 0; i < COUNT(told->wanted); i++)
        write_hook(told, i, refused);
}

/* The answer of the hook on core 1 to the last live view, and what Canon had prepared then */
static void write_opening(void)
{
    const struct cine_opening now = cine_opening;
    if (!now.answered || now.answered != cine_opening.asked)
        return;     /* none yet, or it is at work: next time */
    if (now.answered == now.given)
        write_if_changed(OPENING, "live view: the unit opens with it, core %d", now.core);
    else
        write_if_changed(OPENING, "live view: unit not opened: %s Condition %d, value %x, core %d", cine_reason_text(now.why), now.condition, now.value,
            now.core);
    if (!now.log[CINE_LOG_WIDTH])
        return;
    char words[200];
    uint32_t used = 0;
    for (uint32_t i = 0; i < CINE_LOG_WORDS && used < sizeof(words) - 10; i++)
        used += snprintf(words + used, sizeof(words) - used, " %x", now.log[i]);
    write_if_changed(PREPARED, "live view: list %s, words%s", yes_no(cine_canon.read(CINE_LIST_WORD) == (uint32_t)(uintptr_t)cine_lists), words);
}

/* Is Canon's histogram on the screen, should it be, and everything that decides about it */
static void write_canon_histogram(void)
{
    static const char *const states[] = { "not there", "hidden", "on the screen" };     /* CINE_HISTOGRAM_NONE and so on */
    const struct cine_canon_histogram *const h = &cine_canon_histogram;
    const struct cine_histogram_words w = cine_canon_histogram_read();
    if (h->steps)
        write_if_changed(CANONS_HISTOGRAM,
            "Canon's histogram: %s, to go %s, hidden by us %s; live view shown %x, asked %d, answer %x, ran %d, hid %d, then %s; dialog %x: %x of %x, window %x",
            states[w.state], yes_no(h->must_go), yes_no(h->away), cine_canon.read(CINE_LIVE_SHOWN), h->asked, h->answer, h->runs, h->hidden, states[h->after],
                w.dialog, w.mark,
            cine_canon.read(CINE_DIALOG_TAG), w.window);
}

/* What is on the display, and why something is not: the unit, the diagram, playback, false color, markers and Canon's own histogram. */
static void write_shown(const struct cine_told *told)
{
    const struct cine_waveform_state *const s = &cine_waveform_state;
    static const char *const states[] = { "closed", "opens", "opens", "open", "open", "open", "lost" };     /* CINE_CLOSED and so on */
    write_if_changed(UNIT, "unit: %s, %s%s%s%s", s->state < COUNT(states) ? states[s->state] : "?", s->state == CINE_CLOSED ? "" : s->maps ? "draws, "
        : "nothing drawn yet, ",
        reason_or_good(s->why), s->clip_first ? ", the clip has the memory" : "", s->elsewhere || s->away ? ", on the WRONG CORE" : "");
    if (cine_waveform_state.shown || cine_drawn.shown)
        write_if_changed(DIAGRAM, "diagram: there");
    else if ((told->drawn || told->level == CINE_WANT_SHOW) && !cine_waveform_status())
        write_if_changed(DIAGRAM, "diagram: starts or changes");
    else if (told->drawn || told->level == CINE_WANT_SHOW)
        write_if_changed(DIAGRAM, "diagram: not there: %s", cine_reason_text(cine_waveform_status()));
    else
        write_if_changed(DIAGRAM, "diagram: off");
    if (cine_playback.shown || cine_playback.wanted)
        write_if_changed(PLAYBACK, "playback: diagram %s, %s", cine_playback.shown ? "there" : "not there", reason_or_good(cine_playback.why));
    if (told->wanted[0])
        write_if_changed(COLOURS, "false color: %s, %s", cine_false_color.shown ? "there" : "not there", reason_or_good(cine_false_color_status()));
    if (told->wanted[1])
        write_if_changed(MARKERS, "markers: %s", reason_or_good(cine_markers_status()));
    write_canon_histogram();
}

/* Looks ten times in a second whether something has changed, and writes a line for it. Our task calls it at each tick. Nothing happens while Debug
 * logs is off. */
void cine_log_tick(void)
{
    static int last;
    static uint32_t started;
    const int now = get_ms_clock();
    if (!debug_log_enabled() || (started && now - last < LOOK_MS))
        return;
    last = now;
    begin_minute(now);
    struct cine_told told;
    cine_waveform_report(&told);
    if (!started)
        write_start(&told);
    started = 1;
    write_camera();
    write_clip_end();
    write_wish(&told);
    write_opening();
    write_shown(&told);
}
