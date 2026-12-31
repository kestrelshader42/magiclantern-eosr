// The camera around the task of the module (diagrams/cine_waveform_task.c) and its changes in Canon's program (cine_hooks_driver.c): time, the
// live view, a menu, playback, clips, and Magic Lantern's functions that change Canon's program. Each step of a change is noted, and each can be
// refused. Our own files next to the task only count how often they were called.
#ifndef CINE_FAKE_RUNNING_CAMERA_H
#define CINE_FAKE_RUNNING_CAMERA_H
#include <algorithm>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "fake_ml_headers.h"
#include "mock_by_address.h"

extern "C" {
#include "cine_waveform.h"
#include "cine_hooks.h"
#include "cine_log.h"
#include "cine_markers.h"
#include "cine_menu.h"
#include "cine_menu_canon_api.h"
#include "cine_menu_hooks.h"
#include "cine_quick.h"
void door_task(int times), door_task_until(int ms);
uint32_t door_hook(uint32_t which), door_hook_make(uint32_t address);
const void *door_task_itself(void);
uint32_t cine_waveform_start(void);
}

enum { DISPLAY_PATH, LEVEL_UNIT, DRAW_FRAMES };  // of door_hook()
constexpr uint32_t JUMP = 0xF8DFF000;            // the first word of a hook, the second one says where to
constexpr uint32_t CANONS_LISTS = 0x5157;
constexpr uint32_t TIMERS = 0x7A2;               // Canon's queue of free timers
constexpr uint32_t INTERRUPTS_BEFORE = 0x55;

typedef void (*TimerFunction)(int, void *);

// One of the steps of a change does not work, from its first to its last call.
struct Refusal {
    std::string step;  // as in RunningCamera::steps
    int error = 0;
    int first = 1, last = 1000000;
};

struct RunningCamera {
    // ---- what a test changes ----

    int movie = 1;
    int idle = 1;                       // nothing of Canon's lies over the live picture
    int busy = 0;                       // a clip or a photo is being written
    int ml_menu = 0;                    // Magic Lantern's
    uint32_t core = 0, timer_core = 0;  // of our task, and of Canon's task with the timers
    uint32_t memory_why_not = 0, view_why_not = 0;
    uint32_t other_way = 0;             // this live view does not pass the unit
    uint32_t key_is_held = 0;
    uint32_t diagram_covers_histogram = 1;
    bool program_known = true, menu_known = true, copies_known = true;
    Refusal refusal;
    bool refuses_stops = false;
    bool loses_stops = false;           // it takes them, but the live view stays
    bool view_is_back_early = false;    // just before the last step of the next change
    bool timer_is_late = false;
    int timer_answer = 0x24;            // even: the number of the timer. Odd: refused
    uint32_t free_timers = 30;
    int count_of_timers_fails = 0;
    struct vram_info *picture = nullptr;
    int memory_refused = 0;             // so many times there is no memory, -1: never

    // ---- what a test looks at ----

    int now = 100000;                   // ms
    int slept = 0;                      // the last pause of the task
    bool unit_is_open = false;
    std::vector<std::string> stops;     // of the live view, by the name of who has asked
    std::vector<std::string> steps;     // of the changes in Canon's program
    std::vector<struct patch> patches;  // of the last change
    int memory_asked = 0, memory_in_use = 0;
    size_t memory_bytes = 0;            // of the last piece
    TimerFunction last_timer = nullptr;
    const struct cine_marker_settings *markers = nullptr;
    struct {  // so often our other files were called, and with "yes"
        uint32_t page, log, menu, row, colors, markers, playback, playback_wanted, view, drawn, drawn_shown, unit, unit_shown;
        uint32_t histogram_covered, histogram_diagram_there, histogram_diagram_coming;
    } calls = {};

    struct {  // what they were given last
        uint32_t unit_choice, drawn_choice, playback_choice, color_levels;
    } given = {};

    int steps_named(const char *name) const { return std::count(steps.begin(), steps.end(), name); }

    // Once, in a pause of the task.
    void after(int ms, std::function<void()> what)
    {
        event = std::move(what);
        event_at = now + ms;
    }

    // ---- what happens ----

    int step(const char *name)
    {
        steps.push_back(name);
        const int call = ++calls_of[name];
        return refusal.step == name && call >= refusal.first && call <= refusal.last ? refusal.error : 0;
    }
    int apply(struct patch *all, uint32_t count)
    {
        if (const int error = step("apply"))
            return error;
        EXPECT_FALSE(lv) << "a change while the live view runs";
        EXPECT_EQ(core, 0u);
        patches.assign(all, all + count);
        for (const struct patch &one : patches) {
            uint32_t &at = word_at(uint32_t(uintptr_t(one.addr)));
            EXPECT_EQ(one.size, 4u);
            EXPECT_EQ(at, one.old_value);
            EXPECT_NE(one.description, nullptr);
            at = one.new_value;
        }
        return 0;
    }
    int stop(const char *who, int (*done)(void), int most_ms)
    {
        EXPECT_FALSE(stop_is_done) << "the last stop is not over";
        EXPECT_TRUE(lv);
        EXPECT_FALSE(RECORDING);
        EXPECT_FALSE(done()) << "a stop without a need";
        stops.push_back(who);
        if (refuses_stops)
            return 0;
        stop_is_done = done;
        stop_ends = now + most_ms;
        return 1;
    }
    bool stop_is_pending() const { return stop_is_done != nullptr; }
    int timer(TimerFunction function)
    {
        step("timer");
        if (timer_answer & 1)
            return timer_answer;
        last_timer = waiting = function;
        return timer_answer;
    }
    void *take_memory(size_t bytes)
    {
        ++memory_asked;
        if (memory_refused) {
            memory_refused -= memory_refused > 0;
            return nullptr;
        }
        ++memory_in_use;
        memory_bytes = bytes;
        return malloc(bytes);
    }

