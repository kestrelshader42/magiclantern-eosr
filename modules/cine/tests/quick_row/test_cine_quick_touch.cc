// Which finger on the rear screen is ours and which one is Canon's, and which contact was a tap. Whoever gets the beginning of a contact gets
// all of it, also when more fingers come, when the camera loses a release, or when an event cannot be read.
// How to run it: README.md
// FROM: cine_quick_touch.c cine_quick_hold.c cine_quick_keys.c
#include <gmock/gmock.h>
#include <string>
#include <tuple>
#include <vector>
#include "case_name.h"
#include "fake_quick_events.h"

extern "C" {
uint32_t cine_quick_row_needs_keys(void) { return camera.row_wants_keys; }
uint32_t cine_quick_row_can_move_diagram(void) { return camera.diagram_moves; }
}

using testing::Combine;
using testing::Each;
using testing::IsEmpty;
using testing::Values;
using testing::WithParamInterface;

constexpr Spot ON_ROW = {140, 390}, ON_PICTURE = {300, 200};
constexpr uint32_t OURS = 1, CANONS = 0;
constexpr uint32_t NOWHERE = QUICK_AREAS;  // no tap
constexpr uint32_t SECOND = 50;            // in ticks
using Owners = std::vector<uint32_t>;      // of the events, one after the other

class QuickTouch : public testing::Test {
protected:
    QuickTouch() { cine_quick_touch_state.box[QUICK_AT_ROW] = QUICK_BOX(104, 368, 504, 52); }

    static Owners short_touch(Spot at, uint32_t finger = 1)
    {
        return {touch(FINGER_DOWN, at, finger), touch(FINGER_UP, at, finger)};
    }
    // The field that was tapped since this was asked the last time
    static uint32_t tapped()
    {
        const uint32_t contact = cine_quick_touch_tick();
        return contact ? QUICK_CONTACT_AREA(contact) : NOWHERE;
    }
    static void wait(uint32_t ticks)
    {
        for (uint32_t i = 0; i < ticks; i++)
            cine_quick_touch_tick();
    }
};

// ---- one finger ----

TEST_F(QuickTouch, FingerThatBeginsOnAFieldNeverReachesCanon)
{
    const Owners owners = {touch(FINGER_DOWN, ON_ROW), touch(FINGER_MOVED, ON_PICTURE), touch(FINGER_UP, ON_PICTURE)};

    EXPECT_THAT(owners, Each(OURS));
}

TEST_F(QuickTouch, FingerThatBeginsBesideTheFieldsIsCanons)
{
    const Owners owners = {touch(FINGER_DOWN, ON_PICTURE), touch(FINGER_MOVED, ON_ROW), touch(FINGER_UP, ON_ROW)};

    EXPECT_THAT(owners, Each(CANONS));
}

struct Place {
    const char *name;
    Spot at;
    uint32_t owner;
};

class PlaceOnTheScreen : public QuickTouch, public WithParamInterface<Place> {};

INSTANTIATE_TEST_SUITE_P(Is, PlaceOnTheScreen, Values(
    Place{"FirstStepOfTheField", {104, 368}, OURS}, Place{"LastStepOfTheField", {607, 419}, OURS},
    Place{"LeftOfTheField", {103, 390}, CANONS}, Place{"RightOfTheField", {608, 390}, CANONS},
    Place{"AboveTheField", {140, 367}, CANONS}, Place{"BelowTheField", {140, 420}, CANONS},
    Place{"FirstStepOfTheScreen", {0, 0}, CANONS}, Place{"LastStepOfTheScreen", {719, 479}, CANONS}), CaseName{});

TEST_P(PlaceOnTheScreen, BelongsToTheFieldOrToCanon)
{
    EXPECT_THAT(short_touch(GetParam().at), Each(GetParam().owner));
}

struct Area {
    const char *name;
    Spot at;
    uint32_t area;
};

