/* The module cine_micro: only the waveform of the camera's own chip, on the left side of the live picture for movies.
 *
 * One row on the page Overlay switches it, Off after each start: then nothing is changed in Canon's program and nothing opened. On means on: the
 * waveform comes back by itself after a menu, a clip or another mode. The unit opens only together with a live view. The menu holds that off, so there
 * the three patches go in and out, and nothing has to be stopped. ML/LOGS/CINEWAVE.TXT says what was done and seen: at the first opening each line is
 * on the card before its step begins, later one line a minute.
 *
 * All other files here are those of the module cine, unchanged; cine_waveform.h says which one does what. Their task, which belongs to the menu of
 * cine, is not here: this file calls them in its place. At its end are the few names that those files want of parts that are not here. */
#ifdef CINE_ON_PC
#include "fake_camera.h"
#else
#include "dryos.h"
#include "module.h"
#include "config.h"
#include "property.h"
#include "lens.h"
#include "patch.h"
#include "patch_mmu.h"
#include "tasks.h"
#include "mem.h"
#include "timer.h"
#include "cine_ml.h"
extern int GetSizeOfMaxRegion(int *size);   /* Canon's, stubs.S. 0: good */
#endif
#include "cine_waveform_inside.h"
#include "cine_hooks.h"

/* A waveform of the brightness on the left side, twice as large, with its scale, gain 1 */
#define DIAGRAM (CINE_CHOICE_MAKE(CINE_LINE, CINE_SIZE_TWICE, 0, 1) | CINE_SCALE)
#define TICK_MS 20
#define TRIES 3             /* openings in a row that fail, then it gives up until the row is switched on again */
#define FREE_MS 500         /* so long nothing is in the way before the live view is stopped for the patches */
#define NO_ANSWER_MS 1500   /* and so long, with the patches in, for the unit to open by itself */
#define FIRST_MAP_MS 10000  /* so long an open unit has for its first map */
#define SURE_MS 10000       /* and after so long with maps an opening was good */

/* ---- the log ---- */

#define LOG_FILE  "ML/LOGS/CINEWAVE.TXT"
#define LOG_MOST  60000                     /* bytes for one start, and ten times as many for all: then the file begins anew */
static char pending[2048];
static int pending_bytes, logged, card_refused;

/* The card belongs to a clip while it runs: the lines wait then */
static void save_log(void)
{
    if (!pending_bytes || RECORDING || cine_camera_is_busy())
        return;
    FILE *f = FIO_CreateFileOrAppend(LOG_FILE);
    const int written = f ? FIO_WriteFile(f, pending, pending_bytes) : 0;
    if (f)
        FIO_CloseFile(f);
    card_refused = written != pending_bytes;
    if (!card_refused)
        pending_bytes = 0;
}

/* A line for the log. One that has no room is left out. Canon's vsnprintf writes one byte more than it is told, and does not know %u */
static void note(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    const int room = sizeof(pending) - 1 - pending_bytes;
    const int bytes = room > 1 && logged < LOG_MOST ? vsnprintf(pending + pending_bytes, room, fmt, ap) : 0;
    va_end(ap);
    if (bytes > 0 && bytes < room)
    {
        pending_bytes += bytes;
        logged += bytes;
    }
    save_log();
}

static int since(int ms) { return (int)(get_ms_clock() - ms); }

/* Free memory and largest piece of Canon's AllocateMemory, once a second: a short dip between two lines of the log is what stops others */
static int least_free = INT32_MAX, least_piece = INT32_MAX, piece;
static int look_at_free_memory(void)
{
    const int free = GetFreeMemForAllocateMemory();
    if (GetSizeOfMaxRegion(&piece))
        piece = 0;
    least_free = free < least_free ? free : least_free;
    least_piece = piece < least_piece ? piece : least_piece;
    return free;
}

/* All in bytes: free and largest piece of Canon's AllocateMemory now, and the least since the last such line; free of malloc. Then the pages of 64 KB
 * for changed parts of Canon's program: those that Magic Lantern takes while the camera is on, and those it has from the start. A table is for 1 MB
 * of that program, a free one is not in use yet */
