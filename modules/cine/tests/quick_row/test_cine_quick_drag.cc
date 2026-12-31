// A finger moves the diagram on the rear screen while the button Place says Free, and the keys move the one in the viewfinder.
// How to run it: README.md
// FROM: cine_quick_drag.c cine_quick_touch.c cine_quick_hold.c cine_quick_keys.c cine_waveform_plan.c cine_menu_settings.c cine_markers_plan.c
#include <gmock/gmock.h>
#include <functional>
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

constexpr uint32_t PLACE_OF_WAVEFORM = 0, PLACE_OF_VECTORSCOPE = 1;
constexpr uint32_t PLACES_APART = 16;  // points from one place of a diagram to the next one
constexpr uint32_t PAUSE = 5;          // ticks from one place to the next one

class DraggedDiagram : public testing::Test {
protected:
    DraggedDiagram() { show(WAVEFORM); }

    static void show(uint32_t choice)
    {
        diagram.show(choice);
        cine_quick_touch_state.box[QUICK_AT_DIAGRAM] = cine_quick_drag_diagram_box();
        middle = {step_of_column(diagram.middle_x()), step_of_line(diagram.middle_y())};
    }
    static void wait(uint32_t ticks)
    {
        for (uint32_t tick = 0; tick < ticks; tick++) {
            cine_quick_touch_tick();
            cine_quick_drag_tick(place_is_free);
        }
    }
    // The finger, so many steps away from the middle of the diagram, and the worker has seen it
    static void finger(uint32_t code, int right = 0, int below = 0)
    {
        touch(code, {middle.x + right, middle.y + below});
        wait(1);
    }
    static bool is_moved(uint32_t place = PLACE_OF_WAVEFORM) { return cine_position_read(place); }

    static inline Spot middle;
    static inline bool place_is_free = true;
};

// ---- where the diagram is, for a finger ----

TEST_F(DraggedDiagram, FieldHasTheFirstPointOfTheDiagram)
{
    touch(FINGER_DOWN, {step_of_column(diagram.left()), step_of_line(diagram.top())});

    EXPECT_EQ(QUICK_CONTACT_AREA(cine_quick_touch_state.contact), +QUICK_AT_DIAGRAM);
}

TEST_F(DraggedDiagram, FieldHasTheLastPointOfTheDiagram)
{
    touch(FINGER_DOWN, {step_of_column(diagram.right() - 1), step_of_line(diagram.bottom() - 1)});

    EXPECT_EQ(QUICK_CONTACT_AREA(cine_quick_touch_state.contact), +QUICK_AT_DIAGRAM);
}

// The field ends at multiples of 4 steps.
TEST_F(DraggedDiagram, FieldEndsFourStepsBesideTheDiagram)
{
    touch(FINGER_DOWN, {step_of_column(diagram.right()) + 4, middle.y});

    EXPECT_EQ(cine_quick_touch_state.contact >> 29, 0u);
}

TEST_F(DraggedDiagram, FieldEndsFourStepsBelowTheDiagram)
{
    touch(FINGER_DOWN, {middle.x, step_of_line(diagram.bottom()) + 4});

    EXPECT_EQ(cine_quick_touch_state.contact >> 29, 0u);
}

TEST_F(DraggedDiagram, DiagramThatCanMoveHasTheSameFieldForMoving)
{
    EXPECT_NE(cine_quick_drag_box(), 0u);
    EXPECT_EQ(cine_quick_drag_box(), cine_quick_drag_diagram_box());
}

TEST_F(DraggedDiagram, FullscreenHasAFieldButCannotMove)
{
    show(WAVEFORM_FULL);

    EXPECT_NE(cine_quick_drag_diagram_box(), 0u);
    EXPECT_EQ(cine_quick_drag_box(), 0u);
}

TEST_F(DraggedDiagram, DiagramInTheViewfinderHasNoField)
{
    diagram.show(WAVEFORM, FINDER);

    EXPECT_EQ(cine_quick_drag_diagram_box(), 0u);
}