class OverlappingFields : public QuickTouch, public WithParamInterface<Area> {
protected:
    OverlappingFields()
    {
        cine_quick_touch_state.box[QUICK_AT_DIAGRAM] = QUICK_BOX(0, 0, 720, 480);
        cine_quick_touch_state.box[QUICK_AT_SYMBOL] = QUICK_BOX(488, 420, 72, 56);
        cine_quick_touch_state.box[QUICK_AT_UPPER] = QUICK_BOX(536, 316, 72, 52);
    }
};

INSTANTIATE_TEST_SUITE_P(Of, OverlappingFields, Values(
    Area{"Symbol", {500, 440}, QUICK_AT_SYMBOL}, Area{"Row", ON_ROW, QUICK_AT_ROW},
    Area{"UpperLine", {540, 320}, QUICK_AT_UPPER}, Area{"Diagram", ON_PICTURE, QUICK_AT_DIAGRAM}), CaseName{});

TEST_P(OverlappingFields, FirstOneThatHasTheFingerGetsTheTap)
{
    short_touch(GetParam().at);

    EXPECT_EQ(tapped(), GetParam().area);
}

// ---- what the worker reads: where the contact began, and where the finger is ----

TEST_F(QuickTouch, ContactSaysWhereItBegan)
{
    touch(FINGER_DOWN, ON_ROW);
    touch(FINGER_MOVED, ON_PICTURE);

    EXPECT_EQ(QUICK_CONTACT_AREA(cine_quick_touch_state.contact), +QUICK_AT_ROW);
    EXPECT_EQ(QUICK_CONTACT_X(cine_quick_touch_state.contact), ON_ROW.x);
    EXPECT_EQ(QUICK_CONTACT_Y(cine_quick_touch_state.contact), ON_ROW.y);
}

TEST_F(QuickTouch, PointFollowsTheFinger)
{
    touch(FINGER_DOWN, ON_ROW);
    touch(FINGER_MOVED, {719, 479});

    EXPECT_EQ(cine_quick_touch_state.point, QUICK_FINGER_DOWN | 1u << 19 | 479u << 10 | 719u);
}

TEST_F(QuickTouch, PointSaysThatTheFingerIsUp)
{
    touch(FINGER_DOWN, ON_ROW);
    touch(FINGER_UP, {5, 7});

    EXPECT_EQ(cine_quick_touch_state.point, 1u << 19 | 7u << 10 | 5u);
}

TEST_F(QuickTouch, ContactOfCanonsMovesNothing)
{
    touch(FINGER_DOWN, ON_PICTURE);

    EXPECT_EQ(cine_quick_touch_state.point & QUICK_FINGER_DOWN, 0u);
}

struct Second {
    const char *name;
    uint32_t code;
};

class SecondFinger : public QuickTouch, public WithParamInterface<Second> {};

INSTANTIATE_TEST_SUITE_P(Comes, SecondFinger, Values(
    Second{"AsAFingerOfItsOwn", FINGER_DOWN}, Second{"AsTwoFingersAtOnce", TWO_FINGERS_DOWN}), CaseName{});

TEST_P(SecondFinger, EndsTheMovement)
{
    touch(FINGER_DOWN, ON_ROW);
    touch(GetParam().code, ON_PICTURE, 2);
    touch(FINGER_MOVED, {10, 10});

    EXPECT_EQ(cine_quick_touch_state.point, 1u << 19 | ON_ROW.y << 10 | ON_ROW.x);
}

// The worker takes 0 for "none". The number of a contact has room for 1023 of them.
static std::vector<uint32_t> contacts_without_a_number(uint32_t contacts)
{
    std::vector<uint32_t> found;
    for (uint32_t contact = 1; contact <= contacts; contact++) {
        touch(FINGER_DOWN, ON_PICTURE);
        if (!QUICK_CONTACT_NUMBER(cine_quick_touch_state.contact))
            found.push_back(contact);
        touch(FINGER_UP, ON_PICTURE);
    }
    return found;
}

TEST_F(QuickTouch, EachContactHasANumber)
{
    EXPECT_THAT(contacts_without_a_number(2100), IsEmpty());
}

// ---- a tap ----

TEST_F(QuickTouch, ShortTouchIsOneTap)
{
    short_touch(ON_ROW);

    EXPECT_EQ(tapped(), +QUICK_AT_ROW);
    EXPECT_EQ(tapped(), NOWHERE);
}

