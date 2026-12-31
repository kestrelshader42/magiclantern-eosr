/* The made-up camera for test_cine_micro.py: a clock, a live view that Magic Lantern can stop, Canon's program as bytes, the waveform unit and its
 * layer of the display. The files of cine work on it unchanged. It notes in "fault" what would stop or harm a real camera. */
#include "../src/cine.c"
#include <stdlib.h>

/* What a test can set */
int movie = 1, menu, raw_on, open_gate_on, cine_on, free_memory = 4000 * 1024, no_card, no_stops, patch_answers, patch_answer, unpatch_errors, lv = 1, video_mode_fps = 25;
int unit_stays_shut, unit_counts = 1, map_is_flat, half_maps, unit_stays_open, memory_changes, picture_ms = 40, num_patches = 9;
int recording, stays_busy, writes_beside, pages_there = 8, live_view_takes = 500000, opening_takes = 3000, stack_used = 1000;
/* What it can read */
int openings, calls_made, patches_in, interrupts_off, layer_on, shows, layer_x, layer_y;
char fault[200], card[60000];
char box[200];                              /* what Magic Lantern's message box has shown last */
int boxes, box_until;
uint32_t rom_changes, patch_max_irqoff_us, mmu_patch_max_irqoff_us;
struct mmu_release_stats mmu_release_stats;
static struct mmu_L2_page_info tables[16];
struct mmu_config global_mmu_conf = { 16, tables, 1, (uint8_t *)0x10000 };

static uint32_t low[0x200000 / 4], maps_memory[0x82000 / 4], timer_us;
static uint8_t *rom;            /* 0xE0000000 to 0xE1000000 */
static int recording_since, now = 1000, on_core, alone, cpu1_stopped, last_picture, last_patch, block, held, stop_ends, no_stop_before;
static int (*stop_done)(void);
static uint32_t map_low;
static void (*on_map)(uint32_t);
#define PARAMETERS 0x00100000u
#define PICTURE    0x00101000u
#define USERS(unit)     (CINE_UNIT_USERS + 4 * (unit))
#define HANDLER(number) (CINE_INTERRUPTS + 8 * (number))
#define CORES(number)   (CINE_INTERRUPTS + 0x1600 + 4 * ((number) / 16))

static void harm(const char *what)
{
    if (!fault[0])
        snprintf(fault, sizeof(fault), "%s", what);
}

uint32_t *word_at(uint32_t address)
{
    static uint32_t zero;
    if (address == CINE_MICROSECONDS)      /* it counts down, and each look takes a moment */
        return timer_us--, &timer_us;
    if (address >= 0x60060000 && address < 0x600E2000)
        return &maps_memory[(address - 0x60060000) / 4];
    if (address >= 0xE0000000 && address < 0xE1000000)
        return (uint32_t *)(rom + address - 0xE0000000);
    if (address < sizeof(low))
        return &low[address / 4];
    harm("reads an address that is not there");
    return &zero;
}

void set_word(uint32_t address, uint32_t value) { *word_at(address) = value; }
uint32_t get_word(uint32_t address) { return *word_at(address); }

/* ---- Canon's side of the unit ---- */

static int is_open(void) { return get_word(CINE_PATH + 8) >> 25 & 1; }

static void close_live_view(void)
{
    free_memory += lv ? live_view_takes : 0;
    lv = 0;
    set_word(CINE_GUI_MODE, 1);
    if (unit_stays_open)
        return;
    set_word(CINE_PATH + 8, 0);
    set_word(CINE_UNIT + 0x20, 0);
    set_word(CINE_MAP_RECEIVER, 0);
    on_map = 0;
    map_low = 0;
}

