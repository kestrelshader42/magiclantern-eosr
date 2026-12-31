// The camera for the Memory Check and the Cine self-tests: a clock that moves only while they sleep, a screen, a card, and
// Canon's program with its buttons. A test changes one of them, now or after some time, and looks at the others.
#ifndef CINE_FAKE_CHECK_CAMERA_H
#define CINE_FAKE_CHECK_CAMERA_H

#include <gmock/gmock.h>
#include <algorithm>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "case_name.h"
#include "fake_testkit_headers.h"

extern "C" {
#include "cine_waveform.h"
#include "cine_testkit.h"
}

class Clock {
public:
    int now = 10000;
    std::function<void(int ms)> passes = [](int) {};  // after each sleep

    void after(int ms, std::function<void()> what) { plan.push_back({now + ms, std::move(what)}); }

    void sleep(int ms)
    {
        const int end = now + ms;
        for (auto next = first(); next != plan.end() && next->at <= end; next = first())
        {
            now = std::max(now, next->at);
            const auto what = std::move(next->what);
            plan.erase(next);
            what();
        }
        now = std::max(now, end);
        passes(ms);
        if (now > 2 * 3600 * 1000)
        {
            ADD_FAILURE() << "It waits without an end.";
            exit(1);
        }
    }

private:
    struct Event {
        int at;
        std::function<void()> what;
    };
    std::vector<Event> plan;

    std::vector<Event>::iterator first()
    {
        return std::min_element(plan.begin(), plan.end(), [](const Event &a, const Event &b) { return a.at < b.at; });
    }
};

struct Screen {
    enum { TITLE = 60, TEXT = 96, LAST = 132, SMALL = 456 };  // how far down each line stands
    std::map<int, std::string> lines;
    std::map<int, int> fonts;
    std::vector<std::string> said;  // each new text in the line below the title

    void write(int font, int y, const std::string &words)
    {
        lines[y] = words;
        fonts[y] = font;
        const std::string text = words.substr(0, words.find_last_not_of(' ') + 1);
        if (y == TEXT && (said.empty() || said.back() != text))
            said.push_back(text);
    }
};

struct card_file {
    std::string bytes;
};

struct Card {
    std::map<std::string, card_file> files;
    bool refuses = false;
    bool takes_half = false;
    bool loses_the_end = false;  // takes all, but the file is shorter afterwards
    int tries = 0;
    std::function<void()> during_try;

    std::string text(const std::string &name) const
    {
        const auto file = files.find(name);
        return file == files.end() ? "no file" : file->second.bytes;
    }
};

// Canon's program: it gets the buttons that nobody has held back.
struct Canon {
    std::vector<int> sent;  // by our code
    std::vector<int> dead;  // buttons that do nothing
    std::function<void(int code)> gets = [](int) {};
    std::map<uint32_t, uint32_t> words;  // what stands at an address

    void button(int code)
    {
        if (!cine_testkit_key_take(code))
            gets(code);
    }
};

class CheckCamera {
public:
    Clock clock;
    Screen screen;
    Card card;
    Canon canon;
    bool movie = true;
    bool idle = true;             // nothing of Canon's lies over the live picture
    bool busy = false;            // a clip or a photo is being written
    bool own_menu = false;        // Magic Lantern's
    bool memory_none = false;
    int memory_pieces = 0;        // given and not yet given back
    int stays_awake = 0;
    int redraws = 0;
    std::vector<std::string> notices;

    int free_mb = 8000;           // on the card
    int battery = 80;             // percent

    // What the tools of the page Cine were asked for last.
    uint32_t diagram = CINE_WANT_SHOW;
    uint32_t choice = 0;
    uint32_t colors = 3;
    bool markers = true;
    int wanted_at = 0;
    std::function<void()> on_want = [] {};
    std::function<void()> on_markers = [] {};

    // The stop of the live view.
    bool refuses_stop = false;
    bool unit_open = false;
    std::string stop_for;
    int stop_ms = 0;
    int (*stop_is_done)(void) = nullptr;
    std::function<void()> on_stop = [] {};

    // The task.
    struct {
        std::string name;
        uint32_t priority;
        uint32_t bytes;
        void (*entry)(void *);
    } task{};
    uintptr_t task_answer = 0x1000;

    CheckCamera() { now_used = this; }
    ~CheckCamera() { now_used = nullptr; }
    inline static CheckCamera *now_used;
};

inline CheckCamera &the_camera() { return *CheckCamera::now_used; }

// Canon's vsnprintf knows only %d %x %X %o %s, with one digit for the width. Everything behind another one, and behind
// "%%", would be wrong on the camera. It also writes one byte more than it is told.
inline bool canon_knows(const char *format)
{
    bool percent_before = false;
    for (const char *f = strchr(format, '%'); f; f = strchr(f + 1, '%'))
    {
        ++f;
        const bool percent = *f == '%';
        f += !percent && *f == '#';
        f += !percent && *f == '+';
        f += !percent && (*f == '0' || *f == ' ');
        f += !percent && *f >= '1' && *f <= '9';
        f += !percent && *f == 'l';
        if (percent_before || !*f || !strchr("dxXos%", *f))
            return false;
        percent_before = percent;
    }
    return true;
}

inline std::string printed(const char *format, va_list values)
{
    char text[400];
    canons_vsnprintf(text, sizeof(text) - 1, format, values);
    return text;
}