struct Duration {
    const char *name;
    uint32_t first_tick, ticks, tapped;
};

class TouchOf : public QuickTouch, public WithParamInterface<Duration> {};

INSTANTIATE_TEST_SUITE_P(Lasts, TouchOf, Values(
    Duration{"LessThanASecond", 0, SECOND - 1, QUICK_AT_ROW}, Duration{"ASecond", 0, SECOND, NOWHERE},
    Duration{"LessThanASecondWhileTheClockGoesThroughZero", ~0u - 10, SECOND - 1, QUICK_AT_ROW},
    Duration{"ASecondWhileTheClockGoesThroughZero", ~0u - 10, SECOND, NOWHERE}), CaseName{});

TEST_P(TouchOf, IsATapWhenItIsShorterThanASecond)
{
    cine_quick_touch_state.ticks = GetParam().first_tick;
    touch(FINGER_DOWN, ON_ROW);
    wait(GetParam().ticks);
    touch(FINGER_UP, ON_ROW);

    EXPECT_EQ(tapped(), GetParam().tapped);
}

struct Way {
    const char *name;
    Spot over;
    uint32_t tapped;
};

class FingerThatComesBack : public QuickTouch, public WithParamInterface<Way> {};

INSTANTIATE_TEST_SUITE_P(From, FingerThatComesBack, Values(
    Way{"Right28Steps", {168, 390}, QUICK_AT_ROW}, Way{"Right29Steps", {169, 390}, NOWHERE},
    Way{"Left28Steps", {112, 390}, QUICK_AT_ROW}, Way{"Left29Steps", {111, 390}, NOWHERE},
    Way{"Below28Steps", {140, 418}, QUICK_AT_ROW}, Way{"Below29Steps", {140, 419}, NOWHERE},
    Way{"Above28Steps", {140, 362}, QUICK_AT_ROW}, Way{"Above29Steps", {140, 361}, NOWHERE}), CaseName{});

TEST_P(FingerThatComesBack, HasTappedWhenItWasNear)
{
    touch(FINGER_DOWN, ON_ROW);
    touch(FINGER_MOVED, GetParam().over);
    touch(FINGER_UP, ON_ROW);

    EXPECT_EQ(tapped(), GetParam().tapped);
}

TEST_F(QuickTouch, ReleaseBesideTheFieldIsNoTap)
{
    touch(FINGER_DOWN, {104, 390});
    touch(FINGER_UP, {100, 390});

    EXPECT_EQ(tapped(), NOWHERE);
}

TEST_F(QuickTouch, ReleaseFarAwayOnTheSameFieldIsNoTap)
{
    touch(FINGER_DOWN, ON_ROW);
    touch(FINGER_UP, {172, 390});

    EXPECT_EQ(tapped(), NOWHERE);
}

struct Change {
    const char *name;
    uint32_t box;
};

class FieldThatChanges : public QuickTouch, public WithParamInterface<Change> {};

INSTANTIATE_TEST_SUITE_P(And, FieldThatChanges, Values(
    Change{"IsGone", 0}, Change{"IsShorter", QUICK_BOX(104, 368, 432, 52)}), CaseName{});

TEST_P(FieldThatChanges, IsNotTappedButKeepsTheFinger)
{
    touch(FINGER_DOWN, ON_ROW);
    cine_quick_touch_state.box[QUICK_AT_ROW] = GetParam().box;

    EXPECT_EQ(touch(FINGER_UP, ON_ROW), OURS);
    EXPECT_EQ(tapped(), NOWHERE);
}

// ---- events that are no finger of ours ----

struct Event {
    const char *name;
    uint32_t event_class, code;
};

class OtherEvent : public QuickTouch, public WithParamInterface<Event> {
protected:
    static uint32_t send()
    {
        const uint32_t slot[4] = {GetParam().event_class, GetParam().code, OUTER, OUTER_BYTES};
        return hand_out(slot);
    }
};

INSTANTIATE_TEST_SUITE_P(Is, OtherEvent, Values(
    Event{"OfAnotherClass", 1, FINGER_DOWN}, Event{"BeforeTheTouches", 0, 0xBE}, Event{"BehindTheTouches", 0, 0xD0},
    Event{"CodeZero", 0, 0}), CaseName{});

