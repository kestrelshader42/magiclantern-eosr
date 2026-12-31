// A build without the Canon-style menu or Memory Check must offer only controls that still do something.
// Diagrams start without a check, and Menu on the quick row still opens the panel during a clip.
// How to run it: README.md
// FROM: door_cine_page_left_out.c door_cine_quick_items_left_out.c door_cine_panel_lines_left_out.c fake_magic_lantern.c
// FROM: cine_waveform.c cine_waveform_driver.c cine_waveform_layer_driver.c cine_waveform_program.c cine_waveform_open_driver.c cine_waveform_plan.c cine_crc.c cine_scale.c cine_trace.c cine_drawn.c cine_cie.c cine_false_color.c cine_level_ranges_driver.c
// FROM: cine_markers.c cine_markers_plan.c cine_menu_settings.c cine_menu_rows.c cine_menu_digits.c
#include <gmock/gmock.h>
#include <algorithm>
#include <string>
#include <vector>

#undef CONFIG_CINE_MENU
#undef CONFIG_CINE_MEMORY_CHECK
#define CINE_MEMORY_PROVEN  // Only these cameras can leave out Memory Check.

extern "C" {
#include "cine_waveform.h"
#include "cine_quick.h"
#define _Static_assert static_assert
#include "cine_panel.h"
#undef _Static_assert
#include "fake_magic_lantern.h"
}

using testing::Contains;
using testing::Ge;
using testing::Not;
using testing::ResultOf;
using testing::Values;

static uint32_t nothing_there(uint32_t) { return 0; }

static struct cine_canon camera()
{
    struct cine_canon canon{};
    canon.read = nothing_there;
    return canon;
}

extern "C" const struct cine_canon cine_canon = camera();

class CinePage : public testing::Test {
protected:
    void SetUp() override
    {
        ml_begin();
        cine_page_menu_add();
    }

    void request_lcd_waveform()
    {
        *cine_page_setting_find(CINE_SET_QUICK_BAR) = 0;
        *cine_page_setting_find(CINE_SET_QUICK_BUTTON) = 0;
        *cine_page_setting_find(CINE_SET_SCOPE_TAP) = CINE_TAP_OFF;
        *cine_page_setting_find(CINE_SET_SCOPE_REAR) = 1;
    }
};

// The page hides only the rows for the missing features.
struct Row {
    const char *name;
    const char *label;
    int hidden;
};

class CineRow : public CinePage, public testing::WithParamInterface<Row> {};

static std::string row_name(const testing::TestParamInfo<Row> &info) { return info.param.name; }

INSTANTIATE_TEST_SUITE_P(WithoutMenuOrMemoryCheck, CineRow,
    Values(Row{"HideMenuEntry", "Canon-Style Menu", 1},
           Row{"HideOpenMenu", "Open Canon-Style Menu", 1},
           Row{"HideMenuColor", "Menu Color", 1},
           Row{"HideMemoryCheck", "Memory Check", 1},
           Row{"KeepButton", "Button", 0},
           Row{"KeepQuickBar", "Quick Bar", 0},
           Row{"KeepLcdWaveform", "WFM: LCD", 0}), row_name);

TEST_P(CineRow, VisibilityMatchesAvailableFeatures)
{
    const auto &row = GetParam();

    const int hidden = ml_cine_row_hidden(row.label);

    EXPECT_EQ(hidden, row.hidden) << row.label;
}

TEST_F(CinePage, ButtonAndTouchHelpListsOnlyTheRemainingControls)
{
    const char *help = ml_row_help("Button and Touch");

    EXPECT_STREQ(help, "Quick bar, a button, touch.");
}

// A saved preference for Canon's menu can survive a change of build.
TEST_F(CinePage, OldMenuSettingRequestsNeitherAnEntryNorAQuickRow)
{
    request_lcd_waveform();
    *cine_page_extra_setting_find(CINE_OTHER_ENTRY) = 1;

    cine_page_tick();

    EXPECT_EQ(ml_wants.entry, 0u);
    EXPECT_EQ(ml_wants.row, 0u);
}

TEST_F(CinePage, QuickBarRequestsTheRowWithoutAnEntryInCanonsMenu)
{
    request_lcd_waveform();
    *cine_page_extra_setting_find(CINE_OTHER_ENTRY) = 1;
    cine_page_tick();
    *cine_page_setting_find(CINE_SET_QUICK_BAR) = 1;

    cine_page_tick();

    EXPECT_EQ(ml_wants.row, 1u);
    EXPECT_EQ(ml_wants.entry, 0u);
}