static void note_memory(const char *when)
{
    const uintptr_t boot = (uintptr_t)global_mmu_conf.phys_mem_pages, boot_end = boot + 0x10000 * global_mmu_conf.max_64k_pages_remapped;
    const int free = look_at_free_memory();
    int used = 0, boot_used = 0, tables = 0;
    for (uint32_t i = 0; i < global_mmu_conf.max_L2_tables; i++)
    {
        const struct mmu_L2_page_info *const table = &global_mmu_conf.L2_tables[i];
        tables += table->L2_table && !table->in_use;
        for (int k = 0; k < 16 && table->in_use; k++)
        {
            const uintptr_t page = (uintptr_t)table->phys_mem[k];
            const int from_boot = page >= boot && page < boot_end;
            boot_used += page && from_boot;
            used += page && !from_boot;
        }
    }
    note("  memory, %s: free %d (least %d), largest piece %d (least %d), malloc %d, pages %d of %d, boot pages %d of %d, free tables %d, patches %d\n", when,
        free, least_free, piece, least_piece, GetFreeMemForMalloc(), used, (int)global_mmu_conf.runtime_64k_pages, boot_used,
        (int)global_mmu_conf.max_64k_pages_remapped, tables, num_patches);
    least_free = least_piece = INT32_MAX;
}

/* The stack of our task. Canon has hardly a piece of this size left in the live view, so it is ours */
#define STACK_MARK 0x19980218u              /* as DryOS marks a stack that nobody has used */
static uint32_t stack[0x1000 / 4] __attribute__((aligned(8)));

static int stack_never_used(void)
{
    uint32_t words = 0;
    while (words < LENGTH(stack) && stack[words] == STACK_MARK)
        words++;
    return 4 * words;
}

/* ---- is all as the waveform needs it? ---- */

static int is_on(const char *setting)
{
    const struct config_var *var = module_get_config_var(setting);
    return var && *var->value;
}

/* Width or height of the live picture. Canon has it in strips: first, each between, last, number of the last */
static uint32_t live_picture_size(uint32_t at)
{
    const uint32_t last = word(at + 12);
    return word(at + 8) + (last ? word(at) + word(at + 4) * (last - 1) : 0);
}

/* What speaks against the unit itself, also for the next live view. 0: nothing */
static const char *setting_in_the_way(void)
{
    if (!is_movie_mode())
        return "not in movie mode";
    /* These two only because nobody has tried them together with the waveform. To try RAW video, remove its lines. Not recommended: it needs much
     * memory and time. With open gate, and RAW video of its size, that is not enough: the live picture has more lines then. obstacle() and
     * next_size_is_other() refuse every other size than Full HD, and so does the hook with each size that is not in CINE_SIZES of the camera's
     * header. The unit is prepared for those sizes only, and a wrong width stops the camera: leave these checks as they are */
    if (is_on("crmraw.on"))
        return "RAW video is on";
    if (is_on("opengate.mode"))
        return "open gate is on";

    return video_mode_fps < 24 || video_mode_fps > 30 ? "not 24p, 25p or 30p" : 0;
}

/* Is it known already that the next live view has another size? cine_waveform_open_driver.c reads the same word in the hook, and knows more sizes */
static int next_size_is_other(void)
{
    const uint32_t record = word(CINE_PICTURE), lines = cine_pointer_is_valid(record, 0xE8) ? word(record + 0xE4) : 0;
    return lines && lines != 1080;
}

/* What the user has to change before a waveform can come. 0: nothing. HDMI: the diagram is made for the rear screen and the viewfinder only */
static const char *lasting_obstacle(void)
{
    const char *const setting = setting_in_the_way();
    return setting ? setting : cine_has_external_display() ? cine_reason_text(CINE_CABLE) : next_size_is_other() ? "not Full HD" : 0;
}

/* What speaks against a diagram over the picture now. 0: nothing. A normal clip is no obstacle: cine_view_check() knows when one is too much */
static const char *obstacle(void)
{
    const char *const lasting = lasting_obstacle();
    if (lasting)
        return lasting;
    if (gui_menu_shown() || CURRENT_GUI_MODE)
        return "a menu or playback is open";
    if (word(CINE_DISPLAY) && word(CINE_POSTURE) == 1)
        return "the camera is held upright: Canon's histogram is on the left side then";
    const struct cine_camera camera = { .movie = 1, .live = lv != 0, .idle = lv && liveview_display_idle() };
    const uint32_t why = cine_view_check(&camera);
    if (why)
        return cine_reason_text(why);
    return live_picture_size(CINE_PICTURE_NOW + 16) != 1080 ? "not Full HD" : 0;
}

/* ---- the memory of the maps ---- */

