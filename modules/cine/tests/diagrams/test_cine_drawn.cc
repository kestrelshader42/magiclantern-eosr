// The two diagrams that the processor draws over the live picture: the histogram out of Canon's own count, and the CIE diagram. A piece in
// each tick; only a whole map goes on the display, and what is in the way takes the diagram off until it is over.
// How to run it: README.md
// FROM: cine_drawn.c cine_cie.c cine_scale.c cine_trace.c cine_waveform.c cine_waveform_driver.c cine_waveform_layer_driver.c
// FROM: cine_waveform_open_driver.c cine_waveform_plan.c cine_waveform_program.c cine_crc.c
#include <algorithm>

#include "case_name.h"
#include "fake_live_points.h"
#include "fake_map.h"

extern "C" {
const struct cine_canon cine_canon = canon_with_the_unit_and_live_points();
}

using testing::_;
using testing::AnyNumber;
using testing::Each;
using testing::InSequence;
using testing::NiceMock;
using testing::Values;
using testing::WithParamInterface;

constexpr uint32_t LINE = CINE_CHOICE_MAKE(CINE_LINE, 0, 0, 0);
constexpr uint32_t HISTOGRAM = CINE_CHOICE_MAKE(CINE_HISTOGRAM, 0, 0, 0);
constexpr uint32_t CIE = CINE_CHOICE_MAKE(CINE_CIE, 0, 0, 0);
constexpr uint32_t REAR = 0, FINDER = 1;
constexpr int SECOND = 50;  // ticks

constexpr uint32_t COUNT = 0x00680000;     // Canon's record of its count
constexpr uint32_t TABLES = 0x41698820;    // three sets of four tables: brightness, red, green, blue
constexpr uint32_t SETTINGS = 0x00690000;
constexpr uint32_t DISPLAYS = 0x006A0000;
constexpr uint32_t COLORS = DISPLAYS + CINE_RECORD_LIVE;  // matrix, range, -, curve of the live picture
constexpr uint32_t POINTS = 640 * 360;

static uint32_t table_at(uint32_t set, uint32_t color) { return TABLES + set * 0x1000 + color * 0x400; }

// ---- the height of a column ----

struct Bar {
    const char *name;
    uint32_t count;
    uint32_t points;
    uint32_t factor;
    uint32_t height;
};

class BarOfTheHistogram : public testing::TestWithParam<Bar> {};

constexpr uint32_t BRIGHTNESS = 4000, COLOR = 1700, MOST_POINTS = (1u << 22) - 1;

INSTANTIATE_TEST_SUITE_P(Of, BarOfTheHistogram, Values(
    Bar{"Nothing", 0, POINTS, BRIGHTNESS, 0}, Bar{"Brightness", 1000, POINTS, BRIGHTNESS, 17}, Bar{"Color", 1000, POINTS, COLOR, 7},
    Bar{"JustBelowTheTop", 7372, POINTS, BRIGHTNESS, 127}, Bar{"TheTop", 7373, POINTS, BRIGHTNESS, 128}, Bar{"MoreThanTheTop", 20000, POINTS, BRIGHTNESS, 128},
    Bar{"AllPoints", POINTS, POINTS, COLOR, 128}, Bar{"TheMostPoints", 100000, MOST_POINTS, BRIGHTNESS, 95}), CaseName{});

TEST_P(BarOfTheHistogram, HasItsHeight)
{
    EXPECT_EQ(cine_drawn_bar_height(GetParam().count, GetParam().points, GetParam().factor), GetParam().height);
}

// ---- the camera, and our task every 20 ms ----

class Drawn : public testing::Test {
protected:
    NiceMock<WaveformUnit> unit;
    bool canon_counts = true;  // a new set of tables with each picture

    void SetUp() override
    {
        canon_prepares_a_live_view();
        cine_opening.wanted = 1;
        set_byte(CINE_REAR_READS, 1);
        set_byte(CINE_FINDER_READS, 1);
        words[CINE_CANON_SETTINGS] = SETTINGS;
        words[CINE_DISPLAY_RECORD] = DISPLAYS;
        words[COLORS + 4] = 3;  // all codes
        words[CINE_HISTOGRAM_COUNT] = COUNT;
        for (uint32_t set = 0; set < 3; set++)
            fill_tables(set);
        canon_counts_into(0);
    }

