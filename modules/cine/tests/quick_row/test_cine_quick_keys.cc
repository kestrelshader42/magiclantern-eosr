// SET, MENU, the joystick and the dials as keys of the quick row in the viewfinder: which press is ours and what the worker makes of it, also
// when the camera loses a release or the worker is late. And the depth-of-field button, which opens the row after a second.
// How to run it: README.md
// FROM: cine_quick_keys.c cine_quick_hold.c cine_quick_touch.c
#include <gmock/gmock.h>
#include <vector>
#include "case_name.h"
#include "fake_quick_events.h"

extern "C" {
uint32_t cine_quick_row_needs_keys(void) { return camera.row_wants_keys; }
uint32_t cine_quick_row_can_move_diagram(void) { return camera.diagram_moves; }
}

using testing::Each;
using testing::ElementsAre;
using testing::ElementsAreArray;
using testing::IsEmpty;
using testing::SizeIs;
using testing::Values;
using testing::WithParamInterface;

enum : uint32_t { TO_LEFT = QUICK_KEY_LEFT, TO_RIGHT = QUICK_KEY_RIGHT, TO_TOP = QUICK_KEY_UP, TO_BOTTOM = QUICK_KEY_DOWN, PRESS = QUICK_KEY_SET };

class QuickKeys : public testing::Test {
protected:
    QuickKeys() { camera.row_wants_keys = true; }

    // What the worker makes of the keys in so many ticks. The parts of a press that is not over are left out.
    static Codes worker(uint32_t ticks, uint32_t what_for = QUICK_KEYS_ROW)
    {
        Codes keys;
        for (uint32_t tick = 0; tick < ticks; tick++)
            for (uint32_t key = 1; (key = cine_quick_keys_next_take(what_for)) != QUICK_KEY_NONE;)
                if (key != QUICK_KEY_PART)
                    keys.push_back(key);
        return keys;
    }
    // Enough ticks for all that waits
    static Codes all_keys(uint32_t what_for = QUICK_KEYS_ROW) { return worker(10, what_for); }

    static void press(uint32_t code)
    {
        key(code);
        key(code > STICK_FREE ? +STICK_FREE : code + 1);
    }
};

// ---- the joystick ----

struct Push {
    const char *name;
    uint32_t direction;
    Codes in_row, in_list, with_diagram;
};

class Direction : public QuickKeys, public WithParamInterface<Push> {
protected:
    static void hold()
    {
        key(GetParam().direction);
        key(GetParam().direction, REPEAT);
        key(STICK_FREE);
    }
};

INSTANTIATE_TEST_SUITE_P(To, Direction, Values(
    Push{"Top", UP, {}, {TO_LEFT}, {TO_TOP, TO_TOP}},
    Push{"TopRight", UP_RIGHT, {TO_RIGHT}, {TO_LEFT}, {TO_RIGHT, TO_RIGHT}},
    Push{"TopLeft", UP_LEFT, {TO_LEFT}, {TO_LEFT}, {TO_LEFT, TO_LEFT}},
    Push{"TheRight", RIGHT, {TO_RIGHT}, {TO_RIGHT}, {TO_RIGHT, TO_RIGHT}},
    Push{"TheLeft", LEFT, {TO_LEFT}, {TO_LEFT}, {TO_LEFT, TO_LEFT}},
    Push{"BottomRight", DOWN_RIGHT, {TO_RIGHT}, {TO_RIGHT}, {TO_RIGHT, TO_RIGHT}},
    Push{"BottomLeft", DOWN_LEFT, {TO_LEFT}, {TO_RIGHT}, {TO_LEFT, TO_LEFT}},
    Push{"Bottom", DOWN, {}, {TO_RIGHT}, {TO_BOTTOM, TO_BOTTOM}}), CaseName{});

TEST_P(Direction, IsOneStepInARowOfButtons)
{
    hold();

    EXPECT_EQ(all_keys(QUICK_KEYS_ROW), GetParam().in_row);
}

