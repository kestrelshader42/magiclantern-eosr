// The button Menu of the quick row: it presses Canon's key MENU, and when Canon's menu stands, our page opens in it. The row "Open Canon-Style Menu" of
// the page Cine goes the same way.
// How to run it: README.md
// FROM: cine_page.c cine_page_rows.c cine_waveform.c cine_waveform_driver.c cine_waveform_layer_driver.c cine_waveform_program.c cine_waveform_open_driver.c
// FROM: cine_waveform_plan.c cine_crc.c cine_scale.c cine_trace.c cine_drawn.c cine_cie.c cine_false_color.c cine_level_ranges_driver.c cine_markers.c
// FROM: cine_markers_plan.c cine_menu_settings.c cine_memory.c cine_testkit_log.c cine_menu.c cine_menu_form.c cine_menu_rows.c cine_menu_digits.c
// FROM: cine_menu_number.c cine_menu_number_form.c cine_dialog.c cine_dialog_table.c cine_dialog_items.c
// FROM: cine_quick_menu.c fake_cine_page.c fake_magic_lantern.c fake_canon_dialog.c fake_canon_menu.c
#include <string>
#include "canon_test.h"
#include "fake_cine_page.h"

extern "C" {
#include "cine_menu.h"
#include "cine_quick.h"
}

using testing::Values;
using testing::WithParamInterface;

class QuickMenu : public CanonTest {
protected:
    void SetUp() override
    {
        CanonTest::SetUp();
        ml_begin();
        cine_page_menu_add();
        cine_memory.state = CINE_MEMORY_NO_CHANGE;
        wait(60);
    }
    // Nothing of ours is left when Canon closes its menu.
    void TearDown() override
    {
        canon_menu_closes();
        EXPECT_EQ(canon_dialogs(), 0u);
        EXPECT_FALSE(cine_video_page_is_busy());
        CanonTest::TearDown();
    }
    // The worker. Canon's task runs only when a test says so.
    static void wait(uint32_t ticks)
    {
        for (uint32_t tick = 0; tick < ticks; tick++) {
            cine_quick_menu_tick();
            ml.clock += 20;
            cine_page_tick();
            cine_video_page_tick();
        }
    }
    static bool first_page_is_open()
    {
        return canon.pages == 1 && canon_top()->dialog->number == cine_live_table_number(LIVE_MENU_PAGE) + CINE_PAGE_FIRST;
    }
};

// ---- Canon's key ----

TEST_F(QuickMenu, PressesCanonsMenuKeyAtOnce)
{
    cine_quick_menu_open();

    ASSERT_EQ(canon.posts, 1u);
    EXPECT_EQ(canon.posted[0].code, QUICK_CODE_MENU);
}

TEST_F(QuickMenu, LetsTheKeyGoAfterATenthOfASecond)
{
    cine_quick_menu_open();

    wait(5);

    ASSERT_EQ(canon.posts, 2u);
    EXPECT_EQ(canon.posted[1].code, QUICK_CODE_MENU + 1);
}

TEST_F(QuickMenu, SecondPressMeanwhileDoesNothing)
{
    cine_quick_menu_open();

    cine_quick_menu_open();

    EXPECT_EQ(canon.posts, 1u);
}

// ---- our page in Canon's menu ----

// The button was pressed, and Canon's menu has come.
class MenuOfCanon : public QuickMenu {
protected:
    void SetUp() override
    {
        QuickMenu::SetUp();
        cine_quick_menu_open();
        canon_menu_opens();
    }
};

TEST_F(MenuOfCanon, HasToStandForAMomentFirst)
{
    wait(14);

    EXPECT_EQ(canon_timers_wait(), 0u);
}

TEST_F(MenuOfCanon, GetsOurFirstPage)
{
    wait(20);
    canon_timers();

    EXPECT_TRUE(first_page_is_open());
}

TEST_F(MenuOfCanon, IsOurWorkOnlyUntilThePageIsOpen)
{
    wait(20);
    EXPECT_TRUE(cine_quick_menu_is_busy());

    canon_timers();
    wait(2);

    EXPECT_FALSE(cine_quick_menu_is_busy());
}

TEST_F(MenuOfCanon, GetsNoPageInAClip)
{
    *canon_ram(CINE_CLIP) = CINE_CLIP_RECORDS;

    wait(60);

    EXPECT_EQ(canon_timers_wait(), 0u);
}

TEST_F(MenuOfCanon, GetsThePageAfterTheClip)
{
    *canon_ram(CINE_CLIP) = CINE_CLIP_RECORDS;
    wait(60);

    *canon_ram(CINE_CLIP) = 0;
    wait(20);
    canon_timers();

    EXPECT_TRUE(first_page_is_open());
}

TEST_F(MenuOfCanon, GetsNoPageOverTheLivePicture)
{
    *canon_ram(CANON_LIVE_VIEW_DIALOG) = 0x1234;

    wait(60);

    EXPECT_EQ(canon_timers_wait(), 0u);
}

