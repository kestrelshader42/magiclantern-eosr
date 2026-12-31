// False color: which brightness gets which color for each kind of picture, and when the six ranges are in the display. Canon may refuse, switch
// the display off, or use a range itself at any moment.
// How to run it: README.md
// FROM: cine_false_color.c cine_level_ranges_driver.c cine_waveform.c cine_waveform_open_driver.c
#include <utility>
#include <vector>

#include "case_name.h"
#include "mock_level_unit.h"

extern "C" {
const struct cine_canon cine_canon = canon_with_the_level_unit();
}

using testing::_;
using testing::ElementsAre;
using testing::NiceMock;
using testing::Range;
using testing::Values;
using testing::WithParamInterface;

constexpr uint32_t REAR = 0, FINDER = 1;
constexpr uint32_t ON_REAR = 1, ON_BOTH = 3, OFF = 0;  // where the user wants the colors
constexpr uint32_t CANONS_CALL = 0xE0000001;           // from somewhere in Canon's program, for no picture
constexpr uint32_t DISPLAYS = 0x006D0000;
constexpr uint32_t COLORS = DISPLAYS + CINE_RECORD_LIVE;  // of the picture on the rear screen: matrix, range, -, curve, -, highest code
constexpr int SECOND = 50;                             // ticks

// ---- the levels ----

typedef std::vector<std::pair<uint32_t, uint32_t>> Levels;  // purple, blue, green, pink, yellow, red, in 12 bits

struct Movie {
    const char *name;
    uint32_t choice;
    uint32_t curve;
    uint32_t highest;
    Levels levels;
};

class LevelsOfAMovie : public testing::TestWithParam<Movie> {};

INSTANTIATE_TEST_SUITE_P(In, LevelsOfAMovie, Values(
    Movie{"AStandardMovie", CINE_LEVELS_AUTO, 0, 0xFFFF, {{0, 111}, {112, 127}, {1564, 1707}, {2288, 2435}, {3876, 4011}, {4012, 4095}}},
    Movie{"CanonLog", CINE_LEVELS_AUTO, CINE_CURVE_LOG, 0, {{0, 535}, {536, 567}, {1368, 1447}, {1772, 1867}, {3896, 4011}, {4012, 4095}}},
    Movie{"CanonLog3", CINE_LEVELS_AUTO, CINE_CURVE_LOG_3, 1020, {{0, 531}, {532, 564}, {1367, 1441}, {1727, 1811}, {3893, 4011}, {4012, 4095}}},
    Movie{"CanonLog3AtALowIso", CINE_LEVELS_AUTO, CINE_CURVE_LOG_3, 685, {{0, 514}, {515, 518}, {1367, 1441}, {1727, 1811}, {2561, 2674}, {2675, 4095}}},
    Movie{"CanonLog3AThirdHigher", CINE_LEVELS_AUTO, CINE_CURVE_LOG_3, 704, {{0, 515}, {516, 520}, {1367, 1441}, {1727, 1811}, {2706, 2820}, {2821, 4095}}},
    Movie{"HdrPq", CINE_LEVELS_AUTO, CINE_CURVE_PQ, 0xFFFF, {{0, 31}, {32, 103}, {1516, 1587}, {1840, 1915}, {2756, 2847}, {2848, 4095}}},
    Movie{"HdrPqWithItsHighestCode", CINE_LEVELS_PQ, CINE_CURVE_PQ, 800, {{0, 31}, {32, 103}, {1516, 1587}, {1840, 1915}, {3028, 3119}, {3120, 4095}}},
    Movie{"CanonLog3ByHandInAStandardMovie", CINE_LEVELS_LOG_3, 0, 685, {{0, 531}, {532, 564}, {1367, 1441}, {1727, 1811}, {3893, 4011}, {4012, 4095}}},
    Movie{"StandardByHandInCanonLog3", CINE_LEVELS_STANDARD, CINE_CURVE_LOG_3, 685,
        {{0, 111}, {112, 127}, {1564, 1707}, {2288, 2435}, {3876, 4011}, {4012, 4095}}}), CaseName{});

