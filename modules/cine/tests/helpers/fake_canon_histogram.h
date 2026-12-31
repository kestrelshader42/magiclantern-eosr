// Canon's own histogram on the live view: the dialog with its window in the memory, and Canon's task for the menus, which alone may show and
// hide it. A test looks whether it is seen, and which calls came.
#ifndef CINE_FAKE_CANON_HISTOGRAM_H
#define CINE_FAKE_CANON_HISTOGRAM_H
#include <vector>

#include "fake_camera_words.h"

constexpr uint32_t HISTOGRAM_DIALOG = 0x451B0000, HISTOGRAM_WINDOW = 0x451C0000;
constexpr uint32_t MARK = 0x4C414944;  // the first word of each dialog

struct CanonHistogram {
    enum Call { HIDE, SHOW };
    std::vector<Call> calls;
    bool no_free_timer = false;
    void (*waiting)(int, void *) = nullptr;  // our function, until Canon's task comes to it

    static bool is_seen() { return word(HISTOGRAM_WINDOW + 4) != 0; }
    static void canon_shows_it() { words[HISTOGRAM_WINDOW + 4] = 1; }
    static void canon_makes_its_dialog_at(uint32_t dialog)
    {
        words[CINE_HISTOGRAM_DIALOG] = dialog;
        words[dialog] = MARK;
        words[dialog + 4] = HISTOGRAM_WINDOW;
    }

    void canons_task_runs()
    {
        in_canons_task = true;
        if (const auto function = waiting) {
            waiting = nullptr;
            function(0, nullptr);
        }
        in_canons_task = false;
    }
    void show(uint32_t on)
    {
        EXPECT_TRUE(in_canons_task) << "this function of Canon's belongs to Canon's task";
        calls.push_back(on ? SHOW : HIDE);
        words[HISTOGRAM_WINDOW + 4] = on;
    }
    // Canon answers with an even number when it has taken the request.
    int ask_for(void (*function)(int, void *))
    {
        EXPECT_EQ(waiting, nullptr) << "a second request before the first one was done";
        if (no_free_timer)
            return 1;
        waiting = function;
        return 0x24;
    }

private:
    bool in_canons_task = false;
};
inline CanonHistogram canons_histogram;

inline struct cine_canon canon_with_its_histogram()
{
    struct cine_canon table = canon_that_reads();
    table.histogram_show = [](uint32_t on) { canons_histogram.show(on); };
    table.in_canons_task = [](void (*function)(int, void *)) { return canons_histogram.ask_for(function); };
    return table;
}

#endif