TEST_P(OtherEvent, IsCanons)
{
    touch(FINGER_DOWN, ON_ROW);

    EXPECT_EQ(send(), CANONS);
}

TEST_P(OtherEvent, DoesNotDisturbATap)
{
    touch(FINGER_DOWN, ON_ROW);
    send();
    touch(FINGER_UP, ON_ROW);

    EXPECT_EQ(tapped(), +QUICK_AT_ROW);
}

class UnnamedTouchEvent : public QuickTouch, public WithParamInterface<uint32_t> {};

INSTANTIATE_TEST_SUITE_P(OfOneFinger, UnnamedTouchEvent, testing::Range(0xC2u, 0xC7u));
INSTANTIATE_TEST_SUITE_P(OfTwoFingers, UnnamedTouchEvent, testing::Range(0xC9u, 0xD0u));

TEST_P(UnnamedTouchEvent, IsOursDuringATouchOfOurs)
{
    touch(FINGER_DOWN, ON_ROW);

    EXPECT_EQ(touch(GetParam(), ON_ROW), OURS);
}

TEST_P(UnnamedTouchEvent, IsCanonsDuringATouchOfCanons)
{
    touch(FINGER_DOWN, ON_PICTURE);

    EXPECT_EQ(touch(GetParam(), ON_ROW), CANONS);
}

TEST_F(QuickTouch, UnnamedEventOfOneFingerLeavesTheTap)
{
    touch(FINGER_DOWN, ON_ROW);
    touch(0xC2, ON_ROW);
    touch(FINGER_UP, ON_ROW);

    EXPECT_EQ(tapped(), +QUICK_AT_ROW);
}

TEST_F(QuickTouch, UnnamedEventOfTwoFingersEndsTheTap)
{
    touch(FINGER_DOWN, ON_ROW);
    touch(0xCF, ON_ROW);
    touch(FINGER_UP, ON_ROW);

    EXPECT_EQ(tapped(), NOWHERE);
}

TEST_F(QuickTouch, EventsWithoutABeginningAreCanons)
{
    const Owners owners = {touch(FINGER_UP, ON_ROW), touch(FINGER_MOVED, ON_ROW), touch(TWO_FINGERS_UP, ON_ROW), unreadable_touch(FINGER_UP)};

    EXPECT_THAT(owners, Each(CANONS));
}

TEST_F(QuickTouch, TapAfterEventsWithoutABeginningCounts)
{
    touch(FINGER_MOVED, ON_ROW);
    touch(FINGER_UP, ON_ROW);

    short_touch(ON_ROW);

    EXPECT_EQ(tapped(), +QUICK_AT_ROW);
}

// Between two ticks of the worker Canon can have opened a screen of its own there.
TEST_F(QuickTouch, FingerOnAScreenOfCanonsIsCanons)
{
    camera.picture_free = false;

    EXPECT_THAT(short_touch(ON_ROW), Each(CANONS));
}

// ---- Magic Lantern's menu ----

TEST_F(QuickTouch, FingerInMagicLanternsMenuIsNotOurs)
{
    camera.ml_menu = true;

    EXPECT_THAT(short_touch(ON_ROW), Each(CANONS));
}

TEST_F(QuickTouch, FingerThatWasDownBeforeTheMenuStaysOurs)
{
    touch(FINGER_DOWN, ON_ROW);
    camera.ml_menu = true;

    EXPECT_EQ(touch(FINGER_UP, ON_ROW), OURS);
}

TEST_F(QuickTouch, FingerAfterTheMenuIsOursAgain)
{
    camera.ml_menu = true;
    short_touch(ON_ROW);
    camera.ml_menu = false;

    EXPECT_THAT(short_touch(ON_ROW), Each(OURS));
}

// ---- records that cannot be right ----

// Canon uses its records in turn: one can have been written over. Or an address makes no sense.
struct BadRecord {
    const char *name;
    uint32_t outer, bytes;    // of the event
    uint32_t address, value;  // a word that is wrong, address 0: none
};

