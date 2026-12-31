// A tap on the diagram on the rear screen changes its size, when the row "Tap on Scope" of the menu says so. A finger on one of Canon's own
// buttons stays Canon's, also over a large diagram.
// How to run it: README.md
// FROM: cine_quick_tap.c cine_quick_drag.c cine_quick_touch.c cine_quick_hold.c cine_quick_keys.c cine_waveform_plan.c cine_menu_settings.c cine_markers_plan.c
#include <gmock/gmock.h>
#include "case_name.h"
#include "fake_cine_settings.h"
#include "fake_displayed_diagram.h"
#include "fake_quick_events.h"

extern "C" {
uint32_t cine_quick_row_needs_keys(void) { return camera.row_wants_keys; }
uint32_t cine_quick_row_can_move_diagram(void) { return camera.diagram_moves; }
}

using testing::Values;
using testing::WithParamInterface;

constexpr uint32_t OURS = 1, CANONS = 0;
constexpr uint32_t THREE_SECONDS = 150;  // in ticks

class TappedDiagram : public testing::Test {
protected:
    TappedDiagram()
    {
        settings[CINE_SET_SCOPE_REAR] = 1;
        settings[CINE_SET_SCOPE_TAP] = CINE_TAP_TWICE;
        show(CINE_KIND_WAVEFORM, WAVEFORM);
    }
    static void show(uint32_t kind, uint32_t choice)
    {
        settings[CINE_SET_SCOPE_KIND] = kind;
        diagram.show(choice);
        wait(1);
    }
    // The worker, as cine_quick_row.c does it
    static void wait(uint32_t ticks)
    {
        for (uint32_t tick = 0; tick < ticks; tick++) {
            const uint32_t tapped = cine_quick_touch_tick();
            cine_quick_drag_tick(place_is_free);
            cine_quick_touch_state.box[QUICK_AT_DIAGRAM] = cine_quick_tap_box_update(rear_screen);
            if (tapped)
                cine_quick_tap_resize(tapped);
        }
    }
    static uint32_t tap(Spot at)
    {
        const uint32_t owner = touch(FINGER_DOWN, at);
        touch(FINGER_UP, at);
        wait(1);
        return owner;
    }
    static Spot middle() { return {step_of_column(diagram.middle_x()), step_of_line(diagram.middle_y())}; }

    static inline bool place_is_free = false;
    static inline uint32_t rear_screen = 1;  // the live picture is there, with nothing over it
};

// ---- the sizes ----

struct Kind {
    const char *name;
    uint32_t kind, choice;
    uint32_t setting, other;  // its size, and that of the other window
};

class TapOnA : public TappedDiagram, public WithParamInterface<Kind> {
protected:
    TapOnA() { show(GetParam().kind, GetParam().choice); }
};

INSTANTIATE_TEST_SUITE_P(Diagram, TapOnA, Values(
    Kind{"Waveform", CINE_KIND_WAVEFORM, CINE_LINE, CINE_SET_WAVEFORM_SIZE, CINE_SET_VECTOR_SIZE},
    Kind{"Vectorscope", CINE_KIND_VECTOR, CINE_VECTOR, CINE_SET_VECTOR_SIZE, CINE_SET_WAVEFORM_SIZE},
    Kind{"Histogram", CINE_KIND_HISTOGRAM, CINE_HISTOGRAM, CINE_SET_WAVEFORM_SIZE, CINE_SET_VECTOR_SIZE},
    Kind{"CieDiagram", CINE_KIND_CIE, CINE_CIE, CINE_SET_VECTOR_SIZE, CINE_SET_WAVEFORM_SIZE}), CaseName{});

TEST_P(TapOnA, MakesItTwiceAsLarge)
{
    EXPECT_EQ(tap(middle()), OURS);

    EXPECT_EQ(settings[GetParam().setting], CINE_TWICE);
}

TEST_P(TapOnA, LeavesTheSizeOfTheOtherOne)
{
    tap(middle());

    EXPECT_EQ(settings[GetParam().other], CINE_NORMAL);
}

struct Sizes {
    const char *name;
    int tap, before, after;
};

class SizeAfterATap : public TappedDiagram, public WithParamInterface<Sizes> {};