// Up is the line before, which is a step to the left.
TEST_P(Direction, IsOneStepInAListOfLines)
{
    hold();

    EXPECT_EQ(all_keys(QUICK_KEYS_LIST), GetParam().in_list);
}

TEST_P(Direction, MovesADiagramAsLongAsItIsHeld)
{
    hold();

    EXPECT_EQ(all_keys(QUICK_KEYS_MOVE), GetParam().with_diagram);
}

TEST_P(Direction, NeverReachesCanon)
{
    hold();

    EXPECT_THAT(canon_got(), IsEmpty());
}

TEST_F(QuickKeys, PushThroughSeveralDirectionsIsOneStep)
{
    key(UP);
    key(UP_LEFT);
    key(LEFT);
    key(RIGHT);
    key(STICK_FREE);

    EXPECT_THAT(all_keys(), ElementsAre(TO_LEFT));
}

TEST_F(QuickKeys, DirectionCountsBeforeItsRelease)
{
    key(RIGHT);

    EXPECT_THAT(worker(1), ElementsAre(TO_RIGHT));
}

TEST_F(QuickKeys, PressedJoystickDoesNothingBeforeItsRelease)
{
    key(STICK_PRESSED);
    key(RIGHT);

    EXPECT_THAT(all_keys(), IsEmpty());
}

TEST_F(QuickKeys, PressedJoystickIsOneSet)
{
    key(STICK_PRESSED);
    key(RIGHT);
    key(STICK_FREE);

    EXPECT_THAT(all_keys(), ElementsAre(PRESS));
}

// ---- SET and MENU ----

TEST_F(QuickKeys, SetDoesNothingBeforeItsRelease)
{
    key(SET);

    EXPECT_THAT(all_keys(), IsEmpty());
    EXPECT_TRUE(cine_quick_keys_set_is_down());
}

TEST_F(QuickKeys, SetCountsAtItsRelease)
{
    press(SET);

    EXPECT_THAT(all_keys(), ElementsAre(PRESS));
    EXPECT_FALSE(cine_quick_keys_set_is_down());
}

TEST_F(QuickKeys, MenuIsAKeyWhileADiagramMoves)
{
    camera.diagram_moves = true;

    press(MENU);

    EXPECT_THAT(all_keys(QUICK_KEYS_MOVE), ElementsAre(QUICK_KEY_MENU));
    EXPECT_THAT(canon_got(), IsEmpty());
}

TEST_F(QuickKeys, MenuIsCanonsWhileNoDiagramMoves)
{
    press(MENU);

    EXPECT_THAT(canon_got(), ElementsAre(MENU, MENU_FREE));
    EXPECT_THAT(all_keys(), IsEmpty());
}

static Codes codes_that_are_no_keys_of_the_row()
{
    Codes codes;
    for (uint32_t code = 0; code < FINGER_DOWN; code++)
        if (code != SET && code != SET_FREE && (code < STICK_FREE || code > STICK_PRESSED))
            codes.push_back(code);
    return codes;
}

TEST_F(QuickKeys, AllOtherCodesAreCanons)
{
    const Codes codes = codes_that_are_no_keys_of_the_row();

    for (const uint32_t code : codes)
        key(code);

    EXPECT_THAT(canon_got(), ElementsAreArray(codes));
}

// ---- dials ----

struct Dial {
    const char *name;
    uint32_t event, step, move;  // the step in a row, and the way of a diagram
};

class DialStep : public QuickKeys, public WithParamInterface<Dial> {};

INSTANTIATE_TEST_SUITE_P(Of, DialStep, Values(
    Dial{"RearDialForward", 0x81C, TO_RIGHT, TO_BOTTOM}, Dial{"RearDialBack", 0x81D, TO_LEFT, TO_TOP},
    Dial{"TopDialForward", 0x820, TO_RIGHT, TO_BOTTOM}, Dial{"TopDialBack", 0x821, TO_LEFT, TO_TOP},
    // The main dial counts the other way round.
    Dial{"MainDialBack", 0x824, TO_LEFT, TO_LEFT}, Dial{"MainDialForward", 0x825, TO_RIGHT, TO_RIGHT}), CaseName{});

