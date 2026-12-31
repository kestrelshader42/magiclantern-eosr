// False color in the display: the six ranges of brightness go in and out again, and Canon is answered for each picture whether they are on.
// Canon can refuse any call, for example while the display goes dark. Then nobody may believe that the ranges are in, or out.
// How to run it: README.md
// FROM: cine_level_ranges_driver.c
#include "case_name.h"
#include "mock_level_unit.h"

extern "C" {
const struct cine_canon cine_canon = canon_with_the_level_unit();
struct cine_false_color cine_false_color;
}

using testing::_;
using testing::ElementsAre;
using testing::Eq;
using testing::NiceMock;
using testing::Range;
using testing::Return;
using testing::Values;
using testing::WithParamInterface;

constexpr uint32_t REAR = 0, FINDER = 1;
constexpr uint32_t CANONS_CALL = 0xE0000001;  // from somewhere in Canon's program, for no picture
constexpr uint32_t ALL_SIX = 0x3F;

class LevelRanges : public testing::Test {
protected:
    NiceMock<LevelUnit> unit;

    LevelRanges()
    {
        for (uint16_t i = 0; i < CINE_FALSE_RANGES; i++)
            cine_false_color.now[i] = {uint16_t(100 * i), uint16_t(100 * i + 50)};
    }
    void painted(uint32_t display = REAR)
    {
        ASSERT_EQ(cine_level_ranges_paint(display), 0u);
        cine_false_color.ready[display] = cine_false_color.used[display] = 1;
        unit.on[display] = 1;
        unit.calls = 0;
    }
};

// ---- into the display ----

TEST_F(LevelRanges, AllSixGoIntoTheDisplay)
{
    EXPECT_EQ(cine_level_ranges_paint(FINDER), 0u);

    EXPECT_EQ(unit.ranges_on(FINDER), 6);
    EXPECT_EQ(cine_false_color.on[FINDER], ALL_SIX);
    EXPECT_EQ(unit.ranges_on(REAR), 0);
}

TEST_F(LevelRanges, EachHasItsLevelsAndItsColor)
{
    cine_level_ranges_paint(REAR);

    const PaintedRange &green = unit.ranges[REAR][CINE_GREEN];
    EXPECT_EQ(green.from, 200u);
    EXPECT_EQ(green.to, 250u);
    EXPECT_THAT(green.color, ElementsAre(173, 42, 26));
}

TEST_F(LevelRanges, NewLevelsReplaceTheOldOnes)
{
    painted();
    cine_false_color.now[CINE_RED] = {4000, 4095};

    EXPECT_EQ(cine_level_ranges_paint(REAR), 0u);

    EXPECT_EQ(unit.ranges[REAR][CINE_RED].from, 4000u);
    EXPECT_EQ(unit.ranges_on(REAR), 6);
}

// Six off, six times levels and color, six on.
class RefusedWhilePainting : public LevelRanges, public WithParamInterface<int> {};

INSTANTIATE_TEST_SUITE_P(Call, RefusedWhilePainting, Range(1, 25));

TEST_P(RefusedWhilePainting, IsSaid)
{
    unit.refuses_from = GetParam();

    EXPECT_EQ(cine_level_ranges_paint(REAR), 1u);

    EXPECT_EQ(unit.calls, GetParam());  // and nothing is tried after it
    EXPECT_FALSE(unit.locked);
}

TEST_F(LevelRanges, NothingIsWrittenWithoutTheLock)
{
    EXPECT_CALL(unit, others_wait).WillOnce(Return(1));
    EXPECT_CALL(unit, others_go).Times(0);

    EXPECT_EQ(cine_level_ranges_paint(REAR), 1u);

    EXPECT_EQ(unit.calls, 0);
}

TEST_F(LevelRanges, NothingIsWrittenWhenTheDisplayGoesDarkBeforeTheLock)
{
    EXPECT_CALL(unit, others_wait).WillOnce([this] {
        cine_false_color_unit_override(REAR, 0, CANONS_CALL);
        unit.locked = true;
        return 0;
    });

    EXPECT_EQ(cine_level_ranges_paint(REAR), 1u);

    EXPECT_EQ(unit.calls, 0);
    EXPECT_FALSE(unit.locked);
}

// ---- out of it again ----

TEST_F(LevelRanges, AllSixGoOutAgain)
{
    painted();

    cine_level_ranges_leave(REAR);

    EXPECT_EQ(unit.ranges_on(REAR), 0);
    EXPECT_EQ(unit.on[REAR], 0u);
    EXPECT_EQ(cine_false_color.used[REAR], 0u);
    EXPECT_EQ(cine_false_color.ready[REAR], 0u);
}

TEST_F(LevelRanges, UnitStaysOnForCanonsZebra)
{
    painted();
    cine_false_color.canons[REAR] = 1;

    cine_level_ranges_leave(REAR);

    EXPECT_EQ(unit.on[REAR], 1u);
    EXPECT_EQ(cine_false_color.used[REAR], 0u);
}

// Five ranges off, range 0 off, and the word for the unit.
class RefusedWhileLeaving : public LevelRanges, public WithParamInterface<int> {};

INSTANTIATE_TEST_SUITE_P(Call, RefusedWhileLeaving, Range(1, 8));

