// SET or Magnify in place of the depth-of-field button. Held for a second it is ours. A short press goes to Canon when it is let go: Canon always
// gets both halves of a press, or neither.
// How to run it: README.md
// FROM: cine_quick_hold.c cine_quick_keys.c cine_quick_touch.c
#include <gmock/gmock.h>
#include <functional>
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
using testing::ElementsAre;
using testing::IsEmpty;
using testing::Values;
using testing::WithParamInterface;

constexpr uint32_t SECOND = 50;     // in ticks
constexpr uint32_t OURS = 1, CANONS = 0;

struct Key {
    const char *name;
    uint32_t press, release;
    uint32_t other;  // the key that is not chosen
};
constexpr Key KEY_SET = {"Set", SET, SET_FREE, MAGNIFY}, KEY_MAGNIFY = {"Magnify", MAGNIFY, MAGNIFY_FREE, SET};

// The row is closed, and "chosen" is the button.
class HeldKey : public testing::Test {
protected:
    explicit HeldKey(const Key &key) : chosen(key)
    {
        wait(3);
    }
    ~HeldKey() override { after_read = nullptr; }

    // The worker. Returns how often the key was held for a second.
    uint32_t wait(uint32_t ticks, uint32_t button) const
    {
        uint32_t held = 0;
        for (uint32_t tick = 0; tick < ticks; tick++) {
            cine_quick_touch_state.ticks++;
            held += cine_quick_hold_tick(button);
        }
        return held;
    }
    uint32_t wait(uint32_t ticks) const { return wait(ticks, chosen.press); }
    void short_press() const
    {
        key(chosen.press);
        key(chosen.release);
    }
    testing::Matcher<Codes> one_press() const { return ElementsAre(chosen.press, chosen.release); }

    const Key chosen;
};

class QuickHold : public HeldKey, public WithParamInterface<Key> {
protected:
    QuickHold() : HeldKey(GetParam()) {}
};

INSTANTIATE_TEST_SUITE_P(Of, QuickHold, Values(KEY_SET, KEY_MAGNIFY), CaseName{});

// ---- how long it is held ----

TEST_P(QuickHold, ShortPressReachesCanonAtItsRelease)
{
    key(chosen.press);
    wait(SECOND - 1);
    EXPECT_THAT(canon_got(), IsEmpty());

    key(chosen.release);

    EXPECT_THAT(canon_got(), one_press());
}

TEST_P(QuickHold, ShortPressIsNotHeld)
{
    key(chosen.press);

    EXPECT_EQ(wait(SECOND - 1), 0u);
}

TEST_P(QuickHold, LongPressCountsOnce)
{
    key(chosen.press);

    EXPECT_EQ(wait(SECOND), 1u);
    EXPECT_EQ(wait(1000), 0u);
}

TEST_P(QuickHold, LongPressNeverReachesCanon)
{
    key(chosen.press);
    wait(SECOND);
    key(chosen.release);

    EXPECT_THAT(canon_got(), IsEmpty());
}

TEST_P(QuickHold, SecondIsTheSameWhenTheClockGoesThroughZero)
{
    cine_quick_touch_state.ticks = ~0u - 10;
    key(chosen.press);

    EXPECT_EQ(wait(SECOND - 1), 0u);
    EXPECT_EQ(wait(1), 1u);
}

TEST_P(QuickHold, RepeatsOfAPressOfOursAreOurs)
{
    key(chosen.press);
    key(chosen.press, REPEAT);
    key(chosen.press, LONG_PRESS);

    EXPECT_THAT(canon_got(), IsEmpty());
}

TEST_P(QuickHold, RepeatsDoNotBeginTheSecondAnew)
{
    key(chosen.press);
    wait(SECOND - 1);
    key(chosen.press, REPEAT);

    EXPECT_EQ(wait(1), 1u);
}

// ---- several presses ----

TEST_P(QuickHold, QuickPressesReachCanonInTheirOrder)
{
    short_press();
    short_press();

    EXPECT_THAT(canon_got(), ElementsAre(chosen.press, chosen.release, chosen.press, chosen.release));
}

TEST_P(QuickHold, SecondPressIsHeldForASecondOfItsOwn)
{
    key(chosen.press);
    wait(SECOND - 1);
    key(chosen.release);
    key(chosen.press);

    EXPECT_EQ(wait(SECOND - 1), 0u);
    EXPECT_EQ(wait(1), 1u);
}

TEST_P(QuickHold, NumberOfThePressesCanBeginAnew)
{
    cine_quick_hold_state.press = 0xFFFFFFFE;

    short_press();
    short_press();

    EXPECT_THAT(canon_got(), ElementsAre(chosen.press, chosen.release, chosen.press, chosen.release));
}

TEST_P(QuickHold, PressAfterALostReleaseReachesCanon)
{
    key(chosen.press);
    wait(5);

    short_press();

    EXPECT_THAT(canon_got(), one_press());
}