TEST_P(DialStep, GoesToTheNextButton)
{
    EXPECT_TRUE(cine_quick_keys_dial_claim(GetParam().event));

    EXPECT_THAT(all_keys(), ElementsAre(GetParam().step));
}

TEST_P(DialStep, MovesADiagram)
{
    cine_quick_keys_dial_claim(GetParam().event);

    EXPECT_THAT(all_keys(QUICK_KEYS_MOVE), ElementsAre(GetParam().move));
}

TEST_P(DialStep, IsNotOursWhenTheRowNeedsNoKeys)
{
    camera.row_wants_keys = false;

    EXPECT_FALSE(cine_quick_keys_dial_claim(GetParam().event));
    EXPECT_THAT(all_keys(), IsEmpty());
}

class OtherDialogEvent : public QuickKeys, public WithParamInterface<uint32_t> {};

INSTANTIATE_TEST_SUITE_P(Is, OtherDialogEvent, Values(0u, 1u, 0x800u, 0x81Bu, 0x822u, 0x823u, 0x826u, 0x7FFFFFFFu, 0x80000000u, ~0u));

TEST_P(OtherDialogEvent, IsNoStepOfADial)
{
    EXPECT_FALSE(cine_quick_keys_dial_claim(GetParam()));
    EXPECT_THAT(all_keys(), IsEmpty());
}

// ---- whose press it is ----

struct Press {
    const char *name;
    uint32_t begins, goes_on, ends, key;
};

class PressOf : public QuickKeys, public WithParamInterface<Press> {
protected:
    static void rest_of_the_press()
    {
        key(GetParam().goes_on, REPEAT);
        key(GetParam().goes_on, LONG_PRESS);
        key(GetParam().ends);
    }
    static void whole_press()
    {
        key(GetParam().begins);
        rest_of_the_press();
    }
    static testing::Matcher<Codes> all_of_it()
    {
        return ElementsAre(GetParam().begins, GetParam().goes_on, GetParam().goes_on, GetParam().ends);
    }
};

INSTANTIATE_TEST_SUITE_P(The, PressOf, Values(
    Press{"KeySet", SET, SET, SET_FREE, PRESS}, Press{"JoystickInTheMiddle", STICK_PRESSED, UP, STICK_FREE, PRESS},
    Press{"JoystickToTheLeft", LEFT, UP, STICK_FREE, TO_LEFT}), CaseName{});

TEST_P(PressOf, StaysOursWhenTheRowCloses)
{
    key(GetParam().begins);
    camera.row_wants_keys = false;
    rest_of_the_press();

    EXPECT_THAT(canon_got(), IsEmpty());
}

TEST_P(PressOf, StaysOursWhenAClipBegins)
{
    key(GetParam().begins);
    words[CINE_CLIP] = 1;
    rest_of_the_press();

    EXPECT_THAT(canon_got(), IsEmpty());
}

TEST_P(PressOf, IsCanonsWithoutTheRow)
{
    camera.row_wants_keys = false;

    whole_press();

    EXPECT_THAT(canon_got(), all_of_it());
}

TEST_P(PressOf, StaysCanonsWhenTheRowOpens)
{
    camera.row_wants_keys = false;
    key(GetParam().begins);
    camera.row_wants_keys = true;
    rest_of_the_press();

    EXPECT_THAT(canon_got(), all_of_it());
    EXPECT_THAT(all_keys(), IsEmpty());
}

TEST_P(PressOf, IsCanonsInMagicLanternsMenu)
{
    camera.ml_menu = true;

    whole_press();

    EXPECT_THAT(canon_got(), all_of_it());
}

TEST_P(PressOf, IsCanonsWhileAClipBegins)
{
    words[CINE_CLIP] = 1;

    whole_press();

    EXPECT_THAT(canon_got(), all_of_it());
}