#define BLOCK 0x2000u
static const uint32_t watched[2] = CINE_MEMORY;
static uint32_t sums[80];

static int is_map(uint32_t address)
{
    for (uint32_t map = 0; map < CINE_MAPS_MANY; map++)
        if (address >= CINE_WINDOW_2 + MAP_LOW(map) && address < CINE_WINDOW_2 + MAP_LOW(map) + 0x14000)
            return 1;
    return 0;
}

/* Looks at all of it once. first: only notes the sums. beside: leaves out the maps. How many blocks have changed */
static int look_at_memory(int first, int beside)
{
    int changed = 0;
    uint32_t where = 0;
    for (uint32_t at = watched[0], n = 0; at < watched[1] && n < LENGTH(sums); at += BLOCK, n++)
    {
        if (beside && is_map(at))
            continue;
        uint32_t sum = 0xFFFFFFFF;
        for (uint32_t i = 0; i < BLOCK; i += 4)
            sum = cine_crc32_word_add(sum, word(at + i));
        if (!first && sum != sums[n] && !changed++)
            where = at;
        sums[n] = sum;
        if (n % 8 == 7)
            msleep(10);
    }
    if (changed)
        note("  memory of the maps: %d blocks changed, the first at %x\n", changed, where);
    return changed;
}

static int cine_is_loaded(void)
{
    for (int i = module_get_next_loaded(-1); i >= 0; i = module_get_next_loaded(i))
        if (streq(module_get_name(i), "cine"))
            return 1;
    return 0;
}

static int check_begun, checked;            /* the camera is as we know it: found out once, not again for each On */
static const char *check_failed;            /* why not. The next On looks again */

/* Is Canon's program the known one, and does nobody use the memory of the maps for 5 seconds of live view? Only reads, so also while the row is Off.
 * A menu interrupts it, but what is written meanwhile is seen after it */
static void check_step(void)
{
    static int last, watched_ms;
    if (checked || check_failed || RECORDING || cine_camera_is_busy() || obstacle())
        last = 0;
    else if (!check_begun)
    {
        note("is Canon's program the known one?\n");
        check_failed = cine_is_loaded() ? "the module cine is on, switch it off first" : cine_canon_is_known() ? 0 : cine_reason_text(CINE_OTHER_PROGRAM);
        note(check_failed ? "  no: %s, the first difference: %x\n" : "does Canon use the memory of the maps? 5 seconds\n", check_failed,
            check_failed ? cine_program_difference() : 0);
        check_begun = !check_failed;
        watched_ms = 0;
        if (check_begun)
            look_at_memory(1, 0);
    }
    else if (!last || since(last) >= 250)
    {
        watched_ms += last ? since(last) : 0;
        last = get_ms_clock() | 1;
        check_failed = look_at_memory(0, 0) ? cine_reason_text(CINE_MEMORY_TAKEN) : 0;
        checked = watched_ms >= 5000 && !check_failed;
        if (checked)
            note("%d s: the camera is checked, all good\n", get_ms_clock() / 1000);
    }
}

/* ---- the first opening is judged ---- */

static int judged;                          /* GOOD or BAD is in the log */
static struct { uint32_t maps, pictures, drawings, drawing, longest; } counted;    /* since the last line of the log about them */

static struct { uint32_t calls, looked, bad, sum, least, lit, foreign, bands[4]; } maps;

/* cine_waveform_driver.c calls this with each finished map before the scale is drawn into it. In cine it draws a brighter trace; here it looks at
 * the map, once in a second, until the first opening is judged.
 *
 * A cell has 10 bits: its quarter of the line, and above it one count for each 16 points of the picture, at most 254. A map has 128 lines of 512
 * cells, the brightest line first. So all cells together are a sixteenth of the picture, less what was rounded off */
void cine_scopes_trace_draw(uint32_t choice, volatile uint32_t *map, const volatile uint32_t *before)
{
    const uint32_t most = 2048 * 1080 / 16;
    uint32_t sum = 0, lit = 0, foreign = 0, have = 0, bands[4] = { 0 };
    uint64_t bits = 0;
    if (judged || maps.calls++ % 20)
        return;
    for (uint32_t cell = 0; cell < 512 * 128; cell++)
    {
        if (have < 10)
        {
            bits |= (uint64_t)*map++ << have;
            have += 32;
        }
        const uint32_t count = bits >> 2 & 0xFF;
        foreign += (bits & 3) != (cell >> 7 & 3);
        bits >>= 10;
        have -= 10;
        sum += count;
        lit += count != 0;
        bands[cell / 512 / 32] += count;
    }
    maps.looked++;
    maps.bad += foreign || sum > most || sum < most / 2;
    maps.sum = sum;
    maps.least = maps.least && maps.least < sum ? maps.least : sum;
    maps.lit = lit;
    maps.foreign += foreign;
    memcpy(maps.bands, bands, sizeof(bands));
}