    void ticks(int many, uint32_t show, uint32_t choice)
    {
        while (many--) {
            if (++tick % 2) {
                unit.picture();
                if (canon_counts)
                    canon_counts_into(tick / 2 % 3);
            }
            cine_drawn_tick(show, choice);
            cine_waveform_tick(show, choice);
        }
    }
    void wanted(uint32_t choice, int many = 20) { ticks(many, 1, choice); }
    // Until so many lines of the map, or of the picture for the CIE diagram, are done.
    void wanted_until_line(uint32_t line, uint32_t choice)
    {
        for (int i = 0; i < 20 && cine_drawn.at != line; i++)
            wanted(choice, 1);
        ASSERT_EQ(cine_drawn.at, line);
    }

    // The numbers of a set change, and Canon has no other set.
    static void count_anew(uint32_t color)
    {
        for (uint32_t set = 0; set < 3; set++)
            words[table_at(set, color) + 4 * 7]++;
    }
    static void canon_counts_into(uint32_t set)
    {
        words[COUNT + 4] = POINTS;
        for (uint32_t color = 0; color < 4; color++)
            words[COUNT + 8 + 4 * color] = table_at(set, color);
    }

    FakeMap seen(uint32_t cells_in_a_line = 512) { return FakeMap::copy_of(unit.memory(unit.on_display), cells_in_a_line); }

private:
    int tick = 0;

    // Brightness rises from level to level; one level of red, green nearly everywhere, no blue.
    static void fill_tables(uint32_t set)
    {
        for (uint32_t level = 0; level < 256; level++) {
            words[table_at(set, 0) + 4 * level] = 10 * level;
            words[table_at(set, 2) + 4 * level] = 100000;
        }
        words[table_at(set, 1) + 4 * 200] = 1000;
    }
};

// So many cells of light in a column, from the lowest line on. The lines above are dark.
static uint32_t height_at(const FakeMap &map, uint32_t x)
{
    uint32_t height = 0;
    while (height < 128 && map.count(x, 127 - height))
        ++height;
    return height;
}

// ---- histogram ----

class Histogram : public Drawn {
protected:
    void SetUp() override
    {
        Drawn::SetUp();
        wanted(HISTOGRAM);
    }
};

TEST_F(Drawn, HistogramWaitsUntilTheUnitIsQuiet)
{
    wanted(HISTOGRAM, 8);
    EXPECT_EQ(unit.on_display, 0u);

    wanted(HISTOGRAM, 10);

    EXPECT_NE(unit.on_display, 0u);
    EXPECT_EQ(cine_drawn.why, uint32_t{CINE_FINE});
}

TEST_F(Drawn, HistogramNeedsNoUnit)
{
    EXPECT_CALL(unit, area(_)).Times(0);
    EXPECT_CALL(unit, start(_)).Times(0);

    wanted(HISTOGRAM);
}

TEST_F(Drawn, LayerIsPreparedOnceBeforeTheFirstMap)
{
    {
        InSequence order;
        EXPECT_CALL(unit, colour(_));
        EXPECT_CALL(unit, opacity(REAR, 153));
        EXPECT_CALL(unit, show(_)).Times(testing::AtLeast(2));
    }

    wanted(HISTOGRAM, 30);
}

// Two columns for each level.
TEST_F(Histogram, ColumnIsAsHighAsCanonsNumber)
{
    const FakeMap map = seen();

    EXPECT_EQ(height_at(map, 0), 0u);
    EXPECT_EQ(height_at(map, 200), 17u);
    EXPECT_EQ(height_at(map, 201), 17u);
    EXPECT_EQ(height_at(map, 511), 44u);
}

TEST_F(Histogram, NothingStandsOverAColumn) { EXPECT_EQ(seen().row(127 - 44, 0, 512, 254), std::string(512, '.')); }

TEST_F(Histogram, EachQuarterHasItsNumberForTheColor)
{
    EXPECT_EQ(seen().quarter(0, 5), 0u);
    EXPECT_EQ(seen().quarter(511, 5), 3u);
}