TEST_P(LevelsOfAMovie, HaveTheirColors)
{
    struct cine_range range[CINE_FALSE_RANGES];

    cine_false_color_levels_make(GetParam().choice, GetParam().curve, GetParam().highest, range);

    Levels levels;
    for (const struct cine_range &one : range)
        levels.emplace_back(one.from, one.to);
    EXPECT_EQ(levels, GetParam().levels);
}

// ---- in the display ----

class FalseColor : public testing::Test {
protected:
    NiceMock<LevelUnit> unit;
    struct cine_camera camera = {1, 1, 1};
    uint32_t zebra = 0;          // Canon's own word for each picture
    bool pictures_come = true;

    void SetUp() override
    {
        words[CINE_DISPLAY_RECORD] = DISPLAYS;
        words[COLORS + 0x14] = 0xFFFF;
        words[COLORS + CINE_RECORD_BYTES + 0x14] = 0xFFFF;
    }

    // In each tick Canon asks the hook for one picture.
    void ticks(int many, uint32_t show = ON_REAR, uint32_t levels = CINE_LEVELS_AUTO)
    {
        const uint32_t display = word(CINE_DISPLAY);
        while (many--) {
            cine_false_color_tick(&camera, show, levels);
            if (pictures_come && camera.live)
                unit.on[display] = cine_false_color_unit_override(display, zebra, CINE_LEVEL_PICTURE);
        }
    }

    // Canon's highlight alert goes on, or off; a display that goes dark is an "off" too. Off: first the unit, then range 0.
    void canon_switches_the_unit(uint32_t to)
    {
        EXPECT_EQ(cine_false_color_unit_override(REAR, to, CANONS_CALL), to);
        unit.on[REAR] = to;
    }
    void canon_switches_range_0(bool to) { unit.ranges[REAR][CINE_PURPLE].on = to; }

    bool is_shown() const { return cine_false_color.shown; }
    static uint32_t why() { return cine_false_color.why; }
};

class Shown : public FalseColor {
protected:
    void SetUp() override
    {
        FalseColor::SetUp();
        ticks(3);
        ASSERT_TRUE(is_shown());
        unit.calls = 0;
    }
    void expect_none_left(uint32_t display = REAR) const
    {
        EXPECT_FALSE(is_shown());
        EXPECT_EQ(unit.ranges_on(display), 0);
        EXPECT_EQ(unit.on[display], 0u);
    }
};

TEST_F(FalseColor, OffTouchesNothing)
{
    ticks(10, OFF);

    EXPECT_EQ(unit.calls, 0);
    EXPECT_EQ(why(), uint32_t{CINE_NOT_WANTED});
}

TEST_F(FalseColor, OnPaintsWithAllSixRanges)
{
    ticks(3);

    EXPECT_TRUE(is_shown());
    EXPECT_EQ(unit.on[REAR], 1u);
    EXPECT_EQ(unit.ranges_on(REAR), 6);
    EXPECT_EQ(unit.ranges_on(FINDER), 0);
    EXPECT_EQ(unit.ranges[REAR][CINE_GREEN].from, 1564u);
}

TEST_F(Shown, RangesAreNotWrittenAgain)
{
    ticks(2 * SECOND);

    EXPECT_EQ(unit.calls, 0);
}

TEST_F(Shown, OtherChoiceBringsItsLevels)
{
    ticks(2, ON_REAR, CINE_LEVELS_PQ);

    EXPECT_EQ(unit.ranges[REAR][CINE_GREEN].from, 1516u);
    EXPECT_EQ(unit.ranges_on(REAR), 6);
}

