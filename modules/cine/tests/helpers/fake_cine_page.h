/* The page Cine of Magic Lantern's menu on a camera that was just switched on: movie mode, a free live picture, the settings of a new camera. A test finds a
 * row by its name, as the user does. */
#ifndef CINE_FAKE_CINE_PAGE_H
#define CINE_FAKE_CINE_PAGE_H

#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* What fake_cine_page.c reads from the headers of Magic Lantern, which are for C only */

enum page_row_kind { ROW_SETTING, ROW_ACTION, ROW_SUBMENU };
struct page_row
{
    const char *below;              /* the row that opens the submenu with this one, or "" */
    const char *name, *help;
    enum page_row_kind kind;
    int min, max, has_words;        /* has_words: each value has a word of its own */
    int *value;                     /* where the setting is kept, 0: it has none */
    int does_something;             /* SET calls a function */
};
int page_row_at(uint32_t number, struct page_row *row);     /* 0: there are no more */
void page_row_press(const char *below, const char *name, int delta);    /* SET, or one step of a dial */

/* How much a warning weighs: MENU_WARN_... */
enum { SAYS_NOTHING, SAYS_WHEN, SAYS_ADVICE, SAYS_NO_EFFECT };
/* Room for the texts in the menu, with the zero at the end: MENU_MAX_... */
enum { ROOM_FOR_NAME = 35, ROOM_FOR_VALUE = 35, ROOM_FOR_WARNING = 100 };

/* The list of what the module keeps after power off */
struct saved_setting { const char *name; const int *place; int first; };
int saved_setting_at(uint32_t number, struct saved_setting *saved);     /* 0: there are no more */

/* What the page has written into overlay_takeover for Magic Lantern's own tools, see src/zebra.h. -1: the user's setting counts */
struct own_tools { int waveform, waveform_size, vectorscope, vectorscope_gain, histogram, false_color; };
struct own_tools own_tools(void);

extern const int color_of_nothing, color_of_first_range;    /* COLOR_EMPTY, COLOR_FALSE */

#ifdef __cplusplus
#include "cine_waveform.h"
#include "cine_markers.h"
#include "cine_menu_settings.h"
#include "fake_magic_lantern.h"

extern int lv, __recording, __recording_custom, cine_testkit_running;
extern volatile uint32_t pc_display;    /* 0 rear screen, 1 viewfinder */
extern char ml_log[];                   /* the last line for the log */
}

#include <gmock/gmock.h>
#include <map>
#include <string>
#include <vector>
#include "case_name.h"

inline uint32_t nothing_there(uint32_t) { return 0; }
inline struct cine_canon camera_without_words()
{
    struct cine_canon canon{};
    canon.read = nothing_there;
    return canon;
}
extern "C" const struct cine_canon cine_canon = camera_without_words();

class CinePage : public testing::Test {
protected:
    using Rows = std::map<std::string, int>;  // names of rows and their values

    CinePage()
    {
        ml_begin();
        cine_page_menu_add();
    }

    // A setting: by the name of its row on the page, or by its number in cine_menu_settings.h.
    static int &row(const char *name, const char *below = nullptr) { return *ml_value(below, name); }
    static int &setting(uint32_t which) { return *cine_page_setting_find(which); }
    static int &other(uint32_t which) { return *cine_page_extra_setting_find(which); }
    static void choose(const Rows &values, const char *below = nullptr)
    {
        for (const auto &[name, value] : values)
            row(name.c_str(), below) = value;
    }

    // Why the row has no effect now, or what the user should know. "": nothing.
    static std::string says(const char *name, const char *below = nullptr) { return ml_warning(below, name); }
    static struct ml_look look(const char *name, const char *below = nullptr)
    {
        struct ml_look seen;
        ml_row_look(ml_row(below ? ml_row(nullptr, below) : nullptr, name), &seen);
        return seen;
    }

    // The task of the module calls the page every 20 ms.
    static void pass_time(int ms)
    {
        for (; ms > 0; ms -= 20) {
            ml.clock += 20;
            cine_page_tick();
        }
    }
    static void tick() { pass_time(20); }
};

inline std::vector<page_row> rows_of_the_page()
{
    std::vector<page_row> rows;
    page_row row;
    for (uint32_t i = 0; page_row_at(i, &row); i++)
        rows.push_back(row);
    return rows;
}

inline std::string full_name(const page_row &row) { return std::string(row.below) + (*row.below ? ": " : "") + row.name; }
#endif

#endif
