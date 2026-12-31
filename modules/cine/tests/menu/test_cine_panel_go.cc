// The way through the settings in the panel: what SET, the dial and a finger do on each line, and which change they ask
// for. This file only says what is to be changed; cine_panel.c does it.
// How to run it: README.md
// FROM: cine_panel_go.c cine_panel_lines.c cine_menu_rows.c cine_menu_settings.c cine_menu_digits.c
// FROM: cine_markers_plan.c cine_waveform_plan.c
#include <vector>
#include "case_name.h"
#include "panel_view.h"

using testing::ElementsAre;
using testing::Values;
using testing::WithParamInterface;

constexpr uint32_t HEAD = CINE_PANEL_HEAD, UP = 0, DOWN = 1;
// Rows of the first page, from 0
constexpr uint32_t OPACITY = 2, FUNCTION = 3, WAVEFORM_SETTINGS = 4;

class PanelWay : public testing::Test {
protected:
    struct cine_panel_way way = {};

    void stand_on(uint32_t page, uint32_t focus)
    {
        way.now = view_of(page);
        way.now.focus = focus;
        cine_video_panel_focus_fit(&way);
    }
    uint32_t press() { return cine_video_panel_focus_press(&way); }
    uint32_t press(uint32_t focus)
    {
        way.now.focus = focus;
        return press();
    }
    uint32_t tap(uint32_t place) { return cine_video_panel_place_tap(&way, place); }
    uint32_t tap_line(uint32_t line) { return tap(CINE_PANEL_LINE + line); }
};

// ---- the dial and the joystick ----

class FocusWay : public PanelWay {
protected:
    void SetUp() override { stand_on(CINE_PAGE_FIRST, 0); }

    // One of the fields of the view after each step, once around the seven lines and the head
    std::vector<uint32_t> focus_steps(uint32_t down)
    {
        std::vector<uint32_t> steps;
        for (uint32_t step = 0; step < 8; step++) {
            cine_video_panel_focus_move(&way, down);
            steps.push_back(way.now.focus);
        }
        return steps;
    }
    std::vector<uint32_t> first_line_steps(uint32_t down)
    {
        std::vector<uint32_t> steps;
        for (uint32_t step = 0; step < 8; step++) {
            cine_video_panel_focus_move(&way, down);
            steps.push_back(way.now.first);
        }
        return steps;
    }
};

TEST_F(FocusWay, DownGoesOverAllLinesAndTheHead)
{
    EXPECT_THAT(focus_steps(DOWN), ElementsAre(1, 2, 3, 4, 5, 6, HEAD, 0));
}

TEST_F(FocusWay, UpGoesOverTheHeadAndAllLines)
{
    EXPECT_THAT(focus_steps(UP), ElementsAre(HEAD, 6, 5, 4, 3, 2, 1, 0));
}

// Five lines are seen.
TEST_F(FocusWay, LinesMoveWhenTheFocusLeavesThemDownwards)
{
    EXPECT_THAT(first_line_steps(DOWN), ElementsAre(0, 0, 0, 0, 1, 2, 2, 0));
}

TEST_F(FocusWay, LinesMoveWhenTheFocusLeavesThemUpwards)
{
    EXPECT_THAT(first_line_steps(UP), ElementsAre(0, 2, 2, 2, 2, 2, 1, 0));
}

TEST_F(FocusWay, StepTakesTheReasonOfAGrayRowAway)
{
    way.now.note = 1;

    cine_video_panel_focus_move(&way, DOWN);

    EXPECT_EQ(way.now.note, 0u);
}

// ---- SET ----

// The list is On, Off.
TEST_F(PanelWay, SetOnAShortListAsksForTheNextValue)
{
    settings[CINE_SET_SCOPE_REAR] = 1;
    stand_on(CINE_PAGE_FIRST, 0);

    EXPECT_EQ(press(), CINE_PANEL_CHOOSES);

    EXPECT_EQ(way.setting, CINE_SET_SCOPE_REAR);
    EXPECT_EQ(way.value, 1u);
    EXPECT_EQ(way.now.list, 0u);
}

TEST_F(PanelWay, SetOnTheLastValueOfAShortListAsksForTheFirst)
{
    settings[CINE_SET_SCOPE_REAR] = 0;
    stand_on(CINE_PAGE_FIRST, 0);

    EXPECT_EQ(press(), CINE_PANEL_CHOOSES);

    EXPECT_EQ(way.value, 0u);
}

TEST_F(PanelWay, SetOnALongListOpensItAtTheValueInUse)
{
    settings[CINE_SET_SCOPE_OPACITY] = 5;
    stand_on(CINE_PAGE_FIRST, OPACITY);

    EXPECT_EQ(press(), CINE_PANEL_GOES_ON);

    EXPECT_EQ(way.now.list, OPACITY + 1);
    EXPECT_EQ(way.now.focus, 5u);
    EXPECT_EQ(way.now.first, 1u);
}