static void open_live_view(void)
{
    set_word(PARAMETERS + ENABLED, 0);
    if (get_word(CINE_HOOK) != 0xBF00BF00)
    {
        on_core = 1;
        const uint32_t yes = cine_opening_decide(PARAMETERS, 0, 1);
        on_core = 0;
        set_word(PARAMETERS + ENABLED, yes);
        if (yes)
        {
            if (!openings++)
                free_memory -= opening_takes;
            if (get_word(CINE_LIST_WORD) != (uint32_t)(uintptr_t)cine_lists)
                harm("the unit opens without the right to write");
            set_word(HANDLER(0x1C5), CINE_CLEARED_HANDLER);
            set_word(HANDLER(0x185), CINE_FINISHED_HANDLER);
            set_word(CORES(0x1C5), 2 << 10);
            set_word(CORES(0x185), 2 << 10);
            set_word(CINE_CLEARED_RECEIVER, CINE_CLEARED_CANON);
            if (!unit_stays_shut)
                set_word(CINE_PATH + 8, 1u << 25);
        }
    }
    set_word(CINE_GUI_MODE, 0);
    free_memory -= lv ? 0 : live_view_takes;
    lv = 1;
}

static void count_picture(void)
{
    set_word(CINE_PATH, (get_word(CINE_PATH) + 1) % 3);
    if (stays_busy && is_open())
        set_word(CINE_PATH + 0x58, 0x10);
    if (!is_open() || !map_low || !unit_counts || (half_maps && get_word(CINE_PATH) == 0))
        return;
    /* a picture with all levels: each column has 4320 points on 128 lines, so 33 points a cell and a count of 2 */
    uint64_t bits = 0;
    uint32_t at = 0x60000000 + map_low, have = 0;
    for (uint32_t cell = 0; cell < 512 * 128; cell++)
    {
        bits |= (uint64_t)((map_is_flat ? 7 : 2) << 2 | (cell >> 7 & 3)) << have;
        for (have += 10; have >= 32; have -= 32, bits >>= 32, at += 4)
            set_word(at, (uint32_t)bits);
    }
    if (writes_beside)
        set_word(at, get_word(at) + 1);
    if (on_map)
        on_map(0);
}

static void check_call(void)
{
    calls_made++;
    if (on_core != 1 || !alone)
        harm("a call for the unit that is not alone on core 1");
    if (!is_open())
        harm("a call for a closed unit");
}

static uint32_t core(void) { return on_core; }
static void to_core(uint32_t to) { on_core = to; }
static int others_wait(void) { alone = 1; return 0; }
static int others_go(void) { alone = 0; return 0; }
static void on_done(void (*done)(uint32_t), uint32_t argument) { check_call(); on_map = done; set_word(CINE_MAP_RECEIVER, 1); }
static void takes_words(const uint32_t *words) { check_call(); }
static void takes_matrix(uint32_t unit, const uint32_t *words) { check_call(); }
static void takes_line(uint32_t line) { check_call(); }
static void start(const uint32_t *words)
{
    check_call();
    map_low = words[2];
    if (get_word(PARAMETERS + ENABLED))
        harm("a map while the live view still waits for the unit");
}
static volatile uint32_t *map_window(uint32_t at) { return word_at(CINE_WINDOW_2 + at); }
static int takes_colors(const uint32_t *words) { return 0; }
static int takes_opacity(uint32_t display, uint32_t opacity) { return 0; }
static int show(const uint32_t *words) { layer_on = 1; shows++; layer_x = words[CINE_LAYER_X]; layer_y = words[CINE_LAYER_Y]; return 0; }
static uint32_t hide(uint32_t who, uint32_t layer, uint32_t a, uint32_t b) { layer_on = 0; return 0; }
static uint32_t unhide(uint32_t who, uint32_t layer, uint32_t a, uint32_t b) { return 0; }

/* In place of cine_canon_api.c */
const struct cine_canon cine_canon =
{
    .read = get_word, .write = set_word, .map = map_window, .core = core, .others_wait = others_wait, .others_go = others_go, .to_core = to_core,
    .on_done = on_done, .area = takes_words, .levels = takes_words, .matrix = takes_matrix, .spot = takes_matrix, .line = takes_line, .start = start,
    .colour = takes_colors, .opacity = takes_opacity, .show = show, .hide = { hide, hide }, .unhide = { unhide, unhide },
};
uint32_t cine_canon_is_known(void)
{
    static uint32_t answer;
    if (!answer)
        answer = cine_program_is_known() ? 1 : 2;
    return answer == 1;
}

