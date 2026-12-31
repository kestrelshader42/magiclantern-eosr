// The panel with the settings while a clip runs: at which side it opens, when a ground lies under it, what a key or a
// finger changes, and when nothing is changed.
// How to run it: README.md
// FROM: cine_panel.c cine_panel_go.c cine_panel_lines.c cine_menu_rows.c cine_menu_settings.c cine_menu_digits.c
// FROM: cine_markers_plan.c cine_waveform_plan.c
#include "case_name.h"
#include "panel_view.h"

extern "C" {
#include "cine_quick.h"
#include "cine_menu_canon_api.h"
}

using testing::Values;
using testing::WithParamInterface;

static uint32_t clip = CINE_CLIP_RECORDS;
static bool menu_page_opens;

extern "C" {
uint32_t cine_video_page_is_busy(void) { return menu_page_opens; }
const struct quick_row_api cine_quick_row_api = [] {
    struct quick_row_api api = {};
    api.read = [](uint32_t address) { return address == CINE_CLIP ? clip : 0u; };
    return api;
}();
}

static const PanelView &panel = cine_panel_state.way.now;

// ---- its side, and the ground under it ----

struct Diagram {
    const char *name;
    int on, kind, left, size;
    uint32_t place;                  // 0: at its side
    uint32_t right, solid;           // of the panel
};

class PanelSide : public testing::TestWithParam<Diagram> {
protected:
    static bool like_vector() { return CINE_KIND_LIKE_VECTOR(uint32_t(GetParam().kind)); }
    static int &side() { return settings[like_vector() ? CINE_SET_VECTOR_SIDE : CINE_SET_WAVEFORM_SIDE]; }

    static void show_diagram(uint32_t display)
    {
        settings[CINE_SET_SCOPE_REAR + display] = GetParam().on;
        settings[CINE_SET_SCOPE_KIND] = GetParam().kind;
        settings[like_vector() ? CINE_SET_VECTOR_SIZE : CINE_SET_WAVEFORM_SIZE] = GetParam().size;
        side() = GetParam().left;
        cine_position_choose(like_vector(), GetParam().place);
    }
};

INSTANTIATE_TEST_SUITE_P(With, PanelSide, Values(
    Diagram{"NoDiagram", 0, CINE_KIND_WAVEFORM, 0, 0, 0, 0, 0},
    Diagram{"NoDiagramAndLeftChosen", 0, CINE_KIND_WAVEFORM, 1, 0, 0, 0, 0},
    Diagram{"WaveformRight", 1, CINE_KIND_WAVEFORM, 0, 0, 0, 0, 0},
    Diagram{"WaveformLeft", 1, CINE_KIND_WAVEFORM, 1, 0, 0, 1, 0},
    Diagram{"LargeWaveform", 1, CINE_KIND_WAVEFORM, 0, 1, 0, 0, 1},
    Diagram{"VectorscopeLeft", 1, CINE_KIND_VECTOR, 1, 0, 0, 1, 0},
    Diagram{"CieDiagramInFullscreen", 1, CINE_KIND_CIE, 1, 2, 0, 1, 1},
    Diagram{"HistogramRight", 1, CINE_KIND_HISTOGRAM, 0, 0, 0, 0, 0},
    Diagram{"WaveformMovedToTheLeft", 1, CINE_KIND_WAVEFORM, 0, 0, CINE_PLACE(100u, 200u), 1, 1},
    Diagram{"VectorscopeMovedToTheRight", 1, CINE_KIND_VECTOR, 1, 0, CINE_PLACE(800u, 200u), 0, 1}), CaseName{});

TEST_P(PanelSide, IsBesideTheDiagramOnTheRearScreen)
{
    show_diagram(REAR);

    cine_video_panel_open(REAR);

    EXPECT_EQ(panel.right, GetParam().right);
    EXPECT_EQ(panel.solid, GetParam().solid);
}

// A place on the rear screen does not count there, and it always has a ground.
TEST_P(PanelSide, IsBesideTheUsualPlaceInTheViewfinder)
{
    show_diagram(FINDER);

    cine_video_panel_open(FINDER);

    EXPECT_EQ(panel.right, uint32_t(GetParam().on && GetParam().left));
    EXPECT_EQ(panel.solid, 1u);
}

// No line goes away from under a finger.
TEST_P(PanelSide, StaysAndGetsAGroundWhenTheDiagramComesThere)
{
    show_diagram(REAR);
    cine_video_panel_open(REAR);

    settings[CINE_SET_SCOPE_REAR] = 1;
    cine_position_choose(like_vector(), 0);
    side() = !GetParam().right;
    cine_video_panel_tick(REAR);

    EXPECT_EQ(panel.right, GetParam().right);
    EXPECT_EQ(panel.solid, 1u);
}