static void judge(void)
{
    const char *why = 0;
    note("  %d maps for %d live pictures. %d maps looked at, %d not plausible: sum %d (least %d) of 138240, %d cells lit, %d wrong, bright to dark %d %d %d %d\n",
        counted.maps, counted.pictures, maps.looked, maps.bad, maps.sum, maps.least, maps.lit, maps.foreign, maps.bands[0], maps.bands[1], maps.bands[2],
        maps.bands[3]);
    /* Three pictures between two looks are not seen, so a few more maps than pictures are no fault */
    if (counted.maps + 2 < counted.pictures || counted.maps > counted.pictures + counted.pictures / 50 + 2)
        why = "not one map for each live picture";
    else if (maps.bad || !maps.looked)
        why = "the maps are not plausible";
    else if (look_at_memory(0, 1))
        why = "memory beside the maps has changed";
    note(why ? "BAD (%s)\n" : "GOOD\n", why);
    judged = 1;
}

/* ---- the opening ---- */

static volatile int on;                     /* the row in the menu. Not kept: after a freeze the camera starts with Off */
static int patched, tries;
static const char *gave_up;                 /* why, until the row is switched on again */

static const char coming[] = "comes in a few seconds";
static const char *said;                    /* on the screen last. Each text once, until the waveform was there */
static int box_is_there;
static void say(const char *text)
{
    static char lines[80];
    if (text == said || RECORDING || cine_camera_is_busy())
        return;
    said = text;
    box_is_there = 1;
    snprintf(lines, sizeof(lines), "%s", text);
    int at = strlen(lines) > 38 ? 38 : 0;   /* so much has room beside the edge of the screen */
    while (at && lines[at] != ' ')
        at--;
    if (at)
        lines[at] = '\n';
    NotifyBox(3000, "HW Waveform:\n%s", lines);
}

static void give_up(const char *why)
{
    note(judged ? "gives up (%s)\n" : patched ? "BAD (%s)\n" : "NOT CHECKED (%s)\n", why);
    gave_up = why;
    judged = 1;
    tries = 0;                              /* now for the way back */
}

static int held_since;
/* A menu holds the live view off for so long, so nothing of the old one is still at work */
static int is_held_for(int ms)
{
    if (!cine_hooks_live_view_is_held())
        held_since = 0;
    else if (!held_since)
        held_since = get_ms_clock() | 1;
    return held_since && since(held_since) >= ms;
}

static int unit_is_closed(void) { return !cine_unit_is_open() && !word(CINE_UNIT + 0x20) && !word(CINE_MAP_RECEIVER); }

static const char not_stopped[] = "the live view was not stopped";      /* not now, but the next try can be good */

static const uint32_t places[3] = { CINE_LIST_WORD, CINE_HOOK, CINE_HOOK + 4 };
static uint32_t canons[3], ours[3];         /* the words there before and after */

/* 0: they are in */
static const char *put_patches_in(void)
{
    if (patched)
        return 0;
    /* cine's own code below reserves the pages too. They are there then, so it takes nothing: this only parts the two in the log */
    struct patch patches[3] = { 0 };
    for (int i = 0; i < 3; i++)
    {
        patches[i].addr = (uint8_t *)(uintptr_t)places[i];
        canons[i] = word(places[i]);
    }
    /* The look at the camera can be long ago. After an opening the maps are ours, so then these are only new sums for judge() */
    if (look_at_memory(cine_opening.given != 0, 0))
        return check_failed = cine_reason_text(CINE_MEMORY_TAKEN);
    note_memory("before the reservation");
    mmu_reserve_pages_for_patches(patches, 3);
    note_memory("after the reservation");
    note("  3 patches go in\n");
    const uint32_t why = cine_hooks_waveform_apply();
    patched = why == CINE_FINE;
    for (int i = 0; i < 3; i++)
        ours[i] = word(places[i]);
    if (cine_refused.step)
        note("  refused: step %d, error %x, at %x\n", cine_refused.step, cine_refused.error, cine_refused.address);
    cine_refused.step = 0;
    if (patched)
        note_memory("patches in");
    held_since = 0;                         /* the next try after half a second */
    return !why ? 0 : why == CINE_NEXT_LIVE_VIEW ? not_stopped : cine_reason_text(why);
}

