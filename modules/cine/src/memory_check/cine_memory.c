/* Does Canon use the memory of the maps? Whoever ports the page Cine to another camera has to know it before the unit writes its first map.
 *
 * This only reads: a sum of each block of 8 KB, again and again during Wi-Fi, playback and a clip. One block
 * that changes meanwhile is IN USE, and stays so until the camera is switched off.
 *
 * NO CHANGE SEEN is no proof that the memory belongs to nobody. Not seen are: something that Canon wrote before and only reads (the log says
 * how many blocks hold something at all), a word that is changed and changed back between two looks, and what Canon does in a mode that was
 * not asked for. It is what this camera can tell without a risk, before the unit writes there for the first time.
 *
 * On a camera where the unit has not run yet (no CINE_MEMORY_PROVEN in its header) the page Cine opens it only after NO CHANGE SEEN.
 * That is kept in the settings, for this build and this firmware only; IN USE ends it at once. */
#include "dryos.h"
#include "menu.h"
#include "property.h"
#include "cine_ml.h"
#include "cine_waveform.h"

#ifndef CINE_MEMORY_AT        /* tests/memory_check/test_cine_memory.cc has a memory of its own */
#define CINE_MEMORY_AT(address) ((const volatile uint32_t *)(address))
#endif

#define BLOCK 0x2000u
static const uint32_t range[2] = CINE_MEMORY;     /* first address and the one behind the last, as the processor sees them, not cached */

struct cine_memory cine_memory;
static uint32_t sums[CINE_MEMORY_BLOCKS], next_block;

/* The unit has run on this camera already, so the check is not needed before it */
static int memory_is_proven(void)
{
#ifdef CINE_MEMORY_PROVEN
    return 1;
#else
    return 0;
#endif
}

/* May the maps of the diagrams be written into their memory? Everything that wants a diagram asks this before.
 * Returns CINE_FINE: yes, the unit has run on this camera before, or Memory Check has seen no change with this build. CINE_MEMORY_NOT_SEEN: Memory
 * Check has to run first. CINE_MEMORY_TAKEN: Canon uses this memory. */
uint32_t cine_memory_why_not(void)
{
    const int before = memory_is_proven() || cine_unchanged_build == cine_build_signature();
    return cine_memory.state == CINE_MEMORY_USED ? CINE_MEMORY_TAKEN
        : cine_memory.state == CINE_MEMORY_NO_CHANGE || before ? CINE_FINE : CINE_MEMORY_NOT_SEEN;
}

/* The same in words, for the row Memory Check and the log. */
const char *cine_memory_state_text(void)
{
    const uint32_t why = cine_memory_why_not();
    if (memory_is_proven() && !why && cine_memory.state != CINE_MEMORY_NO_CHANGE)
        return "not needed";
    return why == CINE_MEMORY_TAKEN ? "in use" : why ? "not done yet" : "no change seen";
}

/* How many blocks the memory of the maps has. */
static uint32_t block_count(void) { return MIN((range[1] - range[0]) / BLOCK, CINE_MEMORY_BLOCKS); }

/* Has this block changed since the first look? 1: yes, somebody uses it. */
static int block_is_used(uint32_t block) { return cine_memory.used[block / 32] >> block % 32 & 1; }

/* holds: 1 when not all words are the same */
static uint32_t block_sum(uint32_t block, uint32_t *holds)
{
    const volatile uint32_t *p = CINE_MEMORY_AT(range[0] + block * BLOCK);
    const uint32_t first = p[0];
    uint32_t sum = 0xFFFFFFFF, other = 0;
    for (uint32_t i = 0; i < BLOCK / 4; i++)
    {
        const uint32_t w = p[i];
        other |= w ^ first;
        sum = cine_crc32_word_add(sum, w);
    }
    *holds = other != 0;
    return sum;
}

/* 64 KB in one go, then the other tasks: a whole look takes about a second. How many blocks it was */
static uint32_t check_blocks(int first)
{
    for (uint32_t i = 0; i < 8; i++)
    {
        uint32_t holds;
        const uint32_t sum = block_sum(next_block, &holds);
        if (first)
            cine_memory.holds += holds;
        else if (sum != sums[next_block] && !block_is_used(next_block))
        {
            cine_memory.used[next_block / 32] |= 1u << next_block % 32;
            cine_memory.changed++;
        }
        sums[next_block] = sum;
        if (++next_block == block_count())
        {
            next_block = 0;
            cine_memory.looks++;
            return i + 1;
        }
    }
    return 8;
}

/* Looks at every block once, with pauses for the other tasks. first: 1, only notes the sums. 0, compares them with those of before. */
static void check_all_blocks(int first)
{
    const uint32_t looks = cine_memory.looks;
    next_block = 0;
    while (cine_memory.looks == looks)
    {
        check_blocks(first);
        msleep(20);
    }
}

/* Is the camera in playback now? */
static int is_playback(void) { return CURRENT_GUI_MODE == GUIMODE_PLAY; }

/* Is a clip being recorded? */
static int is_clip(void)     { return RECORDING != 0; }

/* Is Canon's menu open, and not Magic Lantern's? Wi-Fi is used from there. */
static int is_canon_menu(void)     { return CURRENT_GUI_MODE == GUIMODE_MENU && !gui_menu_shown(); }

/* Is the live picture there, without a menu, playback or a clip? */
static int is_live_view(void)     { return lv && !CURRENT_GUI_MODE && !RECORDING; }

/* The seconds belong to what was asked for, not to the way there. Whether Wi-Fi really ran is not seen here, only Canon's menu: that is what
 * host->sure() asks the user */