// A camera with proven memory can show a diagram immediately.
TEST(WithoutMemoryCheck, MapsNeedNoCheck)
{
    const auto reason = cine_memory_why_not();

    EXPECT_EQ(reason, CINE_FINE);
    EXPECT_STREQ(cine_memory_state_text(), "not needed");
}

TEST_F(CinePage, LcdWaveformStartsWithoutAWarning)
{
    request_lcd_waveform();

    cine_page_tick();

    EXPECT_EQ(ml_wants.level, CINE_WANT_SHOW);
    EXPECT_STREQ(ml_warning(nullptr, "WFM: LCD"), "");
}

// The worker can keep calling both menus on each tick.
TEST(WithoutCanonStyleMenu, MenuStaysIdle)
{
    cine_video_page_tick();

    EXPECT_FALSE(cine_video_page_is_busy());
}

TEST(WithoutCanonStyleMenu, QuickMenuPressLeavesNoWorkPending)
{
    cine_quick_menu_open();

    cine_quick_menu_tick();

    EXPECT_FALSE(cine_quick_menu_is_busy());
}

// Both displays keep useful buttons. Menu has a job only during a clip.
struct Look {
    uint32_t bits;
    std::string name;
};

static std::vector<Look> quick_row_looks(uint32_t exclude = 0)
{
    std::vector<Look> looks = {
        {QUICK_FIRST, "First row"}, {QUICK_WAVEFORM, "Waveform"},
        {QUICK_VECTOR, "Vectorscope"}, {QUICK_LINE_NUMBER, "Line number"}
    };
    const Look flags[] = {
        {LOOK_ON, "diagram on"}, {LOOK_VECTOR, "vector"}, {LOOK_FULL, "fullscreen"},
        {LOOK_COUNTED, "processor diagram"}, {1u << LOOK_FOCUS_AT, "viewfinder"}, {LOOK_CLIP, "clip"}
    };
    // Keep every look without the flag and add its counterpart with the flag.
    for (const auto &flag : flags)
    {
        if (flag.bits & exclude)
            continue;
        const auto count = looks.size();
        for (size_t i = 0; i < count; ++i)
            looks.push_back({looks[i].bits | flag.bits, looks[i].name + ", " + flag.name});
    }
    return looks;
}

static std::vector<uint32_t> buttons(uint32_t look)
{
    std::vector<uint32_t> result;
    for (uint32_t place = 0; place < QUICK_PLACES; ++place)
        result.push_back(cine_quick_row_button_at(look, place));
    return result;
}

static unsigned useful_buttons(uint32_t look)
{
    unsigned count = 0;
    for (auto button : buttons(look))
        if (button != QUICK_NONE && button != QUICK_MENU)
            ++count;
    return count;
}

static bool has_menu(uint32_t look)
{
    const auto row = buttons(look);
    return std::find(row.begin(), row.end(), QUICK_MENU) != row.end();
}

static void expect_each(const std::vector<Look> &looks, testing::Matcher<uint32_t> rule)
{
    for (const auto &look : looks)
        EXPECT_THAT(look.bits, rule) << look.name;
}

TEST(QuickRow, EveryLookKeepsAtLeastThreeButtonsBesidesMenu)
{
    const auto looks = quick_row_looks();

    expect_each(looks, ResultOf(useful_buttons, Ge(3u)));
}

TEST(QuickRow, MenuIsAbsentOutsideClips)
{
    const auto looks = quick_row_looks(/*exclude=*/LOOK_CLIP);

    expect_each(looks, ResultOf(has_menu, false));
}

TEST(QuickRow, MenuIsAvailableForThePanelDuringAClip)
{
    const auto menu = has_menu(QUICK_FIRST | LOOK_CLIP);

    EXPECT_TRUE(menu);
}

// The panel shares the menu's list of rows, including the one it must skip.
static std::vector<uint32_t> menu_settings()
{
    std::vector<uint32_t> settings;
    for (const auto &page : cine_pages)
        for (uint32_t i = 0; i < page.count; ++i)
            settings.push_back(page.rows[i].setting);
    return settings;
}

static std::vector<uint32_t> panel_settings()
{
    std::vector<uint32_t> settings;
    for (uint32_t page = 0; page < CINE_ROW_PAGES; ++page)
        for (uint32_t i = 0; const auto *row = cine_video_panel_row(page, i); ++i)
            settings.push_back(row->setting);
    return settings;
}

TEST(RecordingPanel, SkipsMenuColorOnEveryPage)
{
    ASSERT_THAT(menu_settings(), Contains(CINE_SET_MENU_COLOUR).Times(1));

    const auto settings = panel_settings();

    EXPECT_THAT(settings, Not(Contains(CINE_SET_MENU_COLOUR)));
}