TEST_F(PanelWay, SetInAListAsksForTheValueAndGoesBackToTheRow)
{
    stand_on(CINE_PAGE_FIRST, FUNCTION);
    press();

    EXPECT_EQ(press(CINE_KIND_CIE), CINE_PANEL_CHOOSES);

    EXPECT_EQ(way.setting, CINE_SET_SCOPE_KIND);
    EXPECT_EQ(way.value, CINE_KIND_CIE);
    EXPECT_EQ(way.now.list, 0u);
    EXPECT_EQ(way.now.focus, FUNCTION);
}

TEST_F(PanelWay, SetOnTheHeadOfAListGoesBackWithoutAChange)
{
    stand_on(CINE_PAGE_FIRST, FUNCTION);
    press();

    EXPECT_EQ(press(HEAD), CINE_PANEL_GOES_ON);

    EXPECT_EQ(way.now.list, 0u);
    EXPECT_EQ(way.now.focus, FUNCTION);
}

TEST_F(PanelWay, SetOnARowThatOpensAPageGoesThere)
{
    stand_on(CINE_PAGE_FIRST, WAVEFORM_SETTINGS);

    EXPECT_EQ(press(), CINE_PANEL_GOES_ON);

    EXPECT_EQ(way.now.page, CINE_PAGE_WAVEFORM);
    EXPECT_EQ(way.now.focus, 0u);
    EXPECT_EQ(way.depth, 1u);
}

TEST_F(PanelWay, SetOnTheHeadOfAPageGoesBackToItsRow)
{
    stand_on(CINE_PAGE_FIRST, WAVEFORM_SETTINGS);
    press();

    EXPECT_EQ(press(HEAD), CINE_PANEL_GOES_ON);

    EXPECT_EQ(way.now.page, CINE_PAGE_FIRST);
    EXPECT_EQ(way.now.focus, WAVEFORM_SETTINGS);
    EXPECT_EQ(way.depth, 0u);
}

TEST_F(PanelWay, SetOnTheHeadOfTheFirstPageCloses)
{
    stand_on(CINE_PAGE_FIRST, HEAD);

    EXPECT_EQ(press(), CINE_PANEL_CLOSES);
}

TEST_F(PanelWay, SetOnSelectLineOpensTheRowForIt)
{
    settings[CINE_SET_WAVEFORM_TYPE] = CINE_TYPE_ONE_LINE;
    stand_on(CINE_PAGE_WAVEFORM, 6);

    EXPECT_EQ(press(), CINE_PANEL_OPENS_LINE);
}

TEST_F(PanelWay, SetOnResetPositionAsksForIt)
{
    move_diagram(0);
    stand_on(CINE_PAGE_TOUCH, 5);

    EXPECT_EQ(press(), CINE_PANEL_RESETS);
}

TEST_F(PanelWay, SetOnAGrayRowOnlySaysWhy)
{
    stand_on(CINE_PAGE_CENTER, 1);

    EXPECT_EQ(press(), CINE_PANEL_GOES_ON);

    EXPECT_EQ(way.now.note, 2u);
    EXPECT_EQ(way.now.page, CINE_PAGE_CENTER);
}

// Another place has changed the settings meanwhile.
TEST_F(PanelWay, SetInTheListOfARowThatIsGrayNowOnlySaysWhy)
{
    settings[CINE_SET_MARKER_CENTER] = MARKER_RED;
    stand_on(CINE_PAGE_CENTER, 1);
    way.now.list = 2;
    settings[CINE_SET_MARKER_CENTER] = 0;

    EXPECT_EQ(press(0), CINE_PANEL_GOES_ON);

    EXPECT_EQ(way.now.list, 0u);
    EXPECT_EQ(way.now.note, 2u);
}

TEST_F(PanelWay, PageDeeperThanThereIsRoomForDoesNotOpen)
{
    stand_on(CINE_PAGE_FIRST, WAVEFORM_SETTINGS);
    way.depth = CINE_PANEL_DEPTH;

    EXPECT_EQ(press(), CINE_PANEL_GOES_ON);

    EXPECT_EQ(way.now.page, CINE_PAGE_FIRST);
    EXPECT_EQ(way.depth, CINE_PANEL_DEPTH);
}

// ---- a finger ----

TEST_F(PanelWay, TapOnALineIsSetOnIt)
{
    stand_on(CINE_PAGE_FIRST, 0);

    EXPECT_EQ(tap_line(1), CINE_PANEL_CHOOSES);

    EXPECT_EQ(way.setting, CINE_SET_SCOPE_FINDER);
    EXPECT_EQ(way.now.focus, 1u);
}

TEST_F(PanelWay, TapOnALineCountsFromTheFirstOneThatIsSeen)
{
    stand_on(CINE_PAGE_FIRST, 6);

    EXPECT_EQ(tap_line(4), CINE_PANEL_GOES_ON);

    EXPECT_EQ(way.now.page, CINE_PAGE_EXTENDED);
}