TEST_F(DraggedDiagram, NoDiagramHasNoField)
{
    diagram.hide();

    EXPECT_EQ(cine_quick_drag_diagram_box(), 0u);
}

// ---- a finger moves it ----

TEST_F(DraggedDiagram, FollowsTheFinger)
{
    finger(FINGER_DOWN);
    finger(FINGER_MOVED, -40, 24);

    const uint32_t place = cine_position_read(PLACE_OF_WAVEFORM);
    EXPECT_NEAR(CINE_PLACE_X(place), diagram.middle_x() - 40 * CINE_REAR_WIDTH / CANON_STEPS_WIDE, PLACES_APART);
    EXPECT_NEAR(CINE_PLACE_Y(place), diagram.middle_y() + 24 * CINE_REAR_HEIGHT / CANON_STEPS_HIGH, PLACES_APART);
}

struct Way {
    const char *name;
    int right, below;
    bool moves;
};

class WayOfTheFinger : public DraggedDiagram, public WithParamInterface<Way> {};

INSTANTIATE_TEST_SUITE_P(Of, WayOfTheFinger, Values(
    Way{"EightStepsLeftAndUp", -8, -8, false}, Way{"EightStepsRightAndDown", 8, 8, false}, Way{"NineStepsLeft", -9, 0, true},
    Way{"NineStepsRight", 9, 0, true}, Way{"NineStepsUp", 0, -9, true}, Way{"NineStepsDown", 0, 9, true}), CaseName{});

TEST_P(WayOfTheFinger, MovesTheDiagramFromNineStepsOn)
{
    finger(FINGER_DOWN);
    finger(FINGER_MOVED, GetParam().right, GetParam().below);

    EXPECT_EQ(is_moved(), GetParam().moves);
}

TEST_P(WayOfTheFinger, IsNoTapWhenItHasMovedTheDiagram)
{
    finger(FINGER_DOWN);
    finger(FINGER_MOVED, GetParam().right, GetParam().below);

    EXPECT_EQ(cine_quick_drag_has_moved(cine_quick_touch_state.contact), GetParam().moves);
}

TEST_F(DraggedDiagram, FingerThatComesBackHasMovedIt)
{
    finger(FINGER_DOWN);
    finger(FINGER_MOVED, -20);
    finger(FINGER_UP);

    EXPECT_TRUE(cine_quick_drag_has_moved(cine_quick_touch_state.contact));
}

TEST_F(DraggedDiagram, OlderContactIsNoTap)
{
    finger(FINGER_DOWN);
    const uint32_t older = cine_quick_touch_state.contact;
    finger(FINGER_UP);
    finger(FINGER_DOWN);

    EXPECT_TRUE(cine_quick_drag_has_moved(older));
}

// Ten places in a second
TEST_F(DraggedDiagram, NextPlaceComesAfterAPause)
{
    finger(FINGER_DOWN);
    finger(FINGER_MOVED, -40);
    const uint32_t first = cine_position_read(PLACE_OF_WAVEFORM);

    finger(FINGER_MOVED, -80);
    wait(PAUSE - 2);
    EXPECT_EQ(cine_position_read(PLACE_OF_WAVEFORM), first);
    wait(1);
    EXPECT_NE(cine_position_read(PLACE_OF_WAVEFORM), first);
}

TEST_F(DraggedDiagram, LastPlaceCountsAtOnce)
{
    finger(FINGER_DOWN);
    finger(FINGER_MOVED, -40);
    const uint32_t first = cine_position_read(PLACE_OF_WAVEFORM);

    finger(FINGER_UP, -80);

    EXPECT_NE(cine_position_read(PLACE_OF_WAVEFORM), first);
}