extern "C" {
int lv = 1, RECORDING, gui_mode;
const char *build_version = "test";

int canons_vsnprintf(char *to, size_t size, const char *format, va_list values)
{
    EXPECT_TRUE(canon_knows(format)) << "Canon's vsnprintf does not do this: " << format;
    const int length = vsnprintf(to, size + 1, format, values);
    return std::min(length, int(size));
}
int ml_snprintf(char *to, size_t size, const char *format, ...)
{
    va_list values;
    va_start(values, format);
    const int length = canons_vsnprintf(to, size - 1, format, values);
    va_end(values);
    return length;
}
void bmp_printf(int font, int, int y, const char *format, ...)
{
    va_list values;
    va_start(values, format);
    the_camera().screen.write(font, y, printed(format, values));
    va_end(values);
}
void NotifyBox(int, const char *format, ...)
{
    va_list values;
    va_start(values, format);
    the_camera().notices.push_back(printed(format, values));
    va_end(values);
}

int get_ms_clock(void) { return the_camera().clock.now; }
void msleep(int ms) { the_camera().clock.sleep(ms); }
int is_movie_mode(void) { return the_camera().movie; }
int liveview_display_idle(void) { return !gui_mode && the_camera().idle; }
int gui_menu_shown(void) { return the_camera().own_menu; }
void gui_stop_menu(void) { the_camera().own_menu = false; }
void powersave_prohibit(void) { ++the_camera().stays_awake; }
void powersave_permit(void) { --the_camera().stays_awake; }
void redraw(void) { ++the_camera().redraws; }

void *check_malloc(size_t bytes)
{
    if (the_camera().memory_none)
        return nullptr;
    ++the_camera().memory_pieces;
    return malloc(bytes);
}
void check_free(void *memory)
{
    the_camera().memory_pieces -= memory != nullptr;
    free(memory);
}

void *task_create_with_stack(const char *name, uint32_t priority, void *, uint32_t bytes, void *entry, void *)
{
    the_camera().task = {name, priority, bytes, reinterpret_cast<void (*)(void *)>(entry)};
    return reinterpret_cast<void *>(the_camera().task_answer);
}

struct card_file *FIO_CreateFile(const char *name)
{
    Card &card = the_camera().card;
    ++card.tries;
    if (card.during_try)
        card.during_try();
    if (card.refuses)
        return nullptr;
    card.files[name].bytes.clear();
    return &card.files[name];
}
int FIO_WriteFile(struct card_file *file, const void *from, int bytes)
{
    const int taken = the_camera().card.takes_half ? bytes / 2 : bytes;
    file->bytes.append(static_cast<const char *>(from), taken);
    return taken;
}
void FIO_CloseFile(struct card_file *) {}
uint32_t FIO_GetFileSize_direct(const char *name)
{
    Card &card = the_camera().card;
    return card.files[name].bytes.size() - card.loses_the_end;
}
void *get_shooting_card(void) { return &the_camera().card; }
int get_free_space_32k(const void *card)
{
    EXPECT_EQ(card, &the_camera().card);
    return the_camera().free_mb * 32;
}
int GetBatteryLevel(void) { return the_camera().battery; }
int sysmem_get_info(struct dryos_sysmem_info *info)
{
    info->free = 300 * 1024;
    return 0;
}

int lv_stop_request(const char *what, int (*done)(void), int max_ms)
{
    CheckCamera &camera = the_camera();
    if (camera.refuses_stop)
        return 0;
    camera.stop_for = what;
    camera.stop_is_done = done;
    camera.stop_ms = max_ms;
    camera.on_stop();
    return 1;
}

void gui_enqueue_message(uint32_t event_class, uint32_t code, uint32_t a, uint32_t b)
{
    EXPECT_THAT((std::vector<uint32_t>{event_class, a, b}), testing::ElementsAre(0, 0, 1)) << "of button " << code;
    Canon &canon = the_camera().canon;
    canon.sent.push_back(code);
    if (!testing::Value(canon.dead, testing::Contains(int(code))))
        canon.button(code);
}

uint32_t cine_camera_is_busy(void) { return the_camera().busy; }
uint32_t cine_unit_is_open(void) { return the_camera().unit_open; }
int cine_build_signature(void) { return 0x4D; }
const char *cine_testkit_why_log_waits(void) { return "A clip is written."; }
uint32_t cine_view_check(const struct cine_camera *camera)
{
    if (!camera->movie)
        return CINE_PHOTO;
    return camera->live && camera->idle ? CINE_FINE : CINE_COVERED;
}
void cine_waveform_want(uint32_t level, uint32_t choice, uint32_t)
{
    CheckCamera &camera = the_camera();
    camera.diagram = level;
    camera.choice = choice;
    camera.wanted_at = camera.clock.now;
    camera.on_want();
}
void cine_false_color_want(uint32_t show, uint32_t) { the_camera().colors = show; }
void cine_markers_want(const struct cine_marker_settings *settings)
{
    the_camera().markers = settings != nullptr;
    the_camera().on_markers();
}

static uint32_t read_word(uint32_t address) { return the_camera().canon.words[address]; }
const struct cine_canon cine_canon = [] {
    struct cine_canon canon = {};
    canon.read = read_word;
    return canon;
}();
}

// Something that comes over the camera, for tests with a list of them.
struct Situation {
    const char *name;
    void (*comes)(CheckCamera &camera);
};

class CheckTest : public testing::Test {
protected:
    CheckCamera camera;
    Clock &clock = camera.clock;
    Screen &screen = camera.screen;
    Card &card = camera.card;
    Canon &canon = camera.canon;
};

#endif