TEST_F(Shown, OtherMovieBringsItsLevels)
{
    words[COLORS + 0xC] = CINE_CURVE_LOG_3;
    words[COLORS + 0x14] = 685;

    ticks(2);

    EXPECT_EQ(unit.ranges[REAR][CINE_RED].from, 2675u);
}

// A picture comes in the middle of the work. It must not have some of the old ranges and some of the new ones.
TEST_F(Shown, PictureNeverHasAMixtureOfRanges)
{
    ON_CALL(unit, range_colour).WillByDefault([](uint32_t display, uint32_t, uint32_t, uint32_t, uint32_t) {
        EXPECT_EQ(cine_false_color_unit_override(display, 0, CINE_LEVEL_PICTURE), 0u);
        return 0;
    });

    ticks(1, ON_REAR, CINE_LEVELS_PQ);

    EXPECT_GT(unit.calls, 0);
}

TEST_F(Shown, OffTakesAllOut)
{
    ticks(2, OFF);

    expect_none_left();
    EXPECT_EQ(cine_false_color.busy, 0u);
}

TEST_F(Shown, OffLeavesCanonsZebraOn)
{
    zebra = 1;
    ticks(3);

    ticks(2, OFF);

    EXPECT_EQ(unit.ranges_on(REAR), 0);
    EXPECT_EQ(unit.on[REAR], 1u);
}

// ---- movies that Auto does not know ----

class UnknownCurve : public Shown, public WithParamInterface<uint32_t> {
protected:
    void SetUp() override
    {
        Shown::SetUp();
        words[COLORS + 0xC] = GetParam();
    }
};

INSTANTIATE_TEST_SUITE_P(Number, UnknownCurve, Values(CINE_CURVE_HLG, 7));

TEST_P(UnknownCurve, HasNoColorsInAuto)
{
    ticks(3);

    expect_none_left();
    EXPECT_EQ(why(), uint32_t{CINE_OTHER_COLORS});
}

TEST_P(UnknownCurve, HasColorsWithAChoiceByHand)
{
    ticks(3, ON_REAR, CINE_LEVELS_STANDARD);

    EXPECT_TRUE(is_shown());
}

// ---- what is in the way ----

struct Obstacle {
    const char *name;
    uint32_t why;
    void (*comes)(struct cine_camera &camera);
    void (*goes)(struct cine_camera &camera);
};

class InTheWay : public Shown, public WithParamInterface<Obstacle> {};

INSTANTIATE_TEST_SUITE_P(Is, InTheWay, Values(
    Obstacle{"AnErrorOfCanons", CINE_CANON_ERROR, [](struct cine_camera &) { words[CINE_ERROR] = 1; }, [](struct cine_camera &) { words[CINE_ERROR] = 0; }},
    Obstacle{"ACable", CINE_CABLE, [](struct cine_camera &) { words[CINE_OUTPUT] = 2; }, [](struct cine_camera &) { words[CINE_OUTPUT] = 0; }},
    Obstacle{"NothingKnownAboutThePicture", CINE_OTHER_PICTURE, [](struct cine_camera &) { words[CINE_DISPLAY_RECORD] = 3; },
        [](struct cine_camera &) { words[CINE_DISPLAY_RECORD] = DISPLAYS; }},
    Obstacle{"PhotoMode", CINE_PHOTO, [](struct cine_camera &camera) { camera.movie = 0; }, [](struct cine_camera &camera) { camera.movie = 1; }},
    Obstacle{"AMenu", CINE_COVERED, [](struct cine_camera &camera) { camera.idle = 0; }, [](struct cine_camera &camera) { camera.idle = 1; }},
    Obstacle{"AClosedLiveView", CINE_COVERED, [](struct cine_camera &camera) { camera.live = 0; }, [](struct cine_camera &camera) { camera.live = 1; }}),
    CaseName{});

TEST_P(InTheWay, TakesTheColorsOff)
{
    GetParam().comes(camera);

    ticks(2);

    expect_none_left();
    EXPECT_EQ(why(), GetParam().why);
}