TEST_P(PressOf, IsOursWhileAClipRuns)
{
    words[CINE_CLIP] = CINE_CLIP_RECORDS;

    whole_press();

    EXPECT_THAT(canon_got(), IsEmpty());
    EXPECT_THAT(all_keys(), ElementsAre(GetParam().key));
}

// Its first event was lost, or it was down before the camera was switched on.
TEST_P(PressOf, IsCanonsWithoutItsBeginning)
{
    rest_of_the_press();

    EXPECT_THAT(canon_got(), ElementsAre(GetParam().goes_on, GetParam().goes_on, GetParam().ends));
}

TEST_P(PressOf, DoesNothingInARowThatOpensMeanwhile)
{
    key(GetParam().begins);
    cine_quick_keys_clear();
    key(GetParam().ends);

    EXPECT_THAT(all_keys(), IsEmpty());
}

TEST_P(PressOf, DoesNothingMoreAfterTheWorkerHasSeenItsBeginning)
{
    key(GetParam().begins);
    all_keys();
    cine_quick_keys_clear();
    key(GetParam().ends);

    EXPECT_FALSE(cine_quick_keys_set_is_down());
    EXPECT_THAT(all_keys(), IsEmpty());
}

TEST_F(QuickKeys, SetAndJoystickAreTwoPresses)
{
    key(SET);
    camera.row_wants_keys = false;
    key(LEFT);
    key(SET_FREE);
    key(STICK_FREE);

    EXPECT_THAT(canon_got(), ElementsAre(LEFT, STICK_FREE));
}

// ---- a release that the camera loses ----

// These two never come again while they are held, so the second one is a new press.
class LostReleaseOf : public QuickKeys, public WithParamInterface<Press> {};

INSTANTIATE_TEST_SUITE_P(The, LostReleaseOf, Values(
    Press{"KeySet", SET, SET, SET_FREE, PRESS}, Press{"JoystickInTheMiddle", STICK_PRESSED, STICK_PRESSED, STICK_FREE, PRESS}), CaseName{});

TEST_P(LostReleaseOf, OurPressLetsTheNextOneBeCanons)
{
    key(GetParam().begins);
    camera.row_wants_keys = false;
    key(GetParam().begins);
    key(GetParam().ends);

    EXPECT_THAT(canon_got(), ElementsAre(GetParam().begins, GetParam().ends));
}

TEST_P(LostReleaseOf, CanonsPressLetsTheNextOneBeOurs)
{
    camera.row_wants_keys = false;
    key(GetParam().begins);
    camera.row_wants_keys = true;
    key(GetParam().begins);
    key(GetParam().ends);

    EXPECT_THAT(canon_got(), ElementsAre(GetParam().begins));
    EXPECT_THAT(all_keys(), ElementsAre(PRESS));
}

// A direction can belong to the same push still.
TEST_F(QuickKeys, DirectionAfterALostReleaseIsTheSamePush)
{
    key(RIGHT);
    key(LEFT);

    EXPECT_THAT(all_keys(), ElementsAre(TO_RIGHT));
}

TEST_F(QuickKeys, DirectionAfterCanonHasEmptiedItsListIsANewPush)
{
    key(RIGHT);
    words[CANON_GUI_QUEUE]++;
    key(LEFT);

    EXPECT_THAT(all_keys(), ElementsAre(TO_RIGHT, TO_LEFT));
}

TEST_F(QuickKeys, DirectionAfterALostPressOfTheJoystickIsNoSet)
{
    key(STICK_PRESSED);
    words[CANON_GUI_QUEUE]++;
    key(LEFT);
    key(STICK_FREE);

    EXPECT_THAT(all_keys(), ElementsAre(TO_LEFT));
}

TEST_F(QuickKeys, HeldDirectionGoesOnWhenCanonEmptiesItsList)
{
    key(LEFT);
    words[CANON_GUI_QUEUE]++;
    camera.row_wants_keys = false;
    key(LEFT, REPEAT);

    EXPECT_THAT(canon_got(), IsEmpty());
}