class DamagedTouch : public QuickTouch, public WithParamInterface<BadRecord> {
protected:
    static uint32_t damaged(uint32_t code)
    {
        write_finger(code, ON_ROW);
        words[GetParam().address] = GetParam().value;
        const uint32_t slot[4] = {0, code, GetParam().outer, GetParam().bytes};
        return hand_out(slot);
    }
};

constexpr uint32_t MEMORY_END = 0x80000000, BESIDE_THE_SCREEN = point_on_screen(ON_ROW) >> 16 << 16 | CANON_TOUCH_WIDTH,
                   BELOW_THE_SCREEN = (point_on_screen(ON_ROW) & 0xFFFF) | CANON_TOUCH_HEIGHT << 16;
INSTANTIATE_TEST_SUITE_P(With, DamagedTouch, Values(
    BadRecord{"EightBytes", OUTER, 8, 0, 0}, BadRecord{"SixteenBytes", OUTER, 16, 0, 0},
    BadRecord{"OddAddress", OUTER + 2, OUTER_BYTES, 0, 0}, BadRecord{"NoAddress", 0, OUTER_BYTES, 0, 0},
    BadRecord{"AddressInTheFirstPage", 0xFFC, OUTER_BYTES, 0, 0},
    BadRecord{"AddressAtTheEndOfTheMemory", MEMORY_END - 8, OUTER_BYTES, 0, 0},
    BadRecord{"AddressInCanonsProgram", 0xE0000000, OUTER_BYTES, 0, 0},
    BadRecord{"AnotherFirstWord", OUTER, OUTER_BYTES, OUTER, 1},
    BadRecord{"OddAddressOfTheFinger", OUTER, OUTER_BYTES, OUTER + 4, RECORD + 1},
    BadRecord{"NoAddressOfTheFinger", OUTER, OUTER_BYTES, OUTER + 4, 0},
    BadRecord{"FingerAtTheEndOfTheMemory", OUTER, OUTER_BYTES, OUTER + 4, MEMORY_END - 16},
    BadRecord{"RecordOfAnotherEvent", OUTER, OUTER_BYTES, RECORD, 5},
    BadRecord{"FingerBesideTheScreen", OUTER, OUTER_BYTES, RECORD + 16, BESIDE_THE_SCREEN},
    BadRecord{"FingerBelowTheScreen", OUTER, OUTER_BYTES, RECORD + 16, BELOW_THE_SCREEN}), CaseName{});

TEST_P(DamagedTouch, ThatBeginsIsCanonsToTheEnd)
{
    const Owners owners = {damaged(FINGER_DOWN), touch(FINGER_MOVED, ON_ROW), touch(FINGER_UP, ON_ROW)};

    EXPECT_THAT(owners, Each(CANONS));
}

TEST_P(DamagedTouch, InTheMiddleStaysOurs)
{
    const Owners owners = {touch(FINGER_DOWN, ON_ROW), damaged(FINGER_MOVED), touch(FINGER_UP, ON_ROW)};

    EXPECT_THAT(owners, Each(OURS));
}

TEST_P(DamagedTouch, InTheMiddleEndsTheTap)
{
    touch(FINGER_DOWN, ON_ROW);
    damaged(FINGER_MOVED);
    touch(FINGER_UP, ON_ROW);

    EXPECT_EQ(tapped(), NOWHERE);
}

TEST_P(DamagedTouch, LeavesTheNextTapAsItIs)
{
    damaged(FINGER_DOWN);
    touch(FINGER_UP, ON_ROW);

    short_touch(ON_ROW);

    EXPECT_EQ(tapped(), +QUICK_AT_ROW);
}

class AddressThatMakesNoSense : public DamagedTouch {
protected:
    ~AddressThatMakesNoSense() override { after_read = nullptr; }
};