#define GAP_MOST 500        /* the task was not there for longer than that: nobody knows what the camera did, so the visit begins anew */
#define BACK_MS 1000
static const struct { const char *name, *text; int (*now)(void); int ms, limit; } asked[CINE_MEMORY_ASKS] =
{
    /* first what only the user can do, then nobody has to wait for them */
    { "Canon's menu", "Canon's menu opens: connect with Wi-Fi there, then come back here", is_canon_menu, 5000, 300000 },
    { "playback",     "Playback. Please do not touch",                 is_playback, 2000, 120000 },
    { "clip",         "A short clip. Please do not touch",             is_clip,     3000, 120000 },
};
static const char *const missing[CINE_MEMORY_ASKS] = { "No Canon menu for Wi-Fi was seen.", "No playback was seen.", "No clip was seen." };

/* Writes into the log which addresses have changed, blocks beside each other as one range. */
static void log_ranges(const struct cine_memory_host *host)
{
    for (uint32_t i = 0; i < block_count(); i++)
        if (block_is_used(i) && (!i || !block_is_used(i - 1)))
        {
            uint32_t end = i;
            while (end < block_count() && block_is_used(end))
                end++;
            host->note("  written by the camera: %x to %x\n", range[0] + i * BLOCK, range[0] + end * BLOCK);
        }
}

/* Counts how long the camera has been where the check wants it: in Canon's menu, in playback, or in a clip. One call for each look. It only
 * calculates.
 * visit: what was counted so far. now: the clock in ms. there: 1, the camera is there now. free_view: 1, the live picture is there again. ms,
 * looks: so long it has to be there, and so many blocks have to be looked at meanwhile.
 * Afterwards visit->done says that it was long enough, and visit->back for how many ms the live picture has been there since. */
void cine_memory_visit_advance(struct cine_visit *visit, int now, int there, int free_view, int ms, uint32_t looks)
{
    const int gap = now - visit->last;
    visit->last = now;
    if (!there || gap > GAP_MOST)
        visit->there = visit->seen = 0;
    else if (!visit->there)
    {
        visit->there = 1;
        visit->looked = 0;
    }
    else
        visit->seen += gap;
    visit->longest = MAX(visit->longest, visit->seen);
    visit->done |= visit->seen >= ms && visit->looked >= looks;
    visit->back = visit->done && free_view && gap <= GAP_MOST ? visit->back + gap : 0;
}

/* One visit that is long enough, with a look at every block in it, then a second of live view. After a change it only waits until the live
 * view is there and the camera has written its clip, for the log goes to the same card. 0, or why it ended */
static const char *wait_for_visit(const struct cine_memory_host *host, int i)
{
    struct cine_memory *m = &cine_memory;
    const int start = get_ms_clock();
    struct cine_visit visit = { .last = start };
    const char *why = 0;
    if (host->help)
        host->help(i);
    while (!why)
    {
        const int now = get_ms_clock(), free_view = is_live_view() && !cine_camera_is_busy();
        cine_memory_visit_advance(&visit, now, asked[i].now(), free_view, asked[i].ms, block_count());
        if (m->changed ? free_view : visit.back >= BACK_MS)
            break;
        if (is_live_view())
            host->say(m->changed ? "Wait" : asked[i].text);
        visit.looked += check_blocks(0);
        msleep(100);
        if ((host->ended && host->ended()) || now - start > asked[i].limit)
            why = missing[i];
    }
    host->note("  %s: %d s\n", asked[i].name, visit.longest / 1000);
    if (!why && !m->changed && host->sure && !host->sure(i))
        why = "Wi-Fi was not connected.";
    return why;
}

/* The whole Memory Check without its texts and buttons: notes the sums, waits for Canon's menu, playback and a clip, and compares. It only reads
 * this memory.
 * host: the functions that show a text, write the log and press the buttons.
 * Returns 0: no change was seen, and that is kept for this build. Otherwise why there is no such answer, in words for the user. */
const char *cine_memory_watch_changes(const struct cine_memory_host *host)
{
    struct cine_memory *m = &cine_memory;
    if (m->state == CINE_MEMORY_NO_CHANGE)
    {
        host->note("memory: NO CHANGE SEEN, before in this start; %d of %d blocks hold something\n", m->holds, block_count());
        return 0;
    }
    const int was_used = m->state == CINE_MEMORY_USED;
    if (memory_is_proven() && !was_used)
        m->looks = 0;                       /* the unit may have written its maps since the last time */
    if (!was_used && m->looks)              /* the last time was not ended: what changed since then counts too */
        check_all_blocks(0);
    else if (!was_used)
    {
        memset(m, 0, sizeof(*m));
        check_all_blocks(1);
        host->note("memory %x to %x: %d blocks of 8 KB, %d hold something\n", range[0], range[1], block_count(), m->holds);
    }
    const char *why = 0;
    for (int i = 0; i < CINE_MEMORY_ASKS && !m->changed && !why; i++)
        why = wait_for_visit(host, i);
    if (!was_used)
        check_all_blocks(0);
    if (m->changed)
    {
        m->state = CINE_MEMORY_USED;
        cine_unchanged_build = 0;
        host->note("memory: IN USE, %d of %d blocks, %d looks\n", m->changed, block_count(), m->looks);
        log_ranges(host);
        return "Memory IN USE by the camera. Send the log.";
    }
    host->note(why ? "memory: not known, %d looks\n" : "memory: NO CHANGE SEEN, %d looks\n", m->looks);
    if (!why)
    {
        host->note("  that is no proof that the memory belongs to nobody: %d of %d blocks hold something\n", m->holds, block_count());
        m->state = CINE_MEMORY_NO_CHANGE;
        cine_unchanged_build = cine_build_signature();
    }
    return why;
}