TEST_F(QuickKeys, PushOfCanonsStaysCanonsWhenItsListIsEmptied)
{
    camera.row_wants_keys = false;
    key(LEFT);
    camera.row_wants_keys = true;
    words[CANON_GUI_QUEUE]++;
    key(UP_LEFT);

    EXPECT_THAT(canon_got(), ElementsAre(LEFT, UP_LEFT));
}

// ---- the worker is late ----

// The list has eight places, and three of them are for the releases of the three keys.
constexpr int PRESSES_WITH_ROOM = 5;

class LateWorker : public QuickKeys {
protected:
    static void press_set_without_release(int times)
    {
        for (int i = 0; i < times; i++)
            key(SET);
    }
};

TEST_F(LateWorker, PressWithoutRoomIsCanons)
{
    press_set_without_release(PRESSES_WITH_ROOM);

    press(STICK_PRESSED);

    EXPECT_THAT(canon_got(), ElementsAre(STICK_PRESSED, STICK_FREE));
}

TEST_F(LateWorker, LastPressWithRoomIsOurs)
{
    press_set_without_release(PRESSES_WITH_ROOM - 1);

    press(STICK_PRESSED);

    EXPECT_THAT(canon_got(), IsEmpty());
}

TEST_F(LateWorker, HeldJoystickLeavesThePlaceOfItsRelease)
{
    key(STICK_PRESSED);
    for (int i = 0; i < 20; i++)
        key(RIGHT, REPEAT);
    key(STICK_FREE);

    EXPECT_THAT(canon_got(), IsEmpty());
    EXPECT_THAT(all_keys(), ElementsAre(PRESS));
}

TEST_F(LateWorker, KeysCountAgainWhenTheListIsEmpty)
{
    press_set_without_release(20);
    key(SET_FREE);
    all_keys();
    canon_got();

    press(SET);

    EXPECT_THAT(canon_got(), IsEmpty());
    EXPECT_THAT(all_keys(), ElementsAre(PRESS));
}

TEST_F(LateWorker, DialsHaveAListOfTheirOwn)
{
    for (int i = 0; i < 20; i++)
        cine_quick_keys_dial_claim(LIVE_DIAL_FIRST);
    press(SET);

    EXPECT_THAT(canon_got(), IsEmpty());
    EXPECT_THAT(worker(1), SizeIs(QUICK_LIST));
}

TEST_F(LateWorker, StepWithoutRoomIsNotTaken)
{
    for (uint32_t i = 0; i < QUICK_LIST; i++)
        cine_quick_keys_dial_claim(LIVE_DIAL_FIRST);

    EXPECT_FALSE(cine_quick_keys_dial_claim(LIVE_DIAL_FIRST));
}

// ---- the order of keys and dials, which come on two tasks ----

struct Count {
    const char *name;
    uint32_t keys_before;
};

class OrderOfKeys : public QuickKeys, public WithParamInterface<Count> {
protected:
    OrderOfKeys() { cine_quick_keys_state.keys.put = cine_quick_keys_state.keys.got = GetParam().keys_before; }
};

// A step of a dial knows only 16 bits of this number.
INSTANTIATE_TEST_SUITE_P(After, OrderOfKeys, Values(
    Count{"NoKey", 0}, Count{"ManyKeys", 0xFFFC}, Count{"SoManyThatTheNumberBeginsAnew", 0xFFFFFFFC}), CaseName{});

TEST_P(OrderOfKeys, IsKept)
{
    cine_quick_keys_dial_claim(LIVE_DIAL_FIRST);
    press(SET);
    cine_quick_keys_dial_claim(LIVE_DIAL_FIRST + 1);
    key(LEFT);
    cine_quick_keys_dial_claim(LIVE_DIAL_FIRST);
    key(STICK_FREE);

    EXPECT_THAT(all_keys(), ElementsAre(TO_RIGHT, PRESS, TO_LEFT, TO_LEFT, TO_RIGHT));
}