class HistogramRgb : public Drawn {
protected:
    void SetUp() override
    {
        Drawn::SetUp();
        words[SETTINGS + CINE_CANON_SETTINGS_HISTOGRAM] = 1;
        wanted(HISTOGRAM);
    }
};

TEST_F(HistogramRgb, HasThreeQuartersOfTheWidth) { EXPECT_EQ(cine_drawn.plan.layer[CINE_LAYER_COLUMNS], 384u); }

// Two levels for each column, and the larger one counts.
TEST_F(HistogramRgb, ColorsStandSideBySide)
{
    const FakeMap map = seen();

    EXPECT_EQ(height_at(map, 99), 0u);
    EXPECT_EQ(height_at(map, 100), 7u);
    EXPECT_EQ(height_at(map, 130), 128u);
    EXPECT_EQ(height_at(map, 300), 0u);
    EXPECT_EQ(height_at(map, 500), 0u);
}

TEST_F(HistogramRgb, BecomesBrightnessWithCanonsSetting)
{
    words[SETTINGS + CINE_CANON_SETTINGS_HISTOGRAM] = 0;

    wanted(HISTOGRAM);

    EXPECT_EQ(cine_drawn.plan.layer[CINE_LAYER_COLUMNS], 512u);
    EXPECT_NE(unit.on_display, 0u);
}

TEST_F(HistogramRgb, IsBrightnessWhenTheSettingCannotBeRead)
{
    words[CINE_CANON_SETTINGS] = 0xE0000000;

    wanted(HISTOGRAM);

    EXPECT_EQ(cine_drawn.plan.layer[CINE_LAYER_COLUMNS], 512u);
}

// The display reads it at this moment.
TEST_F(Histogram, MapOnTheDisplayIsNotWritten)
{
    const uint32_t before = unit.on_display;
    unit.memory(before).assign(unit.memory(before).size(), 0x24924924);

    wanted(HISTOGRAM, 5);

    EXPECT_NE(unit.on_display, before);
    EXPECT_THAT(unit.memory(before), Each(0x24924924u));
}

// ---- Canon's count ----

// A diagram that stands still would lie.
TEST_F(Histogram, GoesHalfASecondAfterTheLastCount)
{
    canon_counts = false;

    wanted(HISTOGRAM, 15);
    EXPECT_NE(unit.on_display, 0u);
    wanted(HISTOGRAM, 40);

    EXPECT_EQ(unit.on_display, 0u);
    EXPECT_EQ(cine_drawn.why, uint32_t{CINE_NO_COUNT});
}

TEST_F(Histogram, ComesBackWithTheNextCount)
{
    canon_counts = false;
    wanted(HISTOGRAM, 55);

    count_anew(0);
    wanted(HISTOGRAM, 8);

    EXPECT_NE(unit.on_display, 0u);
}

TEST_F(Histogram, NewNumbersInTheSameTableAreANewCount)
{
    canon_counts = false;

    for (int i = 0; i < 2 * SECOND; i++) {
        count_anew(2);
        wanted(HISTOGRAM, 1);
    }

    EXPECT_NE(unit.on_display, 0u);
}

struct Wrong {
    const char *name;
    uint32_t address;
    uint32_t value;
};

class WrongWordOfTheCount : public Histogram, public WithParamInterface<Wrong> {
protected:
    void SetUp() override
    {
        Histogram::SetUp();
        canon_counts = false;
        words[GetParam().address] = GetParam().value;
    }
};

INSTANTIATE_TEST_SUITE_P(Is, WrongWordOfTheCount, Values(
    Wrong{"NoRecord", CINE_HISTOGRAM_COUNT, 0}, Wrong{"RecordBetweenWords", CINE_HISTOGRAM_COUNT, 2}, Wrong{"RecordInTheRom", CINE_HISTOGRAM_COUNT, 0xE0000000},
    Wrong{"RecordAtTheEndOfTheMemory", CINE_HISTOGRAM_COUNT, 0x7FFFFFFC}, Wrong{"TableThatIsNone", COUNT + 8, 0}, Wrong{"TableAtAnotherPlace", COUNT + 12, TABLES + 0x404},
    Wrong{"TooFewPoints", COUNT + 4, 1023}, Wrong{"TooManyPoints", COUNT + 4, 1u << 22}), CaseName{});