INSTANTIATE_TEST_SUITE_P(Is, AddressThatMakesNoSense, Values(
    BadRecord{"Odd", OUTER + 2, OUTER_BYTES, 0, 0}, BadRecord{"Zero", 0, OUTER_BYTES, 0, 0},
    BadRecord{"InTheFirstPage", 0xFFC, OUTER_BYTES, 0, 0},
    BadRecord{"AtTheEndOfTheMemory", MEMORY_END - 8, OUTER_BYTES, 0, 0},
    BadRecord{"InCanonsProgram", 0xE0000000, OUTER_BYTES, 0, 0}), CaseName{});

TEST_P(AddressThatMakesNoSense, IsNotRead)
{
    std::vector<uint32_t> read;
    after_read = [&read](uint32_t address) { read.push_back(address); };

    damaged(FINGER_DOWN);

    EXPECT_THAT(read, IsEmpty());
}

struct Edge {
    const char *name;
    uint32_t outer, record;
};

class RecordAtTheEdge : public QuickTouch, public WithParamInterface<Edge> {};

INSTANTIATE_TEST_SUITE_P(Of, RecordAtTheEdge, Values(
    Edge{"TheFirstUsedPage", 0x1000, 0x100C}, Edge{"TheEndOfTheMemory", MEMORY_END - 12, MEMORY_END - 32}), CaseName{});

TEST_P(RecordAtTheEdge, IsRead)
{
    write_finger(FINGER_DOWN, ON_ROW, 1, GetParam().outer, GetParam().record);
    const uint32_t slot[4] = {0, FINGER_DOWN, GetParam().outer, OUTER_BYTES};

    EXPECT_EQ(hand_out(slot), OURS);
}

// ---- more fingers, or a release that is lost: both when the first one is ours and when it is Canon's ----

struct First {
    const char *name;
    Spot first, others;  // where the first finger is, and all others
    uint32_t owner, other_owner;
};
constexpr First FIRST_IS_OURS = {"OursFirst", ON_ROW, ON_PICTURE, OURS, CANONS};
constexpr First FIRST_IS_CANONS = {"CanonsFirst", ON_PICTURE, ON_ROW, CANONS, OURS};

struct Step {
    uint32_t code, finger;  // finger 0: cannot be read
};
struct Fingers {
    const char *name;
    std::vector<Step> steps;  // all fingers are up at the end
};

static Step down(uint32_t finger) { return {FINGER_DOWN, finger}; }
static Step up(uint32_t finger) { return {FINGER_UP, finger}; }
static Step moved(uint32_t finger) { return {FINGER_MOVED, finger}; }
static Step unreadable_down() { return {FINGER_DOWN, 0}; }
static Step two_down() { return {TWO_FINGERS_DOWN, 2}; }
static Step two_up() { return {TWO_FINGERS_UP, 2}; }

static Owners play(const std::vector<Step> &steps, const First &spots)
{
    Owners owners;
    for (const Step &step : steps)
        owners.push_back(!step.finger ? unreadable_touch(step.code)
            : touch(step.code, step.finger == 1 ? spots.first : spots.others, step.finger));
    return owners;
}

class SeveralFingers : public QuickTouch, public WithParamInterface<std::tuple<First, Fingers>> {
public:
    static std::string name(const testing::TestParamInfo<ParamType> &info)
    {
        return std::string(std::get<First>(info.param).name) + std::get<Fingers>(info.param).name;
    }

protected:
    static const First &first() { return std::get<First>(GetParam()); }
    static Owners play_all() { return play(std::get<Fingers>(GetParam()).steps, first()); }
};