TEST_F(QuickKeys, StepsOfAllDialsKeepTheirOrder)
{
    cine_quick_keys_dial_claim(LIVE_DIAL_MAIN);
    cine_quick_keys_dial_claim(LIVE_DIAL_FIRST);
    cine_quick_keys_dial_claim(LIVE_DIAL_TOP + 1);

    EXPECT_THAT(worker(1), ElementsAre(TO_LEFT, TO_RIGHT, TO_LEFT));
}

class SetAtItsRelease : public QuickKeys, public WithParamInterface<Press> {};

INSTANTIATE_TEST_SUITE_P(By, SetAtItsRelease, Values(
    Press{"KeySet", SET, SET, SET_FREE, PRESS}, Press{"Joystick", STICK_PRESSED, STICK_PRESSED, STICK_FREE, PRESS}), CaseName{});

TEST_P(SetAtItsRelease, WaitsOneTick)
{
    press(GetParam().begins);

    EXPECT_THAT(worker(1), IsEmpty());
    EXPECT_THAT(worker(1), ElementsAre(PRESS));
}

// The dialog puts the step into its list just after the worker has looked there, and then the hook puts SET into the other one.
TEST_P(SetAtItsRelease, ComesAfterAStepThatTheWorkerSeesLate)
{
    cine_quick_keys_dial_claim(LIVE_DIAL_FIRST);
    cine_quick_keys_state.dials.put--;
    press(GetParam().begins);
    worker(1);
    cine_quick_keys_state.dials.put++;

    EXPECT_THAT(worker(1), ElementsAre(TO_RIGHT, PRESS));
}

TEST_P(SetAtItsRelease, CountsOnceForEachOfTwoQuickPresses)
{
    press(GetParam().begins);
    press(GetParam().begins);

    EXPECT_THAT(all_keys(), ElementsAre(PRESS, PRESS));
}

TEST_P(SetAtItsRelease, WaitsAlsoInARowThatHasJustOpened)
{
    press(GetParam().begins);
    worker(1);
    cine_quick_keys_clear();
    press(GetParam().begins);

    EXPECT_THAT(worker(1), IsEmpty());
    EXPECT_THAT(worker(1), ElementsAre(PRESS));
}

// ---- the key that opens the row is a key of the row too ----

class SetOpensTheRow : public QuickKeys {
protected:
    SetOpensTheRow() { cine_quick_hold_tick(SET); }
};

TEST_F(SetOpensTheRow, ShortSetIsAKeyOfTheRow)
{
    press(SET);

    EXPECT_THAT(all_keys(), ElementsAre(PRESS));
    EXPECT_THAT(canon_got(), IsEmpty());
}

TEST_F(SetOpensTheRow, ShortSetIsCanonsWithoutTheRow)
{
    camera.row_wants_keys = false;

    press(SET);

    EXPECT_THAT(canon_got(), ElementsAre(SET, SET_FREE));
}

TEST_F(SetOpensTheRow, LongSetIsNoKeyOfTheRow)
{
    key(SET);
    cine_quick_touch_state.ticks += 50;
    cine_quick_hold_tick(SET);
    key(SET_FREE);

    EXPECT_THAT(all_keys(), IsEmpty());
}

// ---- the depth-of-field button ----

constexpr uint32_t SECOND = 50, HANGS = 10 * SECOND;  // in ticks
constexpr uint32_t BUTTONS = 0x60000, BUTTON_WORD = BUTTONS + 0xE0;
enum : uint32_t { FREE, HELD };

class DepthOfFieldButton : public testing::Test {
protected:
    DepthOfFieldButton() { words[CANON_DOF_BUTTON] = BUTTONS; }