/* ---- the pages for the patches, as patch_mmu.c hands them out ---- */

#define PAGE(k) ((uint8_t *)0x100000 + 0x10000 * (k))      /* only numbers: nobody reads there */

static struct mmu_L2_page_info *table_of(uint32_t address)
{
    for (int i = 0; i < 16; i++)
        if (tables[i].in_use && tables[i].virt_page_mapped == (address & 0xFFF00000))
            return &tables[i];
    return 0;
}

static int is_page_used(int page)
{
    for (int i = 0; i < 16 * 16; i++)
        if (tables[i / 16].phys_mem[i % 16] == PAGE(page))
            return 1;
    return 0;
}

/* From the start: one patch of Magic Lantern's own in the page it has at the start, and a free table for each other page */
static void memory_at_start(void)
{
    global_mmu_conf.runtime_64k_pages = pages_there;
    for (int i = 0; i <= pages_there; i++)
        tables[i].L2_table = PAGE(100 + i);
    tables[0].in_use = 1;
    tables[0].virt_page_mapped = 0xE0200000;
    tables[0].phys_mem[14] = global_mmu_conf.phys_mem_pages;
}

int mmu_reserve_pages_for_patches(const struct patch *patches, uint32_t count)
{
    int pages = 0, sections = 0;
    if (interrupts_off)
        harm("asks for memory with the interrupts off");
    for (int i = 0; i < count; i++)
    {
        const uint32_t at = (uint32_t)(uintptr_t)patches[i].addr;
        int new_page = 1, new_section = !table_of(at);
        for (int k = 0; k < i; k++)
        {
            new_page &= (uint32_t)(uintptr_t)patches[k].addr >> 16 != at >> 16;
            new_section &= (uint32_t)(uintptr_t)patches[k].addr >> 20 != at >> 20;
        }
        pages += new_page && !(table_of(at) && table_of(at)->phys_mem[at >> 16 & 15]);
        sections += new_section;
    }
    for (int i = 0; i < global_mmu_conf.runtime_64k_pages; i++)
        pages -= !is_page_used(i);
    for (int i = 0; i < 16; i++)
        sections -= tables[i].L2_table && !tables[i].in_use;
    if (pages > 0)          /* one more is lost, because a page has to begin at a multiple of its size. The same for a table */
    {
        global_mmu_conf.runtime_64k_pages += pages;
        free_memory -= block = 0x10000 * (pages + 1);
    }
    if (sections > 0)
        free_memory -= 0x400 * (sections + 1);
    for (int i = 0; i < 16 && sections > 0; i++)
        if (!tables[i].L2_table)
        {
            tables[i].L2_table = PAGE(100 + i);
            sections--;
        }
    last_patch = now;
    return 0;
}

static void take_pages(void)
{
    for (int i = 0; i < 3; i++)
    {
        struct mmu_L2_page_info *table = table_of(places[i]);
        for (int k = 0; k < 16 && !table; k++)
            if (tables[k].L2_table && !tables[k].in_use)
                table = &tables[k];
        if (!table)
            return harm("no table was reserved");
        table->in_use = 1;
        table->virt_page_mapped = places[i] & 0xFFF00000;
        for (int k = 0; k < global_mmu_conf.runtime_64k_pages && !table->phys_mem[places[i] >> 16 & 15]; k++)
            if (!is_page_used(k))
                table->phys_mem[places[i] >> 16 & 15] = PAGE(k);
        if (!table->phys_mem[places[i] >> 16 & 15])
            return harm("no page was reserved");
    }
    mmu_patch_max_irqoff_us = 300;
}

/* After a while without a change of a patch: first the pages, then the memory */
static void give_pages_back(void)
{
    if (patches_in || now - last_patch <= 5000)
        return;
    for (int i = 0; i < 16 * 16; i++)
        if (tables[i / 16].phys_mem[i % 16] >= PAGE(0))
        {
            tables[i / 16].phys_mem[i % 16] = 0;
            mmu_release_stats.pages_released++;
        }
    if (now - last_patch <= 30000)
        return;
    global_mmu_conf.runtime_64k_pages = pages_there;
    free_memory += block;
    mmu_release_stats.blocks_freed += block != 0;
    block = 0;
}