TEST_F(DraggedDiagram, FastFingerThatIsUpAlreadyMovesIt)
{
    touch(FINGER_DOWN, middle);
    touch(FINGER_UP, {middle.x - 20, middle.y});
    wait(1);

    EXPECT_TRUE(is_moved());
}

TEST_F(DraggedDiagram, VectorscopeHasAPlaceOfItsOwn)
{
    show(VECTORSCOPE);

    finger(FINGER_DOWN);
    finger(FINGER_MOVED, -40);

    EXPECT_TRUE(is_moved(PLACE_OF_VECTORSCOPE));
    EXPECT_FALSE(is_moved(PLACE_OF_WAVEFORM));
}

// ---- when a finger moves nothing ----

TEST_F(DraggedDiagram, LockedDiagramStays)
{
    place_is_free = false;

    finger(FINGER_DOWN);
    finger(FINGER_MOVED, -40);

    EXPECT_FALSE(is_moved());
}

TEST_F(DraggedDiagram, FullscreenStays)
{
    show(WAVEFORM_FULL);

    finger(FINGER_DOWN);
    finger(FINGER_MOVED, -40);

    EXPECT_FALSE(is_moved());
}

TEST_F(DraggedDiagram, FingerOnAButtonLeavesIt)
{
    cine_quick_touch_state.box[QUICK_AT_ROW] = QUICK_BOX(0, 0, 720, 480);

    finger(FINGER_DOWN);
    finger(FINGER_MOVED, -40);

    EXPECT_FALSE(is_moved());
}

TEST_F(DraggedDiagram, SecondFingerLetsItGo)
{
    finger(FINGER_DOWN);
    touch(FINGER_DOWN, {10, 10}, 2);
    finger(FINGER_MOVED, -40);

    EXPECT_FALSE(is_moved());
}

// A page of the menu wins: Canon's task writes the settings then.
TEST_F(DraggedDiagram, StaysWhileAPageOfTheMenuIsOpen)
{
    finger(FINGER_DOWN);
    menu_page_is_open = true;
    finger(FINGER_MOVED, -40);

    EXPECT_FALSE(is_moved());
}

TEST_F(DraggedDiagram, FollowsAgainAfterThePageOfTheMenu)
{
    finger(FINGER_DOWN);
    menu_page_is_open = true;
    finger(FINGER_MOVED, -40);
    menu_page_is_open = false;
    wait(PAUSE);

    EXPECT_TRUE(is_moved());
}

// The hook has written the point of a new contact, and the number of this contact not yet.
TEST_F(DraggedDiagram, PointOfAnotherContactIsNotFollowed)
{
    finger(FINGER_DOWN);
    cine_quick_touch_state.point = (cine_quick_touch_state.point ^ 1u << 19) - 50;
    wait(PAUSE);

    EXPECT_FALSE(is_moved());
    EXPECT_TRUE(cine_quick_drag_state.held);
}

TEST_F(DraggedDiagram, IsLetGoWithTheFinger)
{
    finger(FINGER_DOWN);
    finger(FINGER_UP);

    EXPECT_FALSE(cine_quick_drag_state.held);
}

struct Interruption {
    const char *name;
    std::function<void(bool on)> change;
};

class InterruptedDrag : public DraggedDiagram, public WithParamInterface<Interruption> {
public:
    static void lock(bool on) { place_is_free = !on; }
    static void change_diagram(bool on) { diagram.show(on ? VECTORSCOPE : WAVEFORM); }
    static void take_away(bool on) { on ? diagram.hide() : diagram.show_again(); }
};

INSTANTIATE_TEST_SUITE_P(By, InterruptedDrag, Values(
    Interruption{"TheLock", InterruptedDrag::lock}, Interruption{"AnotherDiagram", InterruptedDrag::change_diagram},
    Interruption{"NoDiagram", InterruptedDrag::take_away}), CaseName{});