/* All three or none: the second core stands still meanwhile, so nobody runs half of the hook. 0: they are out. Magic Lantern gives their pages back
 * by itself, when nothing has changed for a while */
static void take_patches_out(void)
{
    struct patch patches[3];
    int error = 0, stopped = 0, foreign = 0;
    for (int i = 0; i < 3; i++)
        patches[i] = (struct patch) { .addr = (uint8_t *)(uintptr_t)places[i], .old_value = canons[i], .new_value = ours[i], .size = 4, .is_instruction = i > 0 };
    const uint32_t before = cli();
    const uint64_t from = get_us_clock();
    const int free = cine_hooks_live_view_is_held() && unit_is_closed();
    for (int i = 0; i < 3; i++)             /* Canon's word: it is out since the last try */
        foreign |= word(places[i]) != ours[i] && word(places[i]) != canons[i];
    if (free && !foreign)
    {
        error = stop_cpu1_for_patches(patches, 3, 20000, &stopped);
        for (int i = 0; i < 3 && !error; i++)
            if (word(places[i]) == ours[i])
                error = unpatch_memory(places[i]);
        if (stopped)
            let_cpu1_go_on_after_patches();
        patched = error != 0;
    }
    const int took = get_us_clock() - from;
    sei(before);
    held_since = 0;
    note(patched ? "  patches still in after %d us: unit closed %d, error %x, changed by somebody else %d\n" : "  3 patches are out, interrupts off for %d us\n",
        took, unit_is_closed(), error, foreign);
    if (!patched)
        note_memory("patches out");
}

static int waits_since;                     /* the live view is free, and the waveform is not there */
static int waits_for(int ms) { return waits_since && since(waits_since) >= ms; }

static volatile int stop_is_over;
static int is_stop_over(void) { return stop_is_over; }

static void follow_unit(int show);

/* Only when no menu has held the live view off: it stops for a moment, as Magic Lantern's own features do it. 0: the patches are in */
static const char *stop_and_put_patches_in(void)
{
    const char *why = not_stopped;
    note("  the live view stops\n");
    say(coming);
    stop_is_over = held_since = 0;
    if (lv_stop_request("cine_micro", is_stop_over, 4000))
        for (int start = get_ms_clock(); why == not_stopped && since(start) < 8000; msleep(TICK_MS))
        {
            if (patched)
                follow_unit(0);             /* cine's code lets go of the unit too */
            if (is_held_for(500))
                why = put_patches_in();
        }
    cine_opening.wanted = !why;
    stop_is_over = 1;
    note(why ? "  the live view comes back\n" : "  the live view comes back, done\n");
    for (int start = get_ms_clock(); (!lv || CURRENT_GUI_MODE) && since(start) < 5000;)
        msleep(TICK_MS);
    waits_since = 0;
    return why;
}

/* What has to be so right before the patches go in. 0: go on */
static const char *refusal(void)
{
    const int least = 2304 * 1024;          /* 2 MB, as much as RAW video keeps free, and what the patches take */
    return card_refused ? "the card takes no log" : patched ? 0 : GetFreeMemForAllocateMemory() < least ? "less than 2.3 MB of memory free" :
        num_patches + 3 > MAX_PATCHES ? "fewer than 3 patches are free" : 0;
}

static void note_opening(void)
{
    note("  opening %d of %d, condition %d, value %x, core %d, words", cine_opening.given, cine_opening.answered, cine_opening.condition,
        cine_opening.value, cine_opening.core);
    for (int i = 0; i < CINE_LOG_WORDS; i++)
        note(" %x", cine_opening.log[i]);
    note("\n  path %x %x %x, unit %x %x\n", word(CINE_PATH), word(CINE_PATH + 8), word(CINE_PATH + 0x58), word(CINE_UNIT), word(CINE_UNIT + 0x20));
}

/* Another stop helps only when the live view was not asked, or something was in the way for a moment */
static int is_worth_a_stop(void)
{
    return cine_opening.answered == cine_opening.given || cine_opening.why == CINE_NOT_WANTED || cine_opening.why == CINE_BUSY;
}