// Canon may be writing it just now.
TEST_P(WrongWordOfTheCount, IsLeftAloneForAMoment)
{
    wanted(HISTOGRAM, 2);

    EXPECT_NE(unit.on_display, 0u);
}

TEST_P(WrongWordOfTheCount, TakesTheHistogramOffAfterThat)
{
    wanted(HISTOGRAM, 4);

    EXPECT_EQ(unit.on_display, 0u);
    EXPECT_EQ(cine_drawn.why, uint32_t{CINE_NO_COUNT});
}

TEST_P(WrongWordOfTheCount, EndsByItself)
{
    wanted(HISTOGRAM, 6 * SECOND);
    words[CINE_HISTOGRAM_COUNT] = COUNT;
    canon_counts = true;

    wanted(HISTOGRAM, 12);

    EXPECT_NE(unit.on_display, 0u);
}

TEST_F(Histogram, SetThatCanonLeavesWhileItIsReadIsNotDrawn)
{
    wanted_until_line(0, HISTOGRAM);  // the next tick reads a set
    canon_counts = false;
    after_read = [](uint32_t address) {
        if (address >= TABLES)
            canon_counts_into(address < table_at(1, 0) ? 1 : 0);  // the other one
    };

    wanted(HISTOGRAM, 1);

    EXPECT_EQ(cine_drawn.at, 0u);
    EXPECT_NE(unit.on_display, 0u);
}

// ---- the displays ----

TEST_F(Histogram, GoesWhenTheDisplayHasNoRightToRead)
{
    set_byte(CINE_REAR_READS, 0);

    wanted(HISTOGRAM, 1);

    EXPECT_EQ(unit.on_display, 0u);
    EXPECT_EQ(cine_drawn.why, uint32_t{CINE_NO_READ});
}

TEST_F(Drawn, ViewfinderHasARightOfItsOwn)
{
    set_byte(CINE_REAR_READS, 0);
    words[CINE_DISPLAY] = FINDER;

    wanted(HISTOGRAM);

    EXPECT_NE(unit.on_display, 0u);
    EXPECT_EQ(cine_drawn.plan.layer[CINE_LAYER_DISPLAY], FINDER);
}

struct Choice {
    const char *name;
    uint32_t display;
    uint32_t choice;
    bool shown;
};

class OneDisplayAlone : public Drawn, public WithParamInterface<Choice> {};

INSTANTIATE_TEST_SUITE_P(On, OneDisplayAlone, Values(
    Choice{"RearWithoutFinder", REAR, HISTOGRAM | CINE_NOT_FINDER, true}, Choice{"RearWithoutRear", REAR, HISTOGRAM | CINE_NOT_REAR, false},
    Choice{"FinderWithoutFinder", FINDER, HISTOGRAM | CINE_NOT_FINDER, false}, Choice{"FinderWithoutRear", FINDER, HISTOGRAM | CINE_NOT_REAR, true}),
    CaseName{});

TEST_P(OneDisplayAlone, HasTheHistogram)
{
    words[CINE_DISPLAY] = GetParam().display;

    wanted(GetParam().choice);

    EXPECT_EQ(unit.on_display != 0, GetParam().shown);
}

TEST_F(Histogram, OffTakesItAwayAtOnce)
{
    ticks(1, 0, HISTOGRAM);

    EXPECT_EQ(unit.on_display, 0u);
}

// A new map can take a second.
TEST_F(Histogram, MovedByAFingerItGoesAlongAtOnce)
{
    cine_position[CINE_MOVES_WAVEFORM] = cine_plan_position_near(&cine_drawn.plan, 400, 300);
    uint32_t to[2];
    cine_plan_corner(&cine_drawn.plan, to);

    wanted(HISTOGRAM, 1);

    EXPECT_EQ(cine_drawn.plan.layer[CINE_LAYER_X], to[0]);
    EXPECT_EQ(cine_drawn.plan.layer[CINE_LAYER_Y], to[1]);
}

