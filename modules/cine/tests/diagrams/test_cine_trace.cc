// Attack and Persistence: a finished map gets a brighter trace, and what the map before it showed fades instead of going out at once.
// How to run it: README.md
// FROM: cine_trace.c
#include <gtest/gtest.h>

#include "case_name.h"

extern "C" {
#include "cine_waveform.h"
}
#include "fake_map.h"

using testing::Values;

constexpr uint32_t LINE = CINE_CHOICE_MAKE(CINE_LINE, 0, 0, 0);
constexpr uint32_t SCALE_BESIDE_SPOT = CINE_BESIDE_SPOT;

struct Cell {
    const char *name;
    uint32_t choice;
    uint32_t count;   // in the new map
    uint32_t before;  // in the map on the display
    uint32_t becomes;
};

class CellOfTheTrace : public testing::TestWithParam<Cell> {};

TEST_P(CellOfTheTrace, Becomes)
{
    FakeMap map(512, GetParam().count), before(512, GetParam().before);

    cine_scopes_trace_draw(LINE | GetParam().choice, map.words(), before.words());

    EXPECT_EQ(map.cells_with(GetParam().becomes), 512u * 128);
}

// One step for each doubling of the count, and Attack lifts it by two or by four of them.
INSTANTIATE_TEST_SUITE_P(WithAttack, CellOfTheTrace, Values(
    Cell{"1", CINE_ATTACK(1u), 1, 0, 86}, Cell{"2", CINE_ATTACK(1u), 2, 0, 107}, Cell{"3AsOf2", CINE_ATTACK(1u), 3, 0, 107},
    Cell{"16", CINE_ATTACK(1u), 16, 0, 165}, Cell{"MoreFor1", CINE_ATTACK(2u), 1, 0, 129}, Cell{"TheMostFrom8On", CINE_ATTACK(2u), 8, 0, 179},
    Cell{"BrighterThanItsStep", CINE_ATTACK(2u), 200, 0, 200}, Cell{"Nothing", CINE_ATTACK(2u), 0, 0, 0},
    Cell{"Scale", CINE_ATTACK(2u), CINE_SECOND, 0, CINE_SECOND}), CaseName{});

INSTANTIATE_TEST_SUITE_P(WithPersistence, CellOfTheTrace, Values(
    Cell{"HalfIsLeft", CINE_FADE(1u), 0, 200, 100}, Cell{"SevenEighthsAreLeft", CINE_FADE(2u), 0, 200, 175},
    Cell{"BrighterNewOne", CINE_FADE(1u), 150, 200, 150}, Cell{"WeakerNewOne", CINE_FADE(1u), 50, 200, 100},
    Cell{"OldScale", CINE_FADE(2u), 0, CINE_SECOND, 0}, Cell{"TraceAsBrightAsAScale", CINE_FADE(2u), 0, CINE_BESIDE_SPOT, 149}), CaseName{});

INSTANTIATE_TEST_SUITE_P(WithBoth, CellOfTheTrace, Values(
    Cell{"BrighterNewOne", CINE_ATTACK(1u) | CINE_FADE(1u), 2, 200, 107}, Cell{"BrighterOldOne", CINE_ATTACK(1u) | CINE_FADE(2u), 2, 200, 175}),
    CaseName{});

// With the square of Spot the scale has a count of its own, which no trace may get.
INSTANTIATE_TEST_SUITE_P(BesideSpot, CellOfTheTrace, Values(
    Cell{"OldScale", CINE_SPOT | CINE_FADE(2u), 0, SCALE_BESIDE_SPOT, 0},
    Cell{"CountOfTheScale", CINE_SPOT | CINE_FADE(1u), SCALE_BESIDE_SPOT, 0, SCALE_BESIDE_SPOT + 1},
    Cell{"RestLikeTheScale", CINE_SPOT | CINE_FADE(2u), 0, 196, SCALE_BESIDE_SPOT + 1},
    Cell{"Square", CINE_SPOT | CINE_ATTACK(1u), CINE_SECOND, 0, CINE_SECOND}), CaseName{});

// The first map of a diagram has none before it.
TEST(Trace, NothingFadesWithoutAMapBefore)
{
    FakeMap map(512, 50);

    cine_scopes_trace_draw(LINE | CINE_FADE(2u), map.words(), nullptr);

    EXPECT_EQ(map.cells_with(50), 512u * 128);
}

TEST(Trace, MapIsNotTouchedWithBothOff) { cine_scopes_trace_draw(LINE, nullptr, nullptr); }

TEST(Trace, AttackThatIsNoneChangesNothing) { cine_scopes_trace_draw(LINE | CINE_ATTACK(3u), nullptr, nullptr); }

TEST(Trace, PersistenceThatIsNoneChangesNothing)
{
    FakeMap map(512, 50), before(512, 200);

    cine_scopes_trace_draw(LINE | CINE_FADE(3u), map.words(), before.words());

    EXPECT_EQ(map.cells_with(50), 512u * 128);
}

TEST(Trace, MapBeforeStaysAsItIs)
{
    FakeMap map(512, 50), before(512, 200);

    cine_scopes_trace_draw(LINE | CINE_ATTACK(2u) | CINE_FADE(2u), map.words(), before.words());

    EXPECT_EQ(before.cells_with(200), 512u * 128);
}

// The quarter of the line gives a cell its color.
TEST(Trace, ColorOfACellStays)
{
    FakeMap map(512, 1), before(512, 200);

    cine_scopes_trace_draw(LINE | CINE_ATTACK(1u) | CINE_FADE(1u), map.words(), before.words());

    EXPECT_EQ(map.quarter(127, 60), 0u);
    EXPECT_EQ(map.quarter(128, 60), 1u);
    EXPECT_EQ(map.quarter(383, 60), 2u);
    EXPECT_EQ(map.quarter(384, 60), 3u);
}

// 16 cells fill five words, and four of these cells lie in two words.
class CellOfAGroup : public testing::TestWithParam<uint32_t> {};

INSTANTIATE_TEST_SUITE_P(Number, CellOfAGroup, testing::Range(0u, 16u));

TEST_P(CellOfAGroup, ChangesAlone)
{
    FakeMap map(512), before(512);
    map.set_count(256 + GetParam(), 127, 1);
    before.set_count(32 + GetParam(), 0, 200);

    cine_scopes_trace_draw(LINE | CINE_ATTACK(1u) | CINE_FADE(1u), map.words(), before.words());

    EXPECT_EQ(map.count(256 + GetParam(), 127), 86u);
    EXPECT_EQ(map.count(32 + GetParam(), 0), 100u);
    EXPECT_EQ(map.cells_with(0), 512u * 128 - 2);
}

TEST(Trace, OtherAttackIsUsedAtOnce)
{
    FakeMap first(512, 1), second(512, 1);
    cine_scopes_trace_draw(LINE | CINE_ATTACK(1u), first.words(), nullptr);

    cine_scopes_trace_draw(LINE | CINE_ATTACK(2u), second.words(), nullptr);

    EXPECT_EQ(second.cells_with(129), 512u * 128);
}