/* In place of cine_hooks_driver.c */
struct cine_refused cine_refused;
int cine_hooks_live_view_is_held(void) { return !lv && CURRENT_GUI_MODE && !recording; }
uint32_t cine_hooks_waveform_apply(void)
{
    const uint32_t words[3] = { (uint32_t)(uintptr_t)cine_lists, 0xF000F8DF, 0x00D00001 };
    if (!cine_hooks_live_view_is_held())
        harm("patches go in while the live view is on");
    if (!cine_lists_make())
        return CINE_OTHER_PROGRAM;
    last_patch = now;
    take_pages();
    if (patch_answers && patch_answers--)
        return patch_answer;
    for (int i = 0; i < 3; i++)
        set_word(places[i], words[i]);
    num_patches += 3;
    patches_in += 3;
    rom_changes++;
    patch_max_irqoff_us = 40;
    return CINE_FINE;
}

/* ---- Magic Lantern's side ---- */

static void tick(int ms)
{
    now += ms;
    timer_us -= 1000 * ms;
    if (stop_done && !held && lv && !no_stops && !recording && !menu && now >= no_stop_before)
    {
        if (stop_done())
            stop_done = 0;
        else
        {
            close_live_view();
            held = 1;
            stop_ends = now + 4000;
        }
    }
    if (held && (stop_done() || now >= stop_ends))
    {
        held = 0;
        stop_done = 0;
        open_live_view();
    }
    if (lv && now - last_picture >= picture_ms)
    {
        last_picture = now;
        count_picture();
    }
    if (recording && now < box_until && now - recording_since > 100)
        harm("a message stays over a clip");
    recording_since = recording ? recording_since : now;
    if (memory_changes)
        set_word(0x600E1000, now);
    give_pages_back();
}

void msleep(int ms)
{
    if (interrupts_off || alone || cpu1_stopped || on_core)
        harm("waits while others stand still, or on the wrong core");
    for (; ms > 0; ms -= 10)
        tick(10);
}

int lv_stop_request(const char *what, int (*done)(void), int max_ms)
{
    stop_done = done;
    no_stop_before = now + 1500;
    return 1;
}
int lv_stop_pending(void) { return stop_done != 0; }

int stop_cpu1_for_patches(const struct patch *patches, uint32_t count, uint32_t timeout_us, int *stopped)
{
    if (unpatch_errors && unpatch_errors--)
        return 0x200;
    return *stopped = cpu1_stopped = 1, 0;
}
void let_cpu1_go_on_after_patches(void) { cpu1_stopped = 0; }

int unpatch_memory(uintptr_t addr)
{
    if (lv || !interrupts_off || !cpu1_stopped)
        harm("a patch goes out while somebody can run it");
    for (int i = 0; i < 3; i++)
        if (places[i] == addr)
            set_word(addr, canons[i]);
    num_patches--;
    patches_in--;
    last_patch = now;
    return 0;
}

void NotifyBoxHide(void) { box_until = 0; }
void NotifyBox(int ms, const char *fmt, ...)
{
    va_list ap;
    if (recording || menu || !lv)
        harm("a message over a clip or a menu");
    va_start(ap, fmt);
    vsnprintf(box, sizeof(box), fmt, ap);
    va_end(ap);
    boxes++;
    box_until = now + ms;
}

struct config_var *module_get_config_var(const char *name)
{
    static struct config_var raw = { &raw_on }, open_gate = { &open_gate_on };
    return !strcmp(name, "crmraw.on") ? &raw : !strcmp(name, "opengate.mode") ? &open_gate : 0;
}
int module_get_next_loaded(int module) { return module < cine_on ? module + 1 : -1; }
const char *module_get_name(int module) { return module ? "cine" : "cine_mic"; }