/* Why is the waveform not there, though nothing is in its way? */
static const char *whats_wrong(void)
{
    if (cine_unit_is_open())
        return cine_waveform_state.why ? cine_reason_text(cine_waveform_state.why) : "the unit is open, but no map was seen";
    if (cine_opening.answered != cine_opening.given)
        return cine_reason_text(cine_opening.why);
    return patched ? "the unit is not open" : "nothing is in the way";
}

/* For the log, when nothing is in the way. For the other display cine stops the unit and sets it up anew, which takes a few pictures */
static const char *what_happens(void)
{
    static const char *const texts[2][2] = { { "the unit is set up for the rear screen", "the unit is set up for the viewfinder" },
        { "the waveform is on the rear screen", "the waveform is in the viewfinder" } };
    const int shown = cine_waveform_state.shown != 0;
    return shown || (cine_unit_is_open() && !cine_waveform_state.why) ? texts[shown][word(CINE_DISPLAY) != 0] : whats_wrong();
}

/* ---- one step ---- */

/* Puts Canon's histogram out of reach: the large one ends at 180 of 480 parts of the height of the rear screen, and a diagram of this size would
 * begin above that. The user of cine can move it by a finger, and this is the same place in the same words. In the viewfinder it is free anyway */
static void place_below_histogram(void)
{
    static const uint16_t margins[] = { CINE_REAR_MARGINS };
    const uint32_t x = margins[0] + 256, y = CINE_REAR_HEIGHT * 180 / 480 + 8 + 128;
    cine_position[CINE_MOVES_WAVEFORM] = x / 4 | (y + 3) / 4 << 8;
}

/* One line for each change, at most 20 in a minute */
static int changes;
static void note_change(const char *now)
{
    static const char *last;
    if (now == last || changes >= 20)
        return;
    last = now;
    changes++;
    note("%d s: %s\n", get_ms_clock() / 1000, now);
}

/* One step of cine's own code, and what it has counted. show: a diagram may be over the picture */
static void follow_unit(int show)
{
    static const char *const states[] = { "closed", "opened, Canon's first setting passes", "the live view lets go", "ready", "counts", "stops", "fault" };
    static uint32_t state, done, passed, drawn, answered;
    static int shown_at, was_open;
    const struct cine_waveform_state *const unit = &cine_waveform_state;
    if (cine_opening.answered != answered)
    {
        answered = cine_opening.answered;
        if (!judged)
            note_opening();
        if (!was_open && cine_opening.given == cine_opening.answered)
            note_memory("unit open");
        was_open |= cine_opening.given == cine_opening.answered;
    }
    cine_waveform_state.drawing = 0;        /* the longest of this tick then, and a tick draws into one map at most */
    cine_waveform_tick(show, DIAGRAM);
    if (shown_at && unit->state == CINE_COUNTING)
    {
        counted.maps += unit->done - done;
        counted.pictures += unit->passed - passed;
    }
    if (unit->drawn != drawn)
    {
        counted.drawings++;
        counted.drawing += unit->drawing;
        counted.longest = unit->drawing > counted.longest ? unit->drawing : counted.longest;
    }
    done = unit->done;
    passed = unit->passed;
    drawn = unit->drawn;
    if (unit->state != state && !judged)    /* on the card before the calls of this state */
        note("  unit: %s\n", states[unit->state]);
    state = unit->state;
    if (!unit->shown)
        shown_at = 0;
    else if (!shown_at)
    {
        shown_at = get_ms_clock() | 1;
        cine_waveform_state.shortest = cine_waveform_state.longest = 0;
        if (!judged)
        {
            memset(&counted, 0, sizeof(counted));
            memset(&maps, 0, sizeof(maps));
        }
    }
    else if (since(shown_at) >= SURE_MS)
    {
        tries = 0;
        if (!judged)
            judge();
    }
}

static void note_maps(void)
{
    static int lines;
    note("%d s: %d maps for %d live pictures, gap %d to %d us, drawing %d us, longest %d, interrupts off at most %d (page) and %d us (patches), stack never used %d of %d\n",
        get_ms_clock() / 1000, counted.maps, counted.pictures, cine_waveform_state.shortest, cine_waveform_state.longest,
        counted.drawings ? counted.drawing / counted.drawings : 0, counted.longest, mmu_patch_max_irqoff_us, patch_max_irqoff_us, stack_never_used(),
        (int)sizeof(stack));
    memset(&counted, 0, sizeof(counted));
    cine_waveform_state.shortest = cine_waveform_state.longest = 0;
    if (lines++ % 5 == 0)
        note_memory(on ? "waveform on" : "the row is off");
}