TEST_P(PanelSide, StaysInTheViewfinderToo)
{
    show_diagram(FINDER);
    cine_video_panel_open(FINDER);
    const uint32_t right = panel.right;

    settings[CINE_SET_SCOPE_FINDER] = 1;
    cine_position_choose(like_vector(), 0);
    side() = !right;
    cine_video_panel_tick(FINDER);

    EXPECT_EQ(panel.right, right);
}

struct FinderPlace {
    const char *name;
    int left;                        // the setting
    uint32_t rear, finder;           // columns: points of the rear screen, eighths of the viewfinder
    uint32_t right;
};

class MovedInTheViewfinder : public testing::TestWithParam<FinderPlace> {};

INSTANTIATE_TEST_SUITE_P(To, MovedInTheViewfinder, Values(
    FinderPlace{"TheLeft", 0, 800, 3, 1}, FinderPlace{"TheRight", 1, 100, 5, 0}), CaseName{});

TEST_P(MovedInTheViewfinder, PlaceThereCountsAndNotThatOfTheRearScreen)
{
    settings[CINE_SET_SCOPE_FINDER] = 1;
    settings[CINE_SET_WAVEFORM_SIDE] = GetParam().left;
    cine_position_choose(0, CINE_PLACE(GetParam().rear, 200u));
    cine_position_choose(CINE_PLACE_FINDER, CINE_FINDER_WIDTH * GetParam().finder / 8 / 8 | 50 << 8);

    cine_video_panel_open(FINDER);

    EXPECT_EQ(panel.right, GetParam().right);
}

// ---- what it changes ----

class OpenPanel : public testing::Test {
protected:
    void SetUp() override { cine_video_panel_open(REAR); }

    // In steps of the screen: the middle of a line, or of the X
    static uint32_t tap_line(uint32_t line) { return cine_video_panel_finger_take(100, 92 + 40 * line); }
    static uint32_t tap_close() { return cine_video_panel_finger_take(326, 92); }
    static void wait(uint32_t ticks)
    {
        while (ticks--)
            cine_video_panel_tick(REAR);
    }
};

TEST_F(OpenPanel, BeginsWithTheFirstPageAndItsFirstRow)
{
    EXPECT_EQ(cine_panel_state.word, view_of(CINE_PAGE_FIRST).word);
}

// Canon's own task reads this one word.
TEST_F(OpenPanel, WordForCanonsTaskFollowsWithTheNextTick)
{
    cine_video_panel_key_press(QUICK_KEY_RIGHT);
    EXPECT_EQ(cine_panel_state.word, view_of(CINE_PAGE_FIRST).word);

    wait(1);
    EXPECT_EQ(cine_panel_state.word, panel.word);
    EXPECT_EQ(panel.focus, 1u);
}

TEST_F(OpenPanel, KeysMoveTheFocus)
{
    EXPECT_EQ(cine_video_panel_key_press(QUICK_KEY_RIGHT), CINE_PANEL_GOES_ON);
    EXPECT_EQ(panel.focus, 1u);

    EXPECT_EQ(cine_video_panel_key_press(QUICK_KEY_LEFT), CINE_PANEL_GOES_ON);
    EXPECT_EQ(panel.focus, 0u);
}

TEST_F(OpenPanel, SetChangesTheValueOfTheRow)
{
    EXPECT_EQ(cine_video_panel_key_press(QUICK_KEY_SET), CINE_PANEL_CHOOSES);

    EXPECT_EQ(settings[CINE_SET_SCOPE_REAR], 1);
}

TEST_F(OpenPanel, SetInAListTakesTheValueWithTheFocus)
{
    settings[CINE_SET_SCOPE_OPACITY] = 5;
    cine_panel_state.way.now.focus = 2;
    cine_video_panel_key_press(QUICK_KEY_SET);
    cine_video_panel_key_press(QUICK_KEY_LEFT);

    EXPECT_EQ(cine_video_panel_key_press(QUICK_KEY_SET), CINE_PANEL_CHOOSES);

    EXPECT_EQ(settings[CINE_SET_SCOPE_OPACITY], 4);
    EXPECT_EQ(panel.focus, 2u);
}

TEST_F(OpenPanel, SetOnTheXSaysThatItCloses)
{
    cine_video_panel_key_press(QUICK_KEY_LEFT);
    ASSERT_EQ(panel.focus, CINE_PANEL_HEAD);

    EXPECT_EQ(cine_video_panel_key_press(QUICK_KEY_SET), CINE_PANEL_CLOSES);
}

TEST_F(OpenPanel, TapChangesTheValueOfItsLine)
{
    EXPECT_EQ(tap_line(2), CINE_PANEL_CHOOSES);

    EXPECT_EQ(settings[CINE_SET_SCOPE_FINDER], 1);
}

TEST_F(OpenPanel, TapAtTheRightSideCountsFromThere)
{
    cine_panel_state.way.now.right = 1;
    wait(1);

    EXPECT_EQ(cine_video_panel_finger_take(260, 132), CINE_PANEL_CHOOSES);

    EXPECT_EQ(settings[CINE_SET_SCOPE_REAR], 1);
}