INSTANTIATE_TEST_SUITE_P(Goes, SizeAfterATap, Values(
    Sizes{"FromTwiceToNormal", CINE_TAP_TWICE, CINE_TWICE, CINE_NORMAL},
    // A Fullscreen that was chosen in the menu ends with a tap in any case.
    Sizes{"FromFullscreenToNormal", CINE_TAP_TWICE, CINE_FULLSCREEN, CINE_NORMAL},
    Sizes{"FromNormalToTwiceWithFullscreen", CINE_TAP_FULLSCREEN, CINE_NORMAL, CINE_TWICE},
    Sizes{"FromTwiceToFullscreen", CINE_TAP_FULLSCREEN, CINE_TWICE, CINE_FULLSCREEN},
    Sizes{"FromFullscreenToNormalWithFullscreen", CINE_TAP_FULLSCREEN, CINE_FULLSCREEN, CINE_NORMAL}), CaseName{});

TEST_P(SizeAfterATap, AsTheMenuSays)
{
    settings[CINE_SET_SCOPE_TAP] = GetParam().tap;
    settings[CINE_SET_WAVEFORM_SIZE] = GetParam().before;

    tap(middle());

    EXPECT_EQ(settings[CINE_SET_WAVEFORM_SIZE], GetParam().after);
}

// The display cannot make its cells any larger.
TEST_F(TappedDiagram, VectorscopeWithGainFourKeepsItsSize)
{
    show(CINE_KIND_VECTOR, VECTORSCOPE);
    settings[CINE_SET_SCOPE_TAP] = CINE_TAP_FULLSCREEN;
    settings[CINE_SET_VECTOR_GAIN] = CINE_GAIN_FOUR;

    EXPECT_EQ(tap(middle()), OURS);

    EXPECT_EQ(settings[CINE_SET_VECTOR_SIZE], CINE_NORMAL);
}

// ---- when a tap changes nothing ----

TEST_F(TappedDiagram, TapIsCanonsWhenTheMenuSaysOff)
{
    settings[CINE_SET_SCOPE_TAP] = CINE_TAP_OFF;
    wait(1);

    EXPECT_EQ(tap(middle()), CANONS);
    EXPECT_EQ(settings[CINE_SET_WAVEFORM_SIZE], CINE_NORMAL);
}

TEST_F(TappedDiagram, TapThatBeganBeforeTheMenuSaidOffChangesNothing)
{
    touch(FINGER_DOWN, middle());
    touch(FINGER_UP, middle());
    settings[CINE_SET_SCOPE_TAP] = CINE_TAP_OFF;
    wait(1);

    EXPECT_EQ(settings[CINE_SET_WAVEFORM_SIZE], CINE_NORMAL);
}

TEST_F(TappedDiagram, TapWhileAPageOfTheMenuIsOpenChangesNothing)
{
    menu_page_is_open = true;

    EXPECT_EQ(tap(middle()), OURS);

    EXPECT_EQ(settings[CINE_SET_WAVEFORM_SIZE], CINE_NORMAL);
}

TEST_F(TappedDiagram, LongPressChangesNothing)
{
    touch(FINGER_DOWN, middle());
    wait(60);
    touch(FINGER_UP, middle());
    wait(1);

    EXPECT_EQ(settings[CINE_SET_WAVEFORM_SIZE], CINE_NORMAL);
}

struct Way {
    const char *name;
    uint32_t steps;
    int size;
};

class FingerOnAFreeDiagram : public TappedDiagram, public WithParamInterface<Way> {
protected:
    FingerOnAFreeDiagram() { place_is_free = true; }
};

INSTANTIATE_TEST_SUITE_P(Over, FingerOnAFreeDiagram, Values(
    Way{"NoStep", 0, CINE_TWICE}, Way{"EightSteps", 8, CINE_TWICE}, Way{"NineSteps", 9, CINE_NORMAL},
    Way{"TwentyEightSteps", 28, CINE_NORMAL}), CaseName{});

TEST_P(FingerOnAFreeDiagram, EitherTapsOrMovesIt)
{
    touch(FINGER_DOWN, middle());
    wait(2);
    touch(FINGER_UP, {middle().x - GetParam().steps, middle().y});
    wait(1);

    EXPECT_EQ(settings[CINE_SET_WAVEFORM_SIZE], GetParam().size);
}

// ---- which part of the screen is ours ----

struct Button {
    const char *name;
    Spot at;
};

class ButtonOfCanons : public TappedDiagram, public WithParamInterface<Button> {};