/* With RAW video or open gate the unit stays closed, and the log gets what decides whether that is needed: how much memory is free, and whether
 * somebody writes where the maps would be. Nothing is read there during a clip */
static void watch_only(int active, int minute)
{
    static const char *mode;
    static int clip;
    const char *const now = !active || !is_movie_mode() || cine_has_external_display() ? 0 : is_on("crmraw.on") ? is_on("opengate.mode") ? "RAW and open gate on" : "RAW on" : is_on("opengate.mode") ? "open gate on" : 0;
    const int busy = RECORDING || cine_camera_is_busy();
    if (!unit_is_closed())
    {
        mode = 0;                           /* our own maps are there now: new sums after them */
        return;
    }
    if (now != mode && !busy)
    {
        mode = now;
        if (now)
        {
            note_memory(now);
            look_at_memory(1, 0);
        }
    }
    if (!mode)
        return;
    clip |= busy;
    if (busy || (!minute && !clip))
        return;
    note_memory(mode);
    if (!look_at_memory(0, 0))
        note("  memory of the maps: untouched%s\n", clip ? " after a clip" : "");
    clip = 0;
}

/* On: the patches go in as soon as a menu holds the live view off, and the unit opens when the menu closes */
static void open_step(void)
{
    const char *const why = obstacle(), *const lasting = lasting_obstacle();
    const int open = cine_unit_is_open(), in_menu = !patched && !lasting && is_held_for(500);
    /* A setting changes in a menu, so this is right before the next live view asks. A size that comes later meets the hook's own list of sizes */
    cine_opening.wanted = patched && !lasting;
    note_change(why ? why : what_happens());
    const char *stop = patched && is_held_for(500) && !unit_is_closed() ? "the unit did not close with the live view" : check_failed;
    if (!stop)
    {
        if (!checked || RECORDING || cine_camera_is_busy() || (patched && !open && !is_worth_a_stop()) ||
            (!in_menu && (why || !waits_for(open ? FIRST_MAP_MS : patched ? NO_ANSWER_MS : FREE_MS))))
            return;
        stop = tries == TRIES ? patched ? whats_wrong() : not_stopped : refusal();
        if (!stop && tries++ < TRIES)
            stop = in_menu ? put_patches_in() : stop_and_put_patches_in();
        if (stop == not_stopped && tries < TRIES)
            return;                         /* the next try can be good */
    }
    if (stop)
        give_up(stop);
}

/* Off, or given up: the patches go out as soon as a menu holds the live view off. Until then the hook opens nothing, so the picture need not stop */
static void put_back_step(void)
{
    cine_opening.wanted = 0;
    if (patched && tries < 2 * TRIES && is_held_for(500) && !RECORDING && !cine_camera_is_busy())
    {
        tries++;
        take_patches_out();
    }
}

/* The user is told when it takes longer than a second, or why nothing comes. The log gets how long it took */
static void tell_step(int on_at)
{
    const char *const lasting = gave_up ? gave_up : lasting_obstacle();
    if (cine_waveform_state.shown)
        said = 0;
    if (cine_waveform_state.shown && waits_since && changes < 20)
        note("  the first map %d ms after the live view was free, %d ms after switching on\n", since(waits_since), since(on_at));
    else if (!cine_waveform_state.shown && waits_for(1000))
        say(lasting ? lasting : patched && !cine_unit_is_open() && !is_worth_a_stop() ? whats_wrong() : coming);
}