TEST_P(InTheWay, EndsByItself)
{
    GetParam().comes(camera);
    ticks(10);
    GetParam().goes(camera);

    ticks(4);

    EXPECT_TRUE(is_shown());
}

class InPhotos : public FalseColor {
protected:
    void SetUp() override
    {
        FalseColor::SetUp();
        camera.movie = 0;
    }
};

TEST_F(InPhotos, ColorsAreThereWhenTheUserWantsThemThere)
{
    ticks(3, ON_REAR | CINE_IN_PHOTOS);

    EXPECT_TRUE(is_shown());
}

TEST_F(InPhotos, MenuTakesTheColorsOff)
{
    ticks(3, ON_REAR | CINE_IN_PHOTOS);
    camera.idle = 0;

    ticks(3, ON_REAR | CINE_IN_PHOTOS);

    EXPECT_EQ(unit.ranges_on(REAR), 0);
    EXPECT_EQ(why(), uint32_t{CINE_COVERED});
}

TEST_F(InPhotos, OffIsOff)
{
    ticks(3, ON_REAR | CINE_IN_PHOTOS);

    ticks(3, CINE_IN_PHOTOS);

    EXPECT_EQ(unit.ranges_on(REAR), 0);
    EXPECT_EQ(why(), uint32_t{CINE_NOT_WANTED});
}

// ---- the display goes dark ----

class DarkDisplay : public Shown {
protected:
    void SetUp() override
    {
        Shown::SetUp();
        canon_switches_the_unit(0);
        canon_switches_range_0(false);
        pictures_come = false;
        unit.refuses_from = 1;  // Canon's functions refuse then
    }
};

// Not even a question: the display may have no clock any more.
TEST_F(DarkDisplay, GetsNoCall)
{
    ticks(SECOND);
    ticks(SECOND, OFF);

    EXPECT_EQ(unit.calls, 0);
    EXPECT_EQ(cine_false_color.busy, 1u);
}

TEST_F(DarkDisplay, HasAllSixAgainWithTheNextPictures)
{
    ticks(SECOND);
    unit.refuses_from = 0;
    pictures_come = true;

    ticks(6);

    EXPECT_TRUE(is_shown());
    EXPECT_EQ(unit.ranges_on(REAR), 6);
}

// Dark for less than a tick, between two pictures. Canon's second step, range 0, comes up to two ticks later.
class DarkForAMoment : public Shown, public WithParamInterface<int> {};

INSTANTIATE_TEST_SUITE_P(TicksToRange0, DarkForAMoment, Range(0, 3));

TEST_P(DarkForAMoment, HasAllSixAgain)
{
    canon_switches_the_unit(0);
    ticks(GetParam());
    canon_switches_range_0(false);

    ticks(6);

    EXPECT_TRUE(is_shown());
    EXPECT_EQ(unit.ranges_on(REAR), 6);
}

TEST_F(Shown, NoPictureForHalfASecondTakesTheColorsOff)
{
    pictures_come = false;

    ticks(20);
    EXPECT_EQ(why(), uint32_t{CINE_FINE});
    ticks(10);

    EXPECT_EQ(why(), uint32_t{CINE_COVERED});
    EXPECT_EQ(unit.ranges_on(REAR), 0);
    EXPECT_EQ(cine_false_color.busy, 0u);
}

TEST_F(Shown, ColorsComeBackWithThePictures)
{
    pictures_come = false;
    ticks(2 * SECOND);
    pictures_come = true;

    ticks(4);

    EXPECT_TRUE(is_shown());
    EXPECT_EQ(unit.ranges_on(REAR), 6);
}

// ---- two displays ----

TEST_F(Shown, ViewfinderHasNoColorsWhenOnlyTheRearScreenIsWanted)
{
    words[CINE_DISPLAY] = FINDER;

    ticks(3);

    EXPECT_EQ(unit.ranges_on(FINDER), 0);
    expect_none_left();
}