TEST_F(OpenPanel, TapLeftOfItOrAboveItChangesNothing)
{
    EXPECT_EQ(cine_video_panel_finger_take(3, 132), CINE_PANEL_GOES_ON);
    EXPECT_EQ(cine_video_panel_finger_take(100, 71), CINE_PANEL_GOES_ON);

    EXPECT_EQ(cine_settings_changes, 0u);
}

TEST_F(OpenPanel, ResetPositionPutsBothDiagramsBack)
{
    move_diagram(0);
    move_diagram(1);
    cine_panel_state.way.now.page = CINE_PAGE_TOUCH;
    cine_panel_state.way.now.focus = 5;

    EXPECT_EQ(cine_video_panel_key_press(QUICK_KEY_SET), CINE_PANEL_RESETS);

    EXPECT_EQ(cine_position_read(0), 0u);
    EXPECT_EQ(cine_position_read(1), 0u);
}

TEST_F(OpenPanel, FocusIsOnALineAfterResetPositionHasGone)
{
    move_diagram(0);
    cine_panel_state.way.now.page = CINE_PAGE_TOUCH;
    cine_panel_state.way.now.focus = 5;
    cine_video_panel_key_press(QUICK_KEY_SET);

    wait(1);

    EXPECT_EQ(panel.focus, 4u);
}

// ---- moments in which nothing is changed ----

struct Moment {
    const char *name;
    uint32_t clip;
    bool menu_page_opens;
    int value;                       // of the row after a tap
};

class TapInAMoment : public OpenPanel, public WithParamInterface<Moment> {
protected:
    void SetUp() override
    {
        OpenPanel::SetUp();
        clip = GetParam().clip;
        menu_page_opens = GetParam().menu_page_opens;
    }
};

INSTANTIATE_TEST_SUITE_P(When, TapInAMoment, Values(
    Moment{"TheClipRuns", 3, false, 1}, Moment{"TheClipHasEnded", 0, false, 1},
    Moment{"AClipBegins", 1, false, 0}, Moment{"AClipEnds", 2, false, 0},
    Moment{"APageOfTheMenuOpens", 3, true, 0}), CaseName{});

TEST_P(TapInAMoment, ChangesTheValueOnlyWhenThatIsSafe)
{
    tap_line(1);

    EXPECT_EQ(settings[CINE_SET_SCOPE_REAR], GetParam().value);
}

TEST_P(TapInAMoment, OnTheXClosesAlways)
{
    EXPECT_EQ(tap_close(), CINE_PANEL_CLOSES);
}

// ---- the reason of a gray row ----

class NoteOfAGrayRow : public OpenPanel {
protected:
    // "Center Marker Type" while there is no center marker
    void SetUp() override
    {
        OpenPanel::SetUp();
        cine_panel_state.way.now.page = CINE_PAGE_CENTER;
        wait(1);
        tap_line(2);
    }
};

TEST_F(NoteOfAGrayRow, StaysForTwoSeconds)
{
    wait(99);
    EXPECT_EQ(panel.note, 2u);

    wait(1);
    EXPECT_EQ(panel.note, 0u);
}

TEST_F(NoteOfAGrayRow, BeginsAnewWithTheNextTap)
{
    wait(99);

    tap_line(2);
    wait(99);

    EXPECT_EQ(panel.note, 2u);
}

// ---- for the quick row ----

struct Box {
    const char *name;
    uint32_t page, right, box;
};

class PanelBox : public testing::TestWithParam<Box> {};

INSTANTIATE_TEST_SUITE_P(Of, PanelBox, Values(
    Box{"AFullPageAtTheLeft", CINE_PAGE_FIRST, 0, QUICK_BOX(4u, 72u, 344u, 240u)},
    Box{"AFullPageAtTheRight", CINE_PAGE_FIRST, 1, QUICK_BOX(248u, 72u, 344u, 240u)},
    Box{"AShortPage", CINE_PAGE_TRACE, 0, QUICK_BOX(4u, 72u, 344u, 160u)}), CaseName{});

TEST_P(PanelBox, IsWhereAFingerIsOurs)
{
    PanelView view = view_of(GetParam().page);
    view.right = GetParam().right;

    EXPECT_EQ(cine_video_panel_box(view.word), GetParam().box);
}

TEST(PanelPicture, IsThatOfTheViewOnItsDisplay)
{
    const uint32_t view[LIVE_VIEW_WORDS] = {FINDER, view_of(CINE_PAGE_FIRST).word, 540, 0};
    struct live_dialog_item items[CINE_PANEL_ITEMS] = {};

    EXPECT_EQ(cine_video_panel_draw(view, items), 23u);

    EXPECT_EQ(items[0].kind, LIVE_ITEM_GROUND);
    EXPECT_EQ(items[0].x, 46);
}