TEST_F(Drawn, RefusedLayerIsAskedForAgainAfterFiveSeconds)
{
    unit.refuses_colour = true;
    wanted(HISTOGRAM, 30);
    EXPECT_EQ(cine_drawn.why, uint32_t{CINE_NO_LAYER});
    unit.refuses_colour = false;

    wanted(HISTOGRAM, 4 * SECOND);
    EXPECT_EQ(unit.on_display, 0u);
    wanted(HISTOGRAM, SECOND + 10);

    EXPECT_NE(unit.on_display, 0u);
}

TEST_F(Histogram, MapThatTheDisplayRefusesTakesTheHistogramOff)
{
    unit.refuses_show = true;

    wanted(HISTOGRAM, 5);

    EXPECT_EQ(unit.on_display, 0u);
    EXPECT_EQ(cine_drawn.shown, 0u);
}

TEST_F(Histogram, OtherDiagramDoesNotWaitForTheFiveSeconds)
{
    unit.refuses_show = true;
    wanted(HISTOGRAM, 5);
    unit.refuses_show = false;

    wanted(CIE);

    EXPECT_NE(unit.on_display, 0u);
}

// Between the last piece of a map and the display.
struct Moment {
    const char *name;
    void (*happens)(uint32_t address_read);
};

class LastMoment : public Drawn, public WithParamInterface<Moment> {};

INSTANTIATE_TEST_SUITE_P(With, LastMoment, Values(
    Moment{"OtherDisplay", [](uint32_t address) { if (address == CINE_DISPLAY) words[CINE_DISPLAY] = FINDER; }},
    Moment{"NoRightToRead", [](uint32_t address) { if (address == (CINE_REAR_READS & ~3u)) set_byte(CINE_REAR_READS, 0); }},
    Moment{"LiveViewClosed", [](uint32_t) { live.live_view_open = false; }}), CaseName{});

TEST_P(LastMoment, ShowsNoMap)
{
    wanted_until_line(96, HISTOGRAM);  // of 128 lines, 32 in each tick
    after_read = GetParam().happens;

    wanted(HISTOGRAM, 1);

    EXPECT_EQ(unit.maps_shown, 0);
}

// ---- from the unit's diagram and back ----

class AfterTheUnit : public Drawn {
protected:
    void SetUp() override
    {
        Drawn::SetUp();
        unit.live_view_opens();
        wanted(LINE, 60);
        ASSERT_NE(unit.next_map, 0u);
    }
};

TEST_F(AfterTheUnit, HistogramStopsTheUnitFirst)
{
    wanted(HISTOGRAM, 2);

    EXPECT_EQ(unit.next_map, 0u);
    EXPECT_EQ(unit.on_display, 0u);
}

TEST_F(AfterTheUnit, HistogramComesAMomentLater)
{
    wanted(HISTOGRAM, 30);

    EXPECT_NE(unit.on_display, 0u);
    EXPECT_EQ(cine_waveform_state.state, uint32_t{CINE_READY});
}

TEST_F(AfterTheUnit, WaveformComesBack)
{
    wanted(HISTOGRAM, 30);

    wanted(LINE, 60);

    EXPECT_EQ(cine_drawn.shown, 0u);
    EXPECT_EQ(cine_waveform_state.shown, 1u);
}

TEST_F(AfterTheUnit, HistogramComesAlsoWhenTheLiveViewCloses)
{
    unit.live_view_closes();

    wanted(HISTOGRAM, 30);

    EXPECT_NE(unit.on_display, 0u);
}

TEST_F(Histogram, LongestTickIsNoted)
{
    cine_drawn.longest = 0;

    wanted(HISTOGRAM);

    EXPECT_GT(cine_drawn.longest, 0u);
}

// ---- CIE diagram ----

class Cie : public Drawn {
protected:
    void SetUp() override
    {
        Drawn::SetUp();
        std::fill(live.points.begin(), live.points.end(), TWO_RED_POINTS);
        wanted(CIE);
    }
};

TEST_F(Cie, ColorOfThePictureIsBrightAtItsPlace)
{
    const FakeMap map = seen(256);

    EXPECT_EQ(map.cells_with(254), 1u);
    EXPECT_EQ(map.count(187, 155), 254u);  // x = 0.64, y = 0.33
}