TEST_F(PanelWay, ArrowTurnsToTheLastLinesAndNotFurther)
{
    stand_on(CINE_PAGE_FIRST, 0);

    tap(CINE_PANEL_DOWN);
    EXPECT_EQ(way.now.first, 2u);

    tap(CINE_PANEL_DOWN);
    EXPECT_EQ(way.now.first, 2u);
}

TEST_F(PanelWay, ArrowTurnsBackToTheFirstLineAndNotFurther)
{
    stand_on(CINE_PAGE_FIRST, 6);

    tap(CINE_PANEL_UP);
    EXPECT_EQ(way.now.first, 0u);

    tap(CINE_PANEL_UP);
    EXPECT_EQ(way.now.first, 0u);
}

// 16 values, five on a screen
TEST_F(PanelWay, ArrowTurnsAWholeScreenOfALongList)
{
    settings[CINE_SET_MARKER_ASPECT] = MARKER_RED;
    stand_on(CINE_PAGE_FRAMES, 1);
    press();

    tap(CINE_PANEL_DOWN);
    tap(CINE_PANEL_DOWN);
    EXPECT_EQ(way.now.first, 10u);

    tap(CINE_PANEL_UP);
    EXPECT_EQ(way.now.first, 5u);
}

TEST_F(PanelWay, TapOnBackGoesBackThroughAllPages)
{
    stand_on(CINE_PAGE_FIRST, 6);
    press();
    press(1);
    ASSERT_EQ(way.now.page, CINE_PAGE_TRACE);

    tap(CINE_PANEL_BACK);
    EXPECT_EQ(way.now.page, CINE_PAGE_EXTENDED);
    EXPECT_EQ(way.now.focus, 1u);

    tap(CINE_PANEL_BACK);
    EXPECT_EQ(way.now.page, CINE_PAGE_FIRST);
    EXPECT_EQ(way.now.focus, 6u);
}

TEST_F(PanelWay, TapOnTheXClosesFromEveryPage)
{
    stand_on(CINE_PAGE_TRACE, 0);

    EXPECT_EQ(tap(CINE_PANEL_CLOSE), CINE_PANEL_CLOSES);
}

struct Place {
    const char *name;
    uint32_t place;
};

class TapOnNothing : public PanelWay, public WithParamInterface<Place> {};

// The page has three lines, and there is none before it.
INSTANTIATE_TEST_SUITE_P(Is, TapOnNothing, Values(
    Place{"TheTitle", CINE_PANEL_NOTHING}, Place{"BehindTheLastLine", CINE_PANEL_LINE + 3},
    Place{"BelowThePanel", CINE_PANEL_LINE + CINE_PANEL_LINES}, Place{"Back", CINE_PANEL_BACK},
    Place{"DownOnAShortPage", CINE_PANEL_DOWN}), CaseName{});

TEST_P(TapOnNothing, LeavesEverythingAsItIs)
{
    stand_on(CINE_PAGE_TRACE, 1);

    EXPECT_EQ(tap(GetParam().place), CINE_PANEL_GOES_ON);

    EXPECT_EQ(way.now.page, CINE_PAGE_TRACE);
    EXPECT_EQ(way.now.focus, 1u);
    EXPECT_EQ(way.now.first, 0u);
}

// ---- lines that have gone ----

TEST_F(PanelWay, FocusStaysWhileItsLineIsThere)
{
    move_diagram(0);
    stand_on(CINE_PAGE_TOUCH, 5);
    way.now.note = 6;

    cine_video_panel_focus_fit(&way);

    EXPECT_EQ(way.now.focus, 5u);
    EXPECT_EQ(way.now.first, 1u);
    EXPECT_EQ(way.now.note, 6u);
}

TEST_F(PanelWay, FocusGoesToTheLastLineWhenItsOwnHasGone)
{
    move_diagram(0);
    stand_on(CINE_PAGE_TOUCH, 5);
    way.now.note = 6;

    cine_positions_reset();
    cine_video_panel_focus_fit(&way);

    EXPECT_EQ(way.now.focus, 4u);
    EXPECT_EQ(way.now.first, 0u);
    EXPECT_EQ(way.now.note, 0u);
}

class PageWithoutALine : public PanelWay {
protected:
    void SetUp() override { stand_on(63, 0); }
};

TEST_F(PageWithoutALine, HasTheFocusOnTheHead)
{
    EXPECT_EQ(way.now.focus, HEAD);
    EXPECT_EQ(way.now.first, 0u);
}

TEST_F(PageWithoutALine, LeavesTheWayOut)
{
    EXPECT_EQ(press(), CINE_PANEL_CLOSES);
}

TEST_F(PageWithoutALine, KeepsTheFocusOnTheHeadWithEachStep)
{
    cine_video_panel_focus_move(&way, UP);

    EXPECT_EQ(way.now.focus, HEAD);
}