    static void level(uint32_t value) { words[BUTTON_WORD] = value << 24 | 0x123456; }  // the lower bytes are other buttons
    // In which of the next ticks it counted as a long press, from 1 on
    static std::vector<uint32_t> wait(uint32_t ticks)
    {
        std::vector<uint32_t> counted;
        for (uint32_t tick = 1; tick <= ticks; tick++)
            if (cine_quick_keys_long_press_check())
                counted.push_back(tick);
        return counted;
    }
    static std::vector<uint32_t> hold(uint32_t ticks)
    {
        level(FREE);
        wait(1);
        level(HELD);
        return wait(ticks);
    }
};

TEST_F(DepthOfFieldButton, HeldForASecondCountsOnce)
{
    EXPECT_THAT(hold(400), ElementsAre(SECOND));
}

TEST_F(DepthOfFieldButton, ShorterPressDoesNothing)
{
    EXPECT_THAT(hold(SECOND - 1), IsEmpty());
}

TEST_F(DepthOfFieldButton, ShortPressesDoNotAddUp)
{
    hold(SECOND - 1);

    EXPECT_THAT(hold(SECOND - 1), IsEmpty());
}

TEST_F(DepthOfFieldButton, SecondPressCountsToo)
{
    hold(SECOND);

    EXPECT_THAT(hold(SECOND), ElementsAre(SECOND));
}

TEST_F(DepthOfFieldButton, HeldAtTheStartDoesNothing)
{
    level(HELD);

    EXPECT_THAT(wait(500), IsEmpty());
}

TEST_F(DepthOfFieldButton, HangingButtonCountsOnce)
{
    EXPECT_THAT(hold(30000), ElementsAre(SECOND));
}

TEST_F(DepthOfFieldButton, HangingButtonHasToBeSeenFreeFirst)
{
    hold(HANGS);

    EXPECT_FALSE(cine_quick_keys_state.button_free);
}

TEST_F(DepthOfFieldButton, LongPressIsNotTakenForAHangingButton)
{
    hold(HANGS - 1);

    EXPECT_TRUE(cine_quick_keys_state.button_free);
}

class UnknownLevel : public DepthOfFieldButton, public WithParamInterface<uint32_t> {};

INSTANTIATE_TEST_SUITE_P(Is, UnknownLevel, Values(2u, 7u, 0xFFu));

TEST_P(UnknownLevel, EndsThePress)
{
    hold(SECOND - 1);
    level(GetParam());
    wait(1);
    level(HELD);

    EXPECT_THAT(wait(200), IsEmpty());
}

class WrongAddressOfTheButtons : public DepthOfFieldButton, public WithParamInterface<uint32_t> {
protected:
    ~WrongAddressOfTheButtons() override { after_read = nullptr; }
};

INSTANTIATE_TEST_SUITE_P(Is, WrongAddressOfTheButtons,
    Values(0u, 1u, 0x800u, 0xFFCu, BUTTONS + 1, BUTTONS + 2, BUTTONS + 3, 0x7FFFFF80u, 0x80000000u, 0xE0123450u, 0xFFFFFFFCu));

TEST_P(WrongAddressOfTheButtons, IsNotFollowed)
{
    words[CANON_DOF_BUTTON] = GetParam();
    std::vector<uint32_t> read;
    after_read = [&read](uint32_t address) { read.push_back(address); };

    hold(SECOND);

    EXPECT_THAT(read, Each(+CANON_DOF_BUTTON));
}

TEST_P(WrongAddressOfTheButtons, EndsThePress)
{
    hold(SECOND - 1);
    words[CANON_DOF_BUTTON] = GetParam();
    wait(1);
    words[CANON_DOF_BUTTON] = BUTTONS;

    EXPECT_THAT(wait(200), IsEmpty());
}

TEST_P(WrongAddressOfTheButtons, NextPressCountsWhenItIsRightAgain)
{
    words[CANON_DOF_BUTTON] = GetParam();
    hold(200);
    words[CANON_DOF_BUTTON] = BUTTONS;

    EXPECT_THAT(hold(SECOND), ElementsAre(SECOND));
}