    // Canon asks our hook, when it is there, whether the unit opens with the live view.
    void live_view_opens();
    void live_view_closes()
    {
        lv = 0;
        CURRENT_GUI_MODE = 1;
        unit_is_open = false;
    }
    // A picture in playback, or the one that was just taken.
    void picture_opens()
    {
        live_view_closes();
        PLAY_OR_QR_MODE = 1;
    }
    void picture_closes()
    {
        PLAY_OR_QR_MODE = 0;
        live_view_opens();
    }

    void time_passes(int ms)
    {
        slept = ms;
        now += ms;
        if (event && now >= event_at)
            std::exchange(event, nullptr)();
        canons_task_runs_its_timer();
        stop_goes_on();
    }

private:
    std::map<std::string, int> calls_of;
    std::function<void()> event;
    int event_at = 0;
    TimerFunction waiting = nullptr;
    int (*stop_is_done)(void) = nullptr;
    int stop_ends = 0;

    void canons_task_runs_its_timer()
    {
        if (!waiting || timer_is_late)
            return;
        core = timer_core;
        std::exchange(waiting, nullptr)(now, nullptr);
        core = 0;
    }
    void stop_goes_on()
    {
        if (!stop_is_done)
            return;
        if (!loses_stops && lv)
            live_view_closes();
        if (!stop_is_done() && now < stop_ends)
            return;
        stop_is_done = nullptr;
        if (!loses_stops)
            live_view_opens();
    }
};
static RunningCamera camera;

inline uint32_t number_of(const void *address) { return uint32_t(uintptr_t(address)); }

static bool hook_is_in(uint32_t address, uint32_t function) { return word_at(address) == JUMP && word_at(address + 4) == function; }

inline void RunningCamera::live_view_opens()
{
    lv = 1;
    CURRENT_GUI_MODE = 0;
    cine_opening.answered = ++cine_opening.asked;
    cine_opening.why = RECORDING || busy ? CINE_BUSY : CINE_FINE;
    unit_is_open = hook_is_in(CINE_HOOK, door_hook(DISPLAY_PATH)) && cine_opening.wanted && !cine_opening.why;
    if (unit_is_open)
        cine_opening.given = cine_opening.answered;
}