TEST_F(Cie, OutlinesHaveTheirColors)
{
    const FakeMap map = seen(256);

    EXPECT_GT(map.cells_with(CINE_SECOND), 600u);
    EXPECT_GT(map.cells_with(64), 400u);
}

TEST_F(Cie, HasAxesWithTheScale)
{
    wanted(CIE | CINE_SCALE, 30);

    EXPECT_EQ(seen(256).row(CINE_CIE_Y0, 100, 16, CINE_BESIDE_SPOT), "################");
}

TEST_F(Cie, MemoryForTheCountsGoesBackWithAnotherDiagram)
{
    ASSERT_TRUE(live.memory_is_ours);

    wanted(HISTOGRAM);

    EXPECT_FALSE(live.memory_is_ours);
}

TEST_F(Cie, StaysForAMomentWithoutAPicture)
{
    live.there = false;

    wanted(CIE, 3);

    EXPECT_NE(unit.on_display, 0u);
}

TEST_F(Cie, GoesHalfASecondAfterTheLastPicture)
{
    live.there = false;

    wanted(CIE, 43);

    EXPECT_EQ(unit.on_display, 0u);
    EXPECT_EQ(cine_drawn.why, uint32_t{CINE_NO_PICTURE});
}

TEST_F(Cie, ComesBackWithThePicture)
{
    live.there = false;
    wanted(CIE, 43);
    live.there = true;

    wanted(CIE, 12);

    EXPECT_NE(unit.on_display, 0u);
}

TEST_F(Cie, GoesWithoutMemoryForItsCounts)
{
    live.memory_is_free = false;

    wanted(CIE, 1);

    EXPECT_EQ(unit.on_display, 0u);
    EXPECT_EQ(cine_drawn.why, uint32_t{CINE_NO_MEMORY});
}

TEST_F(Cie, ComesBackWithMemoryForItsCounts)
{
    live.memory_is_free = false;
    wanted(CIE, 6 * SECOND);
    live.memory_is_free = true;

    wanted(CIE, 6 * SECOND);

    EXPECT_NE(unit.on_display, 0u);
}

TEST_F(Cie, GoesWithColorsThatItDoesNotKnow)
{
    words[COLORS + 12] = CINE_CURVE_HLG;

    wanted(CIE, 1);

    EXPECT_EQ(unit.on_display, 0u);
    EXPECT_EQ(cine_drawn.why, uint32_t{CINE_OTHER_COLORS});
}

TEST_F(Cie, ComesBackWithColorsThatItKnows)
{
    words[COLORS + 12] = CINE_CURVE_HLG;
    wanted(CIE, 6 * SECOND);
    words[COLORS + 12] = 0;

    wanted(CIE);

    EXPECT_NE(unit.on_display, 0u);
}

// In the middle of a count: 180 lines of the picture, 45 in each tick.
class CountOfAPicture : public Cie {
protected:
    void SetUp() override
    {
        Cie::SetUp();
        wanted_until_line(90, CIE);
    }
};

TEST_F(CountOfAPicture, GoesOnWithTheNextLines)
{
    wanted(CIE, 1);

    EXPECT_EQ(cine_drawn.at, 135u);
}

TEST_F(CountOfAPicture, BeginsAnewWithOtherColors)
{
    words[COLORS] = 2;  // BT.2020

    wanted(CIE, 1);

    EXPECT_EQ(cine_drawn.at, 45u);
}

TEST_F(CountOfAPicture, BeginsAnewWithAnotherSize)
{
    live.width = 320;

    wanted(CIE, 1);

    EXPECT_EQ(cine_drawn.at, 45u);
}

TEST_F(CountOfAPicture, WaitsWhileThereIsNoPicture)
{
    live.there = false;

    wanted(CIE, 10);

    EXPECT_EQ(cine_drawn.at, 90u);
    EXPECT_NE(unit.on_display, 0u);
}

TEST_F(Cie, LargeOneHasTwiceTheSize)
{
    wanted(CINE_CHOICE_MAKE(CINE_CIE, CINE_SIZE_TWICE, 0, 1));

    EXPECT_NE(unit.on_display, 0u);
    EXPECT_EQ(cine_drawn.plan.layer[CINE_LAYER_LARGER], uint32_t{CINE_TWICE_HIGH | CINE_TWICE_WIDE});
}