TEST_P(QuickHold, ReleaseWithoutAPressIsCanons)
{
    EXPECT_EQ(key(chosen.release), CANONS);
}

// ---- the worker and Canon's task at the same moment ----

// The other task runs once, right after this word was read.
static void after_first_look_at(uint32_t word, const std::function<void()> &happens)
{
    after_read = [word, happens](uint32_t address) {
        if (address == word) {
            after_read = nullptr;
            happens();
        }
    };
}

TEST_P(QuickHold, ReleaseBeforeTheWorkerLooksIsShort)
{
    key(chosen.press);
    wait(SECOND - 1);
    cine_quick_touch_state.ticks++;
    key(chosen.release);

    EXPECT_EQ(cine_quick_hold_tick(chosen.press), 0u);
    EXPECT_THAT(canon_got(), one_press());
}

TEST_P(QuickHold, ReleaseWhileTheWorkerLooksIsShort)
{
    key(chosen.press);
    wait(SECOND - 1);
    after_first_look_at(CINE_CLIP, [this] { key(chosen.release); });

    EXPECT_EQ(wait(1), 0u);
    EXPECT_THAT(canon_got(), one_press());
}

TEST_P(QuickHold, WorkerThatLooksDuringTheReleaseMakesItLong)
{
    uint32_t held = 0;
    key(chosen.press);
    wait(SECOND - 1);
    after_first_look_at(CINE_CLIP, [this, &held] { held = wait(1); });
    key(chosen.release);

    EXPECT_EQ(held, 1u);
    EXPECT_THAT(canon_got(), IsEmpty());
}

TEST_P(QuickHold, NewPressWhileTheWorkerLooksIsNotLong)
{
    key(chosen.press);
    wait(SECOND - 1);
    after_first_look_at(CINE_CLIP, [this] { key(chosen.press); });

    EXPECT_EQ(wait(1), 0u);
}

// ---- other keys ----

TEST_P(QuickHold, OtherKeyIsCanonsAtOnce)
{
    EXPECT_EQ(key(chosen.other), CANONS);
    EXPECT_EQ(key(chosen.other + 1), CANONS);
}

TEST_P(QuickHold, OtherKeyDoesNotEndThePress)
{
    key(chosen.press);
    key(chosen.other);
    key(chosen.other + 1);

    EXPECT_EQ(wait(SECOND), 1u);
}

TEST_P(QuickHold, KeyOfAnotherClassIsCanons)
{
    const uint32_t slot[4] = {1, chosen.press, 0, 1};

    EXPECT_EQ(hand_out(slot), CANONS);
}

struct Kind {
    const char *name;
    uint32_t kind, owner;
};

class KindOfAPress : public HeldKey, public WithParamInterface<Kind> {
protected:
    KindOfAPress() : HeldKey(KEY_MAGNIFY) {}
};

// The two lowest bits of the third word. One that is no new press belongs to a press whose beginning was not ours.
INSTANTIATE_TEST_SUITE_P(Is, KindOfAPress, Values(
    Kind{"New", 0, OURS}, Kind{"NewWithOtherBits", 0xFFFFFFFC, OURS}, Kind{"Repeat", 1, CANONS}, Kind{"Long", 2, CANONS},
    Kind{"Unknown", 3, CANONS}), CaseName{});

TEST_P(KindOfAPress, DecidesWhoseItIs)
{
    EXPECT_EQ(key(chosen.press, GetParam().kind), GetParam().owner);
}

// ---- another button is chosen ----

TEST_P(QuickHold, PressMeansNothingWhenAnotherButtonIsChosenMeanwhile)
{
    key(chosen.press);

    EXPECT_EQ(wait(2 * SECOND, chosen.other), 0u);
    key(chosen.release);
    EXPECT_THAT(canon_got(), IsEmpty());
}

TEST_P(QuickHold, ReleaseOfTheOldButtonDoesNotEndThePressOfTheNewOne)
{
    key(chosen.press);
    wait(1, chosen.other);
    key(chosen.other);
    key(chosen.release);

    EXPECT_EQ(wait(SECOND, chosen.other), 1u);
}

TEST_P(QuickHold, KeyIsCanonsWhileTheButtonIsTheDepthOfFieldButton)
{
    wait(1, 0);

    short_press();

    EXPECT_THAT(canon_got(), one_press());
}

TEST_P(QuickHold, PressOfCanonsStaysCanonsWhenItsKeyIsChosen)
{
    wait(1, 0);
    key(chosen.press);
    wait(1);

    EXPECT_EQ(key(chosen.release), CANONS);
}

// ---- what is on the screen, and a clip ----

struct Moment {
    const char *name;
    std::function<void()> begins;
};