TEST_F(MenuOfCanon, KeepsThePageThatTheUserHasOpenedFaster)
{
    wait(20);
    canon_entry();
    const uint32_t page = canon_top()->handle;

    canon_timers();

    EXPECT_EQ(canon.pages, 1u);
    EXPECT_EQ(canon_top()->handle, page);
}

// ---- what can go wrong ----

TEST_F(QuickMenu, GivesUpAfterTwoSecondsWithoutCanonsMenu)
{
    cine_quick_menu_open();

    wait(101);

    EXPECT_FALSE(cine_quick_menu_is_busy());
}

TEST_F(QuickMenu, OpensNothingInAMenuThatComesLater)
{
    cine_quick_menu_open();
    wait(101);

    canon_menu_opens();
    wait(100);

    EXPECT_EQ(canon_timers_wait(), 0u);
}

struct Refusal {
    const char *name;
    void (*refuse)();
};

class RefusedTimer : public MenuOfCanon, public WithParamInterface<Refusal> {
protected:
    void SetUp() override
    {
        MenuOfCanon::SetUp();
        GetParam().refuse();
        wait(15);
    }
};

INSTANTIATE_TEST_SUITE_P(With, RefusedTimer, Values(
    Refusal{"AnOddAnswer", [] { canon.timer = {1, 0x17}; }}, Refusal{"NoAnswer", [] { canon.timer = {1, 0}; }},
    Refusal{"FewTimersLeft", [] { canon.spare = 8; }}, Refusal{"NoCountOfTheTimers", [] { canon.count = {1, 5}; }}), CaseName{});

TEST_P(RefusedTimer, OpensNothing)
{
    EXPECT_EQ(canon_timers_wait(), 0u);
}

TEST_P(RefusedTimer, IsAskedForAgain)
{
    wait(1);
    canon.spare = 20;
    wait(2);
    canon_timers();
    wait(5);

    EXPECT_EQ(canon.pages, 1u);
    EXPECT_FALSE(cine_quick_menu_is_busy());
}

TEST_F(MenuOfCanon, CancelledTimerEndsIt)
{
    wait(20);

    EXPECT_EQ(canon_timers_cancel(), 1u);
    wait(3);

    EXPECT_FALSE(cine_quick_menu_is_busy());
    EXPECT_EQ(canon.pages, 0u);
}

TEST_F(MenuOfCanon, TimerAfterTwoSecondsOpensNothing)
{
    wait(120);
    EXPECT_TRUE(cine_quick_menu_is_busy());

    canon_timers();
    wait(3);

    EXPECT_EQ(canon.pages, 0u);
    EXPECT_FALSE(cine_quick_menu_is_busy());
}

TEST_F(MenuOfCanon, TimerThatNeverComesIsGivenUp)
{
    wait(300);

    EXPECT_FALSE(cine_quick_menu_is_busy());
}

TEST_F(MenuOfCanon, TimerThatComesAfterThatOpensNothing)
{
    wait(300);

    canon_timers();

    EXPECT_EQ(canon.pages, 0u);
}

// ---- the row "Open Canon-Style Menu" of the page Cine ----

class OpenFromPageCine : public QuickMenu {
protected:
    void SetUp() override
    {
        QuickMenu::SetUp();
        ml.menu_open = 1;
        page_row_press(nullptr, "Open Canon-Style Menu", 1);
    }
    void open_our_page()
    {
        wait(40);
        canon_menu_opens();
        wait(20);
        canon_timers();
        wait(5);
        ASSERT_TRUE(first_page_is_open());
    }
    static void choose(const char *row, uint32_t value)
    {
        canon_set(canon_row(row)->number);
        canon_take(value);
    }
    static std::string value_in_magic_lantern(const char *row)
    {
        struct ml_look look;
        ml_row_look(ml_row(nullptr, row), &look);
        return look.value;
    }
};

TEST_F(OpenFromPageCine, ClosesMagicLanternsMenu)
{
    EXPECT_EQ(ml.menu_open, 0);
}

TEST_F(OpenFromPageCine, PressesCanonsMenuKey)
{
    wait(40);

    EXPECT_EQ(canon.posted[0].code, QUICK_CODE_MENU);
}

TEST_F(OpenFromPageCine, OpensOurFirstPage)
{
    open_our_page();
}

TEST_F(OpenFromPageCine, ChoiceThereStandsInMagicLanternsMenu)
{
    open_our_page();

    choose("WFM Function", CINE_KIND_HISTOGRAM);

    EXPECT_EQ(value_in_magic_lantern("WFM Function"), "Histogram");
}

TEST_F(OpenFromPageCine, DiagramThatIsSwitchedOnThereIsShown)
{
    open_our_page();

    choose("WFM: LCD", CINE_ON);
    wait(1);

    EXPECT_EQ(value_in_magic_lantern("WFM: LCD"), "1");
    EXPECT_EQ(ml_wants.level & ~CINE_READY_FOR_CLIP, CINE_WANT_SHOW);
}