INSTANTIATE_TEST_SUITE_P(With, SeveralFingers, Combine(Values(FIRST_IS_OURS, FIRST_IS_CANONS), Values(
    Fingers{"SecondInBetween", {down(1), down(2), moved(2), up(2), up(1)}},
    Fingers{"SecondThatStaysLonger", {down(1), down(2), up(1), moved(2), up(2)}},
    // Canon can give the number of the finger that went to the next one.
    Fingers{"NumberOfTheFirstAgain", {down(1), down(2), up(1), down(1), moved(2), up(1), moved(2), up(2)}},
    Fingers{"ThirdFinger", {down(1), down(2), up(1), moved(2), down(3), moved(2), up(3), up(2)}},
    Fingers{"TwoAtOnce", {down(1), two_down(), moved(2), two_up(), up(1)}},
    Fingers{"TwoAtOnceTwice", {down(1), two_down(), two_down(), two_up(), two_up(), up(1)}},
    Fingers{"SecondThatGoesAsTwo", {down(1), down(2), moved(2), two_up(), up(1)}},
    Fingers{"TwoThatBecomeOne", {down(1), two_down(), two_up(), down(2), two_up(), up(1)}},
    Fingers{"UnreadableSecond", {down(1), unreadable_down(), up(1), down(3), up(3), up(2)}},
    Fingers{"UnreadableSecondThatMoves", {down(1), unreadable_down(), up(1), moved(2), down(3), up(3), moved(2),
                                          down(3), up(3), moved(2), up(2)}},
    Fingers{"TwoUnreadableOnes", {down(1), unreadable_down(), unreadable_down(), up(1), moved(2), down(4), up(4),
                                  up(2), up(3)}})), SeveralFingers::name);

TEST_P(SeveralFingers, AllGoTheWayOfTheFirst)
{
    EXPECT_THAT(play_all(), Each(first().owner));
}

TEST_P(SeveralFingers, AreNoTap)
{
    play_all();

    EXPECT_EQ(tapped(), NOWHERE);
}

TEST_P(SeveralFingers, NextTouchIsANewOne)
{
    play_all();

    EXPECT_THAT(short_touch(first().others), Each(first().other_owner));
}

TEST_F(QuickTouch, TouchThatBeginsWithTwoFingersIsCanons)
{
    const Owners owners = {touch(TWO_FINGERS_DOWN, ON_ROW), touch(FINGER_DOWN, ON_ROW, 2), touch(0xC9, ON_ROW),
                           touch(TWO_FINGERS_UP, ON_ROW), touch(FINGER_UP, ON_ROW, 2)};

    EXPECT_THAT(owners, Each(CANONS));
}

TEST_F(QuickTouch, TapAfterTwoFingersCounts)
{
    touch(TWO_FINGERS_DOWN, ON_ROW);
    touch(TWO_FINGERS_UP, ON_ROW);

    short_touch(ON_ROW);

    EXPECT_EQ(tapped(), +QUICK_AT_ROW);
}

// There is room for four fingers whose number is not known.
TEST_F(QuickTouch, FifthUnreadableFingerIsNotCounted)
{
    play({down(1), unreadable_down(), unreadable_down(), unreadable_down(), unreadable_down(), unreadable_down(),
          up(1), up(0), up(0), up(0), up(0)}, FIRST_IS_OURS);

    EXPECT_THAT(short_touch(ON_PICTURE), Each(CANONS));
}

class LostRelease : public QuickTouch, public WithParamInterface<First> {};

INSTANTIATE_TEST_SUITE_P(Of, LostRelease, Values(FIRST_IS_OURS, FIRST_IS_CANONS), CaseName{});

TEST_P(LostRelease, SameFingerAgainIsANewTouch)
{
    touch(FINGER_DOWN, GetParam().first);

    EXPECT_THAT(short_touch(GetParam().others), Each(GetParam().other_owner));
}

TEST_P(LostRelease, OtherFingersAreRightAgainAfterTwoTouches)
{
    touch(FINGER_DOWN, GetParam().first, 1);
    short_touch(GetParam().others, 2);
    short_touch(GetParam().others, 3);

    EXPECT_THAT(short_touch(GetParam().others, 4), Each(GetParam().other_owner));
}

TEST_F(QuickTouch, LostReleaseOfTwoFingersCostsTwoTouches)
{
    touch(TWO_FINGERS_DOWN, ON_PICTURE);
    short_touch(ON_ROW);
    short_touch(ON_ROW);

    EXPECT_THAT(short_touch(ON_ROW), Each(OURS));
}

TEST_F(QuickTouch, LostReleaseOfAnUnreadableFingerCostsTwoTouches)
{
    unreadable_touch(FINGER_DOWN);
    touch(FINGER_MOVED, ON_PICTURE, 2);
    short_touch(ON_ROW, 3);
    short_touch(ON_ROW, 3);

    EXPECT_THAT(short_touch(ON_ROW, 3), Each(OURS));
}