TEST_F(Shown, ColorsGoAlongToTheViewfinder)
{
    words[CINE_DISPLAY] = FINDER;

    ticks(3, ON_BOTH);

    EXPECT_TRUE(is_shown());
    EXPECT_EQ(unit.ranges_on(FINDER), 6);
    EXPECT_EQ(unit.ranges_on(REAR), 0);
}

TEST_F(Shown, ColorsGoAlongBackToTheRearScreen)
{
    words[CINE_DISPLAY] = FINDER;
    ticks(3, ON_BOTH);
    words[CINE_DISPLAY] = REAR;

    ticks(3, ON_BOTH);

    EXPECT_EQ(unit.ranges_on(REAR), 6);
    EXPECT_EQ(unit.ranges_on(FINDER), 0);
}

// ---- Canon refuses ----

TEST_F(FalseColor, RefusalInTheMiddleLeavesNoColors)
{
    ticks(1);
    unit.refuses_from = 5;

    ticks(1);

    EXPECT_EQ(cine_false_color.refused, 1u);
    EXPECT_EQ(cine_false_color.ready[REAR], 0u);
    EXPECT_EQ(unit.on[REAR], 0u);
}

class Refused : public FalseColor {
protected:
    void SetUp() override
    {
        FalseColor::SetUp();
        unit.refuses_from = 1;
    }
    int ticks_to_the_next_try(uint32_t show = ON_REAR)
    {
        const uint32_t before = cine_false_color.refused;
        int many = 0;
        for (; cine_false_color.refused == before && many < 20 * SECOND; many++)
            ticks(1, show);
        return many;
    }
};

TEST_F(Refused, TriesGetPausesFromTheFifthOn)
{
    ticks_to_the_next_try();

    const std::vector<int> pauses = {ticks_to_the_next_try(), ticks_to_the_next_try(), ticks_to_the_next_try(), ticks_to_the_next_try(),
        ticks_to_the_next_try(), ticks_to_the_next_try(), ticks_to_the_next_try(), ticks_to_the_next_try()};

    EXPECT_THAT(pauses, ElementsAre(1, 1, 1, 1, 2 * SECOND, 5 * SECOND, 10 * SECOND, 10 * SECOND));
    ticks(1);
    EXPECT_EQ(why(), uint32_t{CINE_NO_LAYER});
}

TEST_F(Refused, NewChoiceIsTriedAtOnce)
{
    ticks(10 * SECOND);

    EXPECT_EQ(ticks_to_the_next_try(ON_BOTH), 1);
}

TEST_F(Refused, ColorsComeWhenCanonTakesThem)
{
    ticks(8 * SECOND);
    unit.refuses_from = 0;

    ticks(10 * SECOND + 1);

    EXPECT_TRUE(is_shown());
    EXPECT_EQ(cine_false_color.refused, 0u);
}

// ---- Canon's highlight alert has range 0 ----

class HighlightAlert : public Shown {
protected:
    void SetUp() override
    {
        Shown::SetUp();
        words[CINE_HIGHLIGHT_ALERT] = 1;
        canon_switches_range_0(true);
        canon_switches_the_unit(1);
    }
};

TEST_F(HighlightAlert, KeepsItsRange)
{
    ticks(20);

    EXPECT_EQ(unit.ranges_on(REAR), 1);
    EXPECT_TRUE(unit.ranges[REAR][CINE_PURPLE].on);
    EXPECT_EQ(why(), uint32_t{CINE_COVERED});
}

// The word alone, without a sign of life for three seconds, is old.
TEST_F(HighlightAlert, IsNotBelievedForEver)
{
    ticks(3 * SECOND + 20);

    EXPECT_TRUE(is_shown());
    EXPECT_EQ(unit.ranges_on(REAR), 6);
}