TEST_P(InterruptedDrag, MovesNothing)
{
    finger(FINGER_DOWN);
    GetParam().change(true);
    finger(FINGER_MOVED, -40);

    EXPECT_FALSE(is_moved(PLACE_OF_WAVEFORM));
    EXPECT_FALSE(is_moved(PLACE_OF_VECTORSCOPE));
}

TEST_P(InterruptedDrag, DoesNotGoOnAfterwards)
{
    finger(FINGER_DOWN);
    GetParam().change(true);
    wait(1);
    GetParam().change(false);
    finger(FINGER_MOVED, -40);

    EXPECT_FALSE(is_moved());
}

TEST_P(InterruptedDrag, NextFingerMovesItAgain)
{
    finger(FINGER_DOWN);
    GetParam().change(true);
    finger(FINGER_UP);
    GetParam().change(false);

    finger(FINGER_DOWN);
    finger(FINGER_MOVED, -40);

    EXPECT_TRUE(is_moved());
}

// ---- the keys move it in the viewfinder ----

struct Step {
    const char *name;
    uint32_t key;
    int right, below;  // in points of the display
};

class DiagramInTheViewfinder : public testing::Test {
protected:
    DiagramInTheViewfinder() { diagram.show(WAVEFORM, FINDER); }
    static constexpr uint32_t PLACE = PLACE_OF_WAVEFORM + CINE_PLACE_FINDER;
};
class KeyInTheViewfinder : public DiagramInTheViewfinder, public WithParamInterface<Step> {};

INSTANTIATE_TEST_SUITE_P(To, KeyInTheViewfinder, Values(
    Step{"TheLeft", QUICK_KEY_LEFT, -16, 0}, Step{"TheRight", QUICK_KEY_RIGHT, 16, 0}, Step{"Top", QUICK_KEY_UP, 0, -16},
    Step{"Bottom", QUICK_KEY_DOWN, 0, 16}), CaseName{});

TEST_P(KeyInTheViewfinder, MovesTheDiagramOneStep)
{
    const uint32_t middle = cine_plan_position_near(diagram.now(), 640, 480);
    cine_position_choose(PLACE, middle);

    cine_quick_drag_move_by_key(GetParam().key);

    // A place in the viewfinder counts 8 points.
    const uint32_t place = cine_position_read(PLACE);
    EXPECT_EQ(static_cast<int>((place & 0xFF) - (middle & 0xFF)) * 8, GetParam().right);
    EXPECT_EQ(static_cast<int>((place >> 8) - (middle >> 8)) * 8, GetParam().below);
}

TEST_F(DiagramInTheViewfinder, HasAPlaceOfItsOwn)
{
    cine_quick_drag_move_by_key(QUICK_KEY_LEFT);

    EXPECT_NE(cine_position_read(PLACE), 0u);
    EXPECT_EQ(cine_position_read(PLACE_OF_WAVEFORM), 0u);
}

TEST_F(DiagramInTheViewfinder, StaysWhileAPageOfTheMenuIsOpen)
{
    menu_page_is_open = true;

    cine_quick_drag_move_by_key(QUICK_KEY_LEFT);

    EXPECT_FALSE(cine_positions_are_moved());
}

TEST_F(DiagramInTheViewfinder, FullscreenStays)
{
    diagram.show(WAVEFORM_FULL, FINDER);

    cine_quick_drag_move_by_key(QUICK_KEY_LEFT);

    EXPECT_FALSE(cine_positions_are_moved());
}

TEST_F(DiagramInTheViewfinder, DiagramOnTheRearScreenIsNotMovedByKeys)
{
    diagram.show(WAVEFORM, REAR);

    cine_quick_drag_move_by_key(QUICK_KEY_LEFT);

    EXPECT_FALSE(cine_positions_are_moved());
}

TEST_F(DiagramInTheViewfinder, KeyWithoutADiagramDoesNothing)
{
    diagram.hide();

    cine_quick_drag_move_by_key(QUICK_KEY_LEFT);

    EXPECT_FALSE(cine_positions_are_moved());
}