extern "C" {
#undef CURRENT_GUI_MODE
int CURRENT_GUI_MODE, PLAY_OR_QR_MODE, RECORDING, lv, cine_testkit_running;
uint32_t is_cpu1_ready = 1, test_channels[16], test_timers = TIMERS, cine_lists[CINE_LISTS_WORDS];
struct cine_opening cine_opening;
struct cine_waveform_state cine_waveform_state;
struct cine_drawn cine_drawn;
struct cine_false_color cine_false_color;
struct cine_playback cine_playback;
struct cine_canon_histogram cine_canon_histogram;

// ---- Magic Lantern ----

int get_ms_clock(void) { return camera.now; }
void msleep(int ms) { camera.time_passes(ms); }
int is_movie_mode(void) { return camera.movie; }
int gui_menu_shown(void) { return camera.ml_menu; }
int liveview_display_idle(void) { return camera.idle; }
struct vram_info *get_yuv422_vram(void) { return camera.picture; }
void *test_malloc(size_t bytes) { return camera.take_memory(bytes); }
void test_free(void *memory)
{
    --camera.memory_in_use;
    free(memory);
}

int lv_stop_request(const char *who, int (*done)(void), int most_ms) { return camera.stop(who, done, most_ms); }
int lv_stop_pending(void) { return camera.stop_is_pending(); }

uint32_t cli(void)
{
    camera.step("interrupts off");
    if (std::exchange(camera.view_is_back_early, false))
        lv = 1;
    return INTERRUPTS_BEFORE;
}
void sei(uint32_t before)
{
    EXPECT_EQ(before, INTERRUPTS_BEFORE) << "not what cli() has answered";
    camera.step("interrupts on");
}
int convert_f_patch_to_patch(struct function_hook_patch *hook, struct patch *, uint8_t *code)
{
    EXPECT_EQ(memcmp(hook->orig_content, &word_at(hook->patch_addr), 8), 0) << "not what stands there now";
    const uint32_t words[2] = {JUMP, hook->target_function_addr};
    memcpy(code, words, sizeof(words));
    return camera.step("convert");
}
int mmu_reserve_pages_for_patches(const struct patch *, uint32_t) { return camera.step("reserve"); }
int mmu_try_remap_rom_page(uint32_t address)
{
    EXPECT_GE(address, PROGRAM);
    return camera.step("remap");
}
int apply_patches_together(struct patch *patches, uint32_t count) { return camera.apply(patches, count); }

// ---- Canon ----

int CtrlSrv_SetTimerAfter(int delay_ms, TimerFunction function, TimerFunction late, void *argument)
{
    EXPECT_GT(delay_ms, 0);
    EXPECT_EQ(function, late);
    EXPECT_EQ(argument, nullptr);
    return camera.timer(function);
}
int32_t msg_queue_count(struct msg_queue *queue, uint32_t *count)
{
    EXPECT_EQ(number_of(queue), TIMERS);
    *count = camera.free_timers;
    return camera.count_of_timers_fails;
}

// ---- the other files of the module ----

uint32_t cine_core_number(void) { return camera.core; }
uint32_t cine_program_is_known(void) { return camera.program_known; }
uint32_t cine_menu_program_is_known(void) { return camera.menu_known; }
uint32_t cine_regions_are_known(const struct cine_region *, uint32_t count)
{
    EXPECT_GT(count, 0u);
    return camera.copies_known;
}
uint32_t cine_lists_make(void) { return !camera.step("lists"); }
uint32_t cine_unit_is_open(void) { return camera.unit_is_open; }
uint32_t cine_camera_is_busy(void) { return camera.busy; }
uint32_t cine_memory_why_not(void) { return camera.memory_why_not; }
uint32_t cine_view_other_way_check(uint32_t live) { return live && camera.other_way; }
uint32_t cine_view_check(const struct cine_camera *seen)
{
    ++camera.calls.view;
    if (camera.view_why_not)
        return camera.view_why_not;
    return seen->live && seen->idle ? CINE_FINE : CINE_COVERED;
}
void cine_hook_menu_text(void) { abort(); }
void cine_hook_menu_start(void) { abort(); }
uint32_t cine_quick_menu_is_busy(void) { return camera.key_is_held; }

void cine_page_tick(void) { ++camera.calls.page; }
void cine_log_tick(void) { ++camera.calls.log; }
void cine_video_page_tick(void) { ++camera.calls.menu; }
void cine_quick_row_tick(void) { ++camera.calls.row; }
void cine_waveform_tick(uint32_t show, uint32_t choice)
{
    camera.given.unit_choice = choice;
    ++camera.calls.unit;
    camera.calls.unit_shown += show;
    cine_waveform_state.shown = show;
}
void cine_drawn_tick(uint32_t show, uint32_t choice)
{
    camera.given.drawn_choice = choice;
    ++camera.calls.drawn;
    camera.calls.drawn_shown += show;
    cine_drawn.shown = show;
}
void cine_playback_tick(uint32_t wanted, uint32_t choice)
{
    camera.given.playback_choice = choice;
    ++camera.calls.playback;
    camera.calls.playback_wanted += wanted;
}
uint32_t cine_canon_histogram_is_covered(uint32_t) { return camera.diagram_covers_histogram; }
void cine_canon_histogram_tick(uint32_t covered, uint32_t there, uint32_t coming)
{
    camera.calls.histogram_covered += covered;
    camera.calls.histogram_diagram_there += there;
    camera.calls.histogram_diagram_coming += coming;
}
void cine_false_color_tick(const struct cine_camera *seen, uint32_t show, uint32_t levels)
{
    camera.given.color_levels = levels;
    EXPECT_EQ(seen->movie, uint32_t(camera.movie));
    camera.calls.colors += (show & 3) != 0;  // a display to paint
}
void cine_markers_tick(const struct cine_camera *, const struct cine_marker_settings *settings)
{
    ++camera.calls.markers;
    camera.markers = settings;
}
}

// ---- for all tests with it ----

// Canon's program, as it is before our changes.
class CanonsProgramTest : public testing::Test {
protected:
    void SetUp() override
    {
        program_place();
        for (uint32_t i = 0; i < 4; i++)
            word_at(CINE_HOOK + 4 * i) = 0x11111111 * i;
        word_at(CINE_LIST_WORD) = CANONS_LISTS;
    }

    static void expect_no_change_for_the_waveform()
    {
        for (uint32_t i = 0; i < 4; i++)
            EXPECT_EQ(word_at(CINE_HOOK + 4 * i), 0x11111111 * i);
        EXPECT_EQ(word_at(CINE_LIST_WORD), CANONS_LISTS);
    }
    static void expect_no_change()
    {
        expect_no_change_for_the_waveform();
        for (const uint32_t hook : {CINE_LEVEL_HOOK, CINE_FRAMES_HOOK, CANON_HOOK_MENU_TEXT, CANON_HOOK_MENU_START}) {
            EXPECT_EQ(word_at(hook), 0u);
            EXPECT_EQ(word_at(hook + 4), 0u);
        }
    }
};

#endif