INSTANTIATE_TEST_SUITE_P(For, ButtonOfCanons, Values(
    Button{"QuickControl", {674, 30}}, Button{"Recording", {600, 100}}, Button{"FocusMode", {600, 140}},
    Button{"Magnifier", {674, 390}}, Button{"AfMethod", {50, 380}}, Button{"ExposureMode", {50, 40}},
    Button{"UpperLine", {530, 30}}, Button{"Exposure", {300, 440}}, Button{"Iso", {600, 440}}), CaseName{});

TEST_P(ButtonOfCanons, IsNeverCoveredByALargeDiagram)
{
    diagram.show(WAVEFORM_FULL);
    wait(1);

    EXPECT_EQ(tap(GetParam().at), CANONS);
}

struct Corner {
    const char *name;
    Spot diagram;  // its corner, in points of the screen
    Spot at;
    uint32_t owner;
};

// A diagram that covers a corner of the screen: ours is only the part between Canon's own fields.
class EdgeOfOurPart : public TappedDiagram, public WithParamInterface<Corner> {
protected:
    EdgeOfOurPart()
    {
        diagram.show(VECTORSCOPE_FULL);
        diagram.stands_at(GetParam().diagram.x, GetParam().diagram.y);
        wait(1);
    }
};

constexpr Spot TOP_LEFT = {0, 0}, BOTTOM_RIGHT = {CINE_REAR_WIDTH - 512, CINE_REAR_HEIGHT - 512};
INSTANTIATE_TEST_SUITE_P(Is, EdgeOfOurPart, Values(
    Corner{"FirstColumn", TOP_LEFT, {104, 200}, OURS}, Corner{"BeforeTheFirstColumn", TOP_LEFT, {103, 200}, CANONS},
    Corner{"FirstLine", TOP_LEFT, {200, 76}, OURS}, Corner{"AboveTheFirstLine", TOP_LEFT, {200, 75}, CANONS},
    Corner{"LastColumn", BOTTOM_RIGHT, {591, 200}, OURS}, Corner{"BehindTheLastColumn", BOTTOM_RIGHT, {592, 200}, CANONS},
    Corner{"LastLine", BOTTOM_RIGHT, {500, 419}, OURS}, Corner{"BelowTheLastLine", BOTTOM_RIGHT, {500, 420}, CANONS}), CaseName{});

TEST_P(EdgeOfOurPart, BesideCanonsFields)
{
    EXPECT_EQ(tap(GetParam().at), GetParam().owner);
}

TEST_F(TappedDiagram, DiagramBelowOurPartHasNoField)
{
    diagram.stands_at(0, CINE_REAR_HEIGHT - 4);

    EXPECT_EQ(cine_quick_tap_box_update(1), 0u);
}

TEST_F(TappedDiagram, NoFieldWithoutTheLivePictureOnTheRearScreen)
{
    EXPECT_EQ(cine_quick_tap_box_update(0), 0u);
}

TEST_F(TappedDiagram, NoFieldWhenTheDiagramIsOffOnTheRearScreen)
{
    settings[CINE_SET_SCOPE_REAR] = 0;

    EXPECT_EQ(cine_quick_tap_box_update(1), 0u);
}

TEST_F(TappedDiagram, FieldComesBackWithTheDiagram)
{
    settings[CINE_SET_SCOPE_REAR] = 0;
    wait(3);
    settings[CINE_SET_SCOPE_REAR] = 1;
    wait(1);

    EXPECT_EQ(tap(middle()), OURS);
}

// ---- while a new size is on its way there is no diagram for a moment ----

TEST_F(TappedDiagram, TapWhileItIsAwayIsOursAndChangesNothing)
{
    diagram.hide();
    wait(THREE_SECONDS);

    EXPECT_EQ(tap(middle()), OURS);

    EXPECT_EQ(settings[CINE_SET_WAVEFORM_SIZE], CINE_NORMAL);
}

TEST_F(TappedDiagram, PlaceIsCanonsWhenItStaysAway)
{
    diagram.hide();
    wait(THREE_SECONDS + 1);

    EXPECT_EQ(tap(middle()), CANONS);
}

TEST_F(TappedDiagram, PlaceIsOursAgainWhenItComesBack)
{
    diagram.hide();
    wait(100000);
    diagram.show_again();
    wait(1);

    EXPECT_EQ(tap(middle()), OURS);
    EXPECT_EQ(settings[CINE_SET_WAVEFORM_SIZE], CINE_TWICE);
}