template <class Fixture>
class AtAMoment : public Fixture, public WithParamInterface<std::tuple<Key, Moment>> {
public:
    using ParamType = std::tuple<Key, Moment>;
    static std::string name(const testing::TestParamInfo<ParamType> &info)
    {
        return std::string(std::get<Key>(info.param).name) + std::get<Moment>(info.param).name;
    }

protected:
    AtAMoment() : Fixture(std::get<Key>(GetParam())) {}
    static const ParamType &GetParam() { return WithParamInterface<ParamType>::GetParam(); }
    static void moment_begins() { std::get<Moment>(GetParam()).begins(); }
    static void moment_is_over()
    {
        camera = {};
        words.clear();
    }
};

static const Moment LIVE_PICTURE_GONE = {"WithoutTheLivePicture", [] { camera.picture_free = false; }};
static const Moment ON_A_CABLE = {"WithADisplayOnACable", [] { camera.display = 2; }};
static const Moment IN_ML_MENU = {"InMagicLanternsMenu", [] { camera.ml_menu = true; }};
static const Moment CLIP_BEGINS = {"WhileAClipBegins", [] { words[CINE_CLIP] = 1; }};
static const Moment CLIP_ENDS = {"WhileAClipEnds", [] { words[CINE_CLIP] = 5; }};
// It drops every key then, so it would get only one of the two.
static const Moment CANON_EMPTIES_ITS_LIST = {"WhileCanonEmptiesItsList", [] { words[CANON_GUI_QUEUE] = 1; }};

class PressNotForUs : public AtAMoment<HeldKey> {};

INSTANTIATE_TEST_SUITE_P(Of, PressNotForUs, Combine(Values(KEY_SET, KEY_MAGNIFY),
    Values(LIVE_PICTURE_GONE, ON_A_CABLE, IN_ML_MENU, CLIP_BEGINS, CLIP_ENDS, CANON_EMPTIES_ITS_LIST)), PressNotForUs::name);

TEST_P(PressNotForUs, IsCanonsAtOnce)
{
    moment_begins();

    EXPECT_EQ(key(chosen.press), CANONS);
}

TEST_P(PressNotForUs, StaysCanonsAfterwards)
{
    moment_begins();
    key(chosen.press);
    moment_is_over();

    EXPECT_EQ(key(chosen.press, REPEAT), CANONS);
    EXPECT_EQ(key(chosen.release), CANONS);
}

TEST_P(PressNotForUs, IsNotHeld)
{
    moment_begins();
    key(chosen.press);
    moment_is_over();

    EXPECT_EQ(wait(2 * SECOND), 0u);
}

static const Moment CLIP_RUNS = {"WhenAClipHasBegun", [] { words[CINE_CLIP] = CINE_CLIP_RECORDS; }};

class InterruptedPress : public AtAMoment<HeldKey> {};

INSTANTIATE_TEST_SUITE_P(Of, InterruptedPress, Combine(Values(KEY_SET, KEY_MAGNIFY),
    Values(LIVE_PICTURE_GONE, ON_A_CABLE, IN_ML_MENU, CLIP_BEGINS, CLIP_RUNS, CANON_EMPTIES_ITS_LIST)), InterruptedPress::name);

TEST_P(InterruptedPress, ReachesNobody)
{
    key(chosen.press);
    moment_begins();
    key(chosen.release);

    EXPECT_THAT(canon_got(), IsEmpty());
}

TEST_P(InterruptedPress, IsForgottenAtTheNextOne)
{
    key(chosen.press);
    moment_begins();
    key(chosen.release);
    moment_is_over();
    canon_got();

    short_press();

    EXPECT_THAT(canon_got(), one_press());
}

TEST_P(QuickHold, ClipThatBeginsEndsThePress)
{
    key(chosen.press);
    words[CINE_CLIP] = CINE_CLIP_RECORDS;

    EXPECT_EQ(wait(2 * SECOND), 0u);
}

TEST_P(QuickHold, ClipThatEndsEndsThePress)
{
    words[CINE_CLIP] = CINE_CLIP_RECORDS;
    key(chosen.press);
    words[CINE_CLIP] = 0;

    EXPECT_EQ(wait(2 * SECOND), 0u);
}

TEST_P(QuickHold, LongPressCountsWhileAClipRuns)
{
    words[CINE_CLIP] = CINE_CLIP_RECORDS;
    key(chosen.press);

    EXPECT_EQ(wait(SECOND), 1u);
}

TEST_P(QuickHold, LongPressCountsInTheViewfinder)
{
    camera.display = 1;
    key(chosen.press);

    EXPECT_EQ(wait(SECOND), 1u);
}

// A menu has come and gone, and no key was the button in between.
TEST_P(QuickHold, PressThatTheWorkerHasGivenUpStaysGivenUp)
{
    key(chosen.press);
    wait(3, 0);

    EXPECT_EQ(wait(2 * SECOND), 0u);
}