TEST_P(RefusedWhileLeaving, IsNotDone)
{
    painted();
    unit.refuses_from = GetParam();

    cine_level_ranges_leave(REAR);

    EXPECT_EQ(cine_false_color.used[REAR], 1u);
    EXPECT_FALSE(unit.locked);
}

TEST_P(RefusedWhileLeaving, IsDoneAtTheNextTry)
{
    painted();
    unit.refuses_from = GetParam();
    cine_level_ranges_leave(REAR);
    unit.refuses_from = 0;

    cine_level_ranges_leave(REAR);

    EXPECT_EQ(cine_false_color.used[REAR], 0u);
    EXPECT_EQ(unit.ranges_on(REAR), 0);
}

TEST_F(LevelRanges, IsNotDoneWhenCanonWantsAnotherWordMeanwhile)
{
    painted();
    EXPECT_CALL(unit, level_unit(REAR, 0, 0)).WillOnce([](uint32_t, uint32_t, uint32_t) {
        cine_false_color.canons[REAR] = 1;
        return 0;
    });

    cine_level_ranges_leave(REAR);

    EXPECT_EQ(cine_false_color.used[REAR], 1u);
}

TEST_F(LevelRanges, DarkDisplayIsNotAsked)
{
    painted();
    cine_false_color_unit_override(REAR, 0, CANONS_CALL);

    cine_level_ranges_leave(REAR);

    EXPECT_EQ(unit.calls, 0);
    EXPECT_EQ(cine_false_color.used[REAR], 1u);
    EXPECT_EQ(cine_false_color.ready[REAR], 0u);
}

// Canon's highlight alert of the playback uses range 0.
TEST_F(LevelRanges, RangeOfTheHighlightAlertStaysCanons)
{
    painted();
    words[CINE_HIGHLIGHT_ALERT] = 1;
    cine_false_color_unit_override(REAR, 1, CANONS_CALL);

    cine_level_ranges_leave(REAR);

    EXPECT_EQ(unit.ranges_on(REAR), 1);
    EXPECT_TRUE(unit.ranges[REAR][CINE_PURPLE].on);
    EXPECT_EQ(cine_false_color.used[REAR], 0u);
}

TEST_F(LevelRanges, HighlightAlertThatHasCalledNothingHasNoRange)
{
    painted();
    words[CINE_HIGHLIGHT_ALERT] = 1;

    cine_level_ranges_leave(REAR);

    EXPECT_EQ(unit.ranges_on(REAR), 0);
}

// ---- the answer for Canon, at each picture ----

class Answer : public LevelRanges {
protected:
    static uint32_t picture(uint32_t canons_word, uint32_t display = REAR)
    {
        return cine_false_color_unit_override(display, canons_word, CINE_LEVEL_PICTURE);
    }
};

TEST_F(Answer, IsOnWhileOurRangesAreIn)
{
    painted();
    cine_false_color.live = 1;

    EXPECT_EQ(picture(0), 1u);

    EXPECT_EQ(cine_false_color.painted[REAR], 1u);
}

struct State {
    const char *name;
    uint32_t ready;
    uint32_t live;
};

class NotOurPicture : public Answer, public WithParamInterface<State> {};

INSTANTIATE_TEST_SUITE_P(With, NotOurPicture, Values(
    State{"Nothing", 0, 0}, State{"RangesThatAreNotReady", 0, 1}, State{"SomethingOverThePicture", 1, 0}), CaseName{});

TEST_P(NotOurPicture, KeepsCanonsWord)
{
    cine_false_color.ready[REAR] = GetParam().ready;
    cine_false_color.live = GetParam().live;

    EXPECT_EQ(picture(0), 0u);
    EXPECT_EQ(picture(1), 1u);

    EXPECT_EQ(cine_false_color.painted[REAR], 0u);
}

TEST_F(Answer, OtherDisplayKeepsCanonsWord)
{
    painted(FINDER);
    cine_false_color.live = 1;

    EXPECT_EQ(picture(0, REAR), 0u);
}

TEST_F(Answer, PictureSaysThatTheDisplayIsOnAgain)
{
    cine_false_color_unit_override(REAR, 0, CANONS_CALL);
    ASSERT_EQ(cine_false_color.dark[REAR], 1u);

    picture(0);

    EXPECT_EQ(cine_false_color.dark[REAR], 0u);
    EXPECT_EQ(cine_false_color.pictures[REAR], 1u);
}

TEST_F(Answer, CallOfCanonsForNoPictureIsNoted)
{
    EXPECT_EQ(cine_false_color_unit_override(REAR, 1, CANONS_CALL), 1u);

    EXPECT_EQ(cine_false_color.others[REAR], 1u);
    EXPECT_EQ(cine_false_color.switched, 1u);
    EXPECT_EQ(cine_false_color.canons[REAR], 1u);
}

TEST_F(Answer, OurOwnCallChangesNothing)
{
    EXPECT_EQ(cine_false_color_unit_override(REAR, 1, 0x00100000), 1u);

    EXPECT_EQ(cine_false_color.canons[REAR], 0u);
    EXPECT_EQ(cine_false_color.others[REAR], 0u);
}

TEST_F(Answer, ThirdDisplayKeepsCanonsWord) { EXPECT_EQ(picture(1, 2), 1u); }