static void step_of_task(void)
{
    static int was_on, on_at, last_minute, last_second, last_given;
    const int is_on_now = on;
    is_held_for(0);                         /* it counts while the row is off too, so the patches go in at once */
    if (is_on_now != was_on)
    {
        was_on = is_on_now;
        note(!is_on_now && !judged ? "%d s: switched %s\nNOT CHECKED (no 10 seconds with the waveform)\n" : "%d s: switched %s\n", get_ms_clock() / 1000,
            is_on_now ? "on" : "off");
        on_at = get_ms_clock();
        if (check_failed)
            check_begun = checked = 0;
        gave_up = said = check_failed = 0;
        judged = tries = 0;
    }
    /* No line in a clip, the card is not ours then: the first one after it is about all of it */
    const int busy = RECORDING || cine_camera_is_busy(), minute = since(last_minute) >= 60000 && !busy;
    if (busy && box_is_there)
        NotifyBoxHide();                    /* nothing of ours over a clip */
    box_is_there &= !busy;
    const int in_the_way = obstacle() != 0;
    if (patched)
        follow_unit(is_on_now && !gave_up && !in_the_way);
    /* Something that the user has to change is told, but what goes away by itself is not */
    const int is_free = lv && !gui_menu_shown() && !CURRENT_GUI_MODE && !busy && is_movie_mode() && (!in_the_way || lasting_obstacle());
    if (is_on_now && is_free)
        tell_step(on_at);
    waits_since = !is_free || cine_waveform_state.shown ? 0 : waits_since ? waits_since : (int)get_ms_clock() | 1;
    if (since(last_second) >= 1000)
    {
        const int given = mmu_release_stats.pages_released + mmu_release_stats.blocks_freed;
        last_second = get_ms_clock();
        look_at_free_memory();
        if (given != last_given && cine_opening.asked)
            note_memory("pages were given back");
        last_given = given;
    }
    if (minute)
    {
        last_minute = get_ms_clock();
        changes = 0;
        if (counted.pictures)
            note_maps();
    }
    check_step();
    watch_only(is_on_now, minute);
    save_log();
    if (is_on_now && !gave_up)
        open_step();
    else
        put_back_step();
}

/* What the menu says below the row */
static const char ready[] = "ready", checking[] = "checking the camera: a few seconds, when the menu is closed";
static const char *row_says(void)
{
    const char *const why = on && gave_up ? gave_up : check_failed ? check_failed : lasting_obstacle();
    return why ? why : refusal() ? refusal() : checked ? ready : checking;
}

static void mark_stack(void)
{
    for (uint32_t i = 0; i < LENGTH(stack); i++)
        stack[i] = STACK_MARK;
}

static void begin(void)
{
    uint32_t size;
    if (FIO_GetFileSize(LOG_FILE, &size) == 0 && size > 10 * LOG_MOST)
        FIO_RemoveFile(LOG_FILE);
    note("\ncine_micro, the small version of cine: only the waveform. EOS %s %s\n", CINE_CAMERA, CINE_FIRMWARE);
    note_memory("module starts, the row is off");
    place_below_histogram();
}

/* ---- names that the files of cine want of parts that are not here ---- */

/* No histogram and no CIE diagram, the processor draws nothing */
struct cine_drawn cine_drawn;

/* No false color, markers and playback: their changes in Canon's program are never made, and nobody calls these */
uint32_t __attribute__((used)) cine_false_color_unit_override(uint32_t display, uint32_t on, uint32_t from) { return on; }
void __attribute__((used)) cine_markers_list_replace(uint32_t list[2]) { }
uint32_t *cine_picture_lines_copy(uint32_t low, uint32_t high, uint32_t bytes) { return 0; }

#ifndef CINE_ON_PC
static MENU_UPDATE_FUNC(row_update)
{
    const char *const says = row_says();
    MENU_SET_WARNING(says == ready || says == checking ? MENU_WARN_INFO : MENU_WARN_NOT_WORKING, "%s", says);
}

static struct menu_entry row[] = {
    {
        .name   = "HW Waveform (cine micro)",      /* zebra.c keeps the place below its own row Waveform for this name */
        .priv   = (int *)&on,
        .max    = 1,
        .update = row_update,
        .help   = "Test: waveform of the camera's chip, on the left side.",
        .help2  = "Movie mode, Full HD, 24p to 30p, no HDMI. Off after a restart.",
    },
};

static void cine_task(void *unused)
{
    msleep(1000);                           /* the other modules are loaded meanwhile */
    begin();
    TASK_LOOP
    {
        step_of_task();
        msleep(TICK_MS);
    }
}

static unsigned int cine_init(void)
{
    if (!is_camera(CINE_CAMERA, CINE_FIRMWARE))
    {
        printf("cine_micro: EOS %s %s only\n", CINE_CAMERA, CINE_FIRMWARE);
        return CBR_RET_ERROR;
    }
    mark_stack();
    menu_add("Overlay", row, COUNT(row));
    const uint32_t task = (uint32_t)task_create_with_stack("cine_micro", 0x1a, stack, sizeof(stack), cine_task, 0);
    return !task || (task & 1) ? CBR_RET_ERROR : 0;
}

MODULE_INFO_START()
    MODULE_INIT(cine_init)
    MODULE_LONGNAME("cine_micro")
MODULE_INFO_END()
#endif