uint32_t cli(void) { return interrupts_off++; }
void sei(uint32_t before) { interrupts_off = before; }
int get_ms_clock(void) { return now; }
int is_movie_mode(void) { return movie; }
int gui_menu_shown(void) { return menu; }
int liveview_display_idle(void) { return lv; }
uint64_t get_us_clock(void) { static int calls; return 1000ull * now + 7 * calls++; }
static int memory_is(int bytes)
{
    if (interrupts_off || alone || on_core)
        harm("asks for memory while others stand still");
    return bytes;
}
int GetFreeMemForAllocateMemory(void) { return memory_is(free_memory); }
int GetFreeMemForMalloc(void) { return memory_is(390000); }
int GetSizeOfMaxRegion(int *size) { *size = memory_is(free_memory / 2); return 0; }

FILE *FIO_CreateFileOrAppend(const char *name)
{
    if (interrupts_off || alone || on_core)
        harm("writes to the card while others stand still");
    return no_card ? 0 : (FILE *)1;
}
int FIO_WriteFile(FILE *f, const void *from, int bytes)
{
    if (recording)
        harm("writes during a clip");
    const int there = strlen(card);
    if (there + bytes >= sizeof(card))
        return 0;
    memcpy(card + there, from, bytes);
    return bytes;
}
int FIO_CloseFile(FILE *f) { return 0; }
int FIO_RemoveFile(const char *name) { return 0; }
int FIO_GetFileSize(const char *name, uint32_t *size) { return -1; }

/* A camera in movie mode with its live view on. program: 16 MB from 0xE0000000 on */
void prepare(uint8_t *program)
{
    static const uint32_t values[][2] = {
        { PARAMETERS + 0x10, 0x57 }, { PARAMETERS + 0x14, 13 }, { PARAMETERS + 0x3C, 13 }, { PARAMETERS + 0x1C, 3 },
        { PICTURE + 0xE0, WIDTH }, { PICTURE + 0xE4, 1080 }, { CINE_PARAMETERS, PARAMETERS }, { CINE_PICTURE, PICTURE },
        { CINE_PICTURE_NOW + 8, WIDTH }, { CINE_PICTURE_NOW + 24, 1080 }, { CINE_TRIGGER, CINE_TRIGGER_GOOD }, { CINE_MAGNIFY, 1 },
        { CINE_MEMORY_SET, 1 }, { CINE_MEMORY_RIGHT & ~3u, 0x01010101 }, { USERS(8), 1 }, { USERS(3), 1 }, { USERS(9), 1 }, { USERS(4), 1 },
    };
    rom = program;
    for (int i = 0; i < LENGTH(values); i++)
        set_word(values[i][0], values[i][1]);
}

/* The camera is switched on */
void run(void)
{
    memory_at_start();
    mark_stack();
    memset((char *)stack + sizeof(stack) - stack_used, 0, stack_used);
    begin();
}

/* The task goes on for so long */
void go_on(int ms)
{
    for (int end = now + ms; now < end; msleep(20))
        step_of_task();
}

/* What the user does */
void switch_row(int to) { on = to; }
const char *row_text(void) { return row_says(); }
void switch_display(int finder) { set_word(CINE_DISPLAY, finder); }
void open_menu(void) { menu = 1; close_live_view(); }
void close_menu(void) { menu = 0; open_live_view(); }
void turn_dial(int to_movie)
{
    movie = to_movie;
    set_word(PARAMETERS + 0x10, to_movie ? 0x57 : 0);
    close_live_view();
    open_live_view();
}
void choose_size(int width, int lines)      /* in Canon's menu */
{
    set_word(PICTURE + 0xE0, width);
    set_word(PICTURE + 0xE4, lines);
    set_word(CINE_PICTURE_NOW + 8, width);
    set_word(CINE_PICTURE_NOW + 24, lines);
}

/* Where the diagram stands on the rear screen, in points: left, top, right, bottom */
void diagram_box(uint32_t box[4])
{
    struct cine_plan plan;
    uint32_t size[2];
    place_below_histogram();
    cine_plan_make(DIAGRAM, WIDTH, 1080, 0, &plan);
    cine_plan_size(&plan, size);
    cine_plan_corner(&plan, box);
    box[2] = box[0] + size[0];
    box[3] = box[1] + size[1];
}
uint32_t rear_size(uint32_t height) { return height ? CINE_REAR_HEIGHT : CINE_REAR_WIDTH; }
