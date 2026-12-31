// The scale in the diagrams: lines with their numbers, the levels of the zebra and of clipping in a waveform, the cross and the boxes of a
// vectorscope, and the axes of the CIE diagram. All of it goes below the trace.
// How to run it: README.md
// FROM: cine_scale.c cine_waveform_plan.c cine_waveform_open_driver.c cine_waveform_program.c cine_crc.c
#include "case_name.h"
#include "fake_live_view.h"
#include "fake_map.h"

extern "C" {
const struct cine_canon cine_canon = canon_that_reads();
}

using testing::ElementsAre;
using testing::ElementsAreArray;
using testing::IsEmpty;
using testing::Values;

constexpr uint32_t LINE = CINE_CHOICE_MAKE(CINE_LINE, CINE_SIZE_NORMAL, 0, 0);
constexpr uint32_t YPBPR = CINE_CHOICE_MAKE(CINE_YPBPR, CINE_SIZE_NORMAL, 0, 0);
constexpr uint32_t VECTOR = CINE_CHOICE_MAKE(CINE_VECTOR, CINE_SIZE_NORMAL, 0, 0);
constexpr uint32_t REAR = 0, FINDER = 1;
constexpr uint32_t FREE = 400;  // the eight columns from here on have no number and no name, and each line has a dash there

typedef std::vector<uint32_t> Lines;

static struct cine_plan plan_of(uint32_t choice, uint32_t display = REAR)
{
    struct cine_plan plan = {};
    EXPECT_EQ(cine_plan_make(choice, WIDTH, HEIGHT, display, &plan), 1u);
    return plan;
}

// A normal movie: all codes, no curve that the scale would have to know.
static struct cine_picture movie(uint32_t curve = 0)
{
    struct cine_picture picture = {};
    picture.known = 1;
    picture.range = 3;
    picture.curve = curve;
    picture.highest = 0xFFFF;
    return picture;
}

static FakeMap drawn(uint32_t choice, const struct cine_picture &picture = movie(), uint32_t trace = 0)
{
    const struct cine_plan plan = plan_of(choice);
    FakeMap map(plan.layer[4], trace);
    cine_scopes_lines_draw(&plan, choice, &picture, map.words());
    return map;
}

// ---- waveform: percent ----

TEST(Percent, HasALineAtEachQuarter)
{
    const FakeMap map = drawn(LINE | CINE_SCALE);

    EXPECT_THAT(map.lines_drawn(FREE, 8), ElementsAre(0, 32, 64, 96, 127));
}

TEST(Percent, LinesAreDashedBetweenTheEnds)
{
    const FakeMap map = drawn(LINE | CINE_SCALE);

    EXPECT_EQ(map.row(0, FREE, 16), "################");
    EXPECT_EQ(map.row(64, FREE, 16), "####....####....");
    EXPECT_EQ(map.row(127, FREE, 16), "################");
}

TEST(Percent, NumberStandsInFrontOfItsLine)
{
    const FakeMap map = drawn(LINE | CINE_SCALE);

    EXPECT_THAT(map.letter(2, 57, 4, 2), ElementsAre("#####", "#....", "####.", "....#", "....#", "#...#", ".###."));
    EXPECT_THAT(map.letter(26, 57, 4, 2), ElementsAre(".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."));
}

TEST(Percent, LowestNumberIsWholeInTheMap)
{
    const FakeMap map = drawn(LINE | CINE_SCALE);

    EXPECT_THAT(map.letter(2, 114, 4, 2), ElementsAre(".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."));
}

struct Window {
    const char *name;
    uint32_t gain;
    uint32_t y;
    Lines lines;
};

class PartOfTheLevels : public testing::TestWithParam<Window> {};

// With gain a line at every 10 or 5 percent, as many as this part of the levels has.
INSTANTIATE_TEST_SUITE_P(With, PartOfTheLevels, Values(
    Window{"Gain2xAt0", 1, 0, {0, 25, 51, 76, 102}},
    Window{"Gain2xAt15", 1, 1, {12, 38, 63, 89, 114}},
    Window{"Gain2xAt30", 1, 2, {25, 51, 76, 102}},
    Window{"Gain2xAt45", 1, 3, {12, 38, 63, 89, 114}},
    Window{"Gain2xAt50", 1, 4, {25, 51, 76, 102}},
    Window{"Gain4xAt0", 2, 0, {0, 25, 51, 76, 102}},
    Window{"Gain4xAt15", 2, 1, {23, 49, 75, 100, 126}},
    Window{"Gain4xAt30", 2, 2, {24, 49, 75, 100, 126}},
    Window{"Gain4xAt45", 2, 3, {24, 50, 75, 101, 126}},
    Window{"Gain4xAt50", 2, 4, {24, 50, 76, 101}},
    Window{"Gain4xAt60", 2, 5, {24, 50, 75, 101}},
    Window{"Gain4xAt75", 2, 6, {25, 50, 76, 101}}), CaseName{});

TEST_P(PartOfTheLevels, HasTheLinesThatAreInIt)
{
    const FakeMap map = drawn(CINE_CHOICE_MAKE(CINE_LINE, CINE_SIZE_NORMAL, GetParam().gain, 0) | CINE_Y(GetParam().y) | CINE_SCALE);

    EXPECT_THAT(map.lines_drawn(FREE, 8), ElementsAreArray(GetParam().lines));
}

// Black is the code 64 there, and 100 percent the code 940.
class CanonLog : public testing::TestWithParam<uint32_t> {};

INSTANTIATE_TEST_SUITE_P(Curve, CanonLog, Values(CINE_CURVE_LOG, CINE_CURVE_LOG_3));

TEST_P(CanonLog, HasItsOwnBlackAndWhite)
{
    const FakeMap map = drawn(LINE | CINE_SCALE, movie(GetParam()));

    EXPECT_THAT(map.lines_drawn(FREE, 8), ElementsAre(10, 37, 65, 92, 119));
}

// Pb and Pr are no brightness: only one line where there is no color.
TEST(YPbPr, HasPercentOnlyInItsFirstThird)
{
    const FakeMap map = drawn(YPBPR | CINE_SCALE);

    EXPECT_THAT(map.lines_drawn(104, 24), ElementsAre(0, 32, 64, 96, 127));
    EXPECT_THAT(map.lines_drawn(136, 200), ElementsAre(63));
}

// ---- the size of a number ----

struct Size {
    const char *name;
    uint32_t larger;  // for the display
    uint32_t wide;    // cells for a point of a letter
    uint32_t tall;
};

class SizeOfTheDiagram : public testing::TestWithParam<Size> {};

INSTANTIATE_TEST_SUITE_P(Of, SizeOfTheDiagram, Values(
    Size{"HalfAsWide", CINE_HALF_AS_WIDE, 4, 2}, Size{"TwiceAsHigh", CINE_TWICE_HIGH, 2, 1}, Size{"FourTimesAsHigh", CINE_FOUR_HIGH, 4, 1},
    Size{"TwiceAsWideAndFourTimesAsHigh", CINE_TWICE_WIDE | CINE_FOUR_HIGH, 2, 1}), CaseName{});

TEST_P(SizeOfTheDiagram, KeepsTheNumbersReadable)
{
    struct cine_plan plan = plan_of(LINE);
    plan.layer[CINE_LAYER_LARGER] = GetParam().larger;
    FakeMap map(512);

    const struct cine_picture picture = movie();
    cine_scopes_lines_draw(&plan, LINE | CINE_SCALE, &picture, map.words());

    EXPECT_THAT(map.letter(2, 0, GetParam().wide, GetParam().tall), ElementsAre("..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."));
}

// ---- waveform: light ----

struct Light {
    const char *name;
    uint32_t curve;
    uint32_t gain;
    uint32_t y;
    Lines lines;
};

class LightOfAMovie : public testing::TestWithParam<Light> {};

INSTANTIATE_TEST_SUITE_P(In, LightOfAMovie, Values(
    Light{"Pq", CINE_CURVE_PQ, 0, 0, {0, 31, 53, 62, 89, 127}},          // 10000, 1000, 203, 100, 10 and 0 cd/m2
    Light{"PqWithGain2x", CINE_CURVE_PQ, 1, 0, {27, 51, 73}},            // 30, 10 and 3
    Light{"PqWithGain4xAt50", CINE_CURVE_PQ, 2, 4, {36, 85, 122}},       // 500, 203 and 100
    Light{"Hlg", CINE_CURVE_HLG, 0, 0, {0, 23, 32, 47, 76, 127}},        // 1000, 300, 203, 100, 30 and 0
    Light{"HlgWithGain2xAt50", CINE_CURVE_HLG, 1, 4, {27, 47, 63, 94}},  // 500, 300, 203 and 100
    Light{"AMovieWithoutLight", 0, 0, 0, {0, 32, 64, 96, 127}}), CaseName{});

TEST_P(LightOfAMovie, HasItsLines)
{
    const uint32_t choice = CINE_CHOICE_MAKE(CINE_LINE, CINE_SIZE_NORMAL, GetParam().gain, 0) | CINE_Y(GetParam().y);

    const FakeMap map = drawn(choice | CINE_SCALE | CINE_LIGHT, movie(GetParam().curve));

    EXPECT_THAT(map.lines_drawn(FREE, 8), ElementsAreArray(GetParam().lines));
}

TEST(Light, IsPercentUnlessTheUserWantsLight)
{
    const FakeMap map = drawn(LINE | CINE_SCALE, movie(CINE_CURVE_PQ));

    EXPECT_THAT(map.lines_drawn(FREE, 8), ElementsAre(0, 32, 64, 96, 127));
}

// There is no room for its number beside the one of 100 or 300 cd/m2.
TEST(Light, ReferenceWhiteHasALineWithoutANumber)
{
    const FakeMap map = drawn(LINE | CINE_SCALE | CINE_LIGHT, movie(CINE_CURVE_PQ));

    EXPECT_EQ(map.row(53, 0, 24), "..##....####....####....");
}

// ---- waveform: zebra and clipping ----

constexpr uint32_t ZEBRA_1 = 0, ZEBRA_2 = 1, BOTH = 2;

// Canon's settings hold numbers of rows in its menu: 13 is 70 percent for level 1, 19 is 95 percent for level 2.
static struct cine_picture movie_with_zebra(uint32_t pattern, uint32_t level_1 = 13, uint32_t level_2 = 19)
{
    struct cine_picture picture = movie();
    picture.zebra_known = 1;
    picture.zebra[1] = pattern;
    picture.zebra[2] = level_1;
    picture.zebra[3] = level_2;
    return picture;
}

struct Zebra {
    const char *name;
    uint32_t pattern;
    Lines lines;
};

class PatternOfTheZebra : public testing::TestWithParam<Zebra> {};

INSTANTIATE_TEST_SUITE_P(Is, PatternOfTheZebra, Values(
    Zebra{"Zebra1", ZEBRA_1, {38}}, Zebra{"Zebra2", ZEBRA_2, {6}}, Zebra{"Both", BOTH, {6, 38}}, Zebra{"None", 3, {}}), CaseName{});

TEST_P(PatternOfTheZebra, HasItsLines)
{
    const FakeMap map = drawn(LINE | CINE_ZEBRA, movie_with_zebra(GetParam().pattern));

    EXPECT_THAT(map.lines_drawn(FREE, 8), ElementsAreArray(GetParam().lines));
}

TEST(Zebra, LineHasLongDashesAndEndsBeforeItsName)
{
    const FakeMap map = drawn(LINE | CINE_ZEBRA, movie_with_zebra(ZEBRA_1));

    EXPECT_EQ(map.row(38, 0, 32), "############....############....");
    EXPECT_EQ(map.row(38, 448, 16), "############....");
}

TEST(Zebra, NameStandsAtTheRightEnd)
{
    const FakeMap map = drawn(LINE | CINE_ZEBRA, movie_with_zebra(ZEBRA_1));

    EXPECT_THAT(map.letter(464, 31, 4, 2), ElementsAre("#####", "....#", "...#.", "..#..", ".#...", "#....", "#####"));
    EXPECT_THAT(map.letter(488, 31, 4, 2), ElementsAre("..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."));
}

// 70 and 75 percent: one name would cover the other.
TEST(Zebra, NamesOfCloseLevelsStandSideBySide)
{
    const FakeMap map = drawn(LINE | CINE_ZEBRA, movie_with_zebra(BOTH, 13, 15));

    EXPECT_THAT(map.letter(464, 31, 4, 2), ElementsAre("#####", "....#", "...#.", "..#..", ".#...", "#....", "#####"));
    EXPECT_THAT(map.letter(416, 25, 4, 2), ElementsAre("#####", "....#", "...#.", "..#..", ".#...", "#....", "#####"));
    EXPECT_THAT(map.letter(440, 25, 4, 2), ElementsAre(".###.", "#...#", "....#", "..##.", ".#...", "#....", "#####"));
}

TEST(Zebra, LineBeginsBehindANumberOfTheScale)
{
    const FakeMap map = drawn(LINE | CINE_SCALE | CINE_ZEBRA, movie_with_zebra(ZEBRA_1));

    EXPECT_EQ(map.row(38, 46, 18), "....##########....");
}

// 64 to 940 instead of all codes: 70 percent is 677 there.
TEST(Zebra, LevelFollowsTheRangeOfTheMovie)
{
    struct cine_picture picture = movie_with_zebra(ZEBRA_1);
    picture.range = 1;

    EXPECT_THAT(drawn(LINE | CINE_ZEBRA, picture).lines_drawn(FREE, 8), ElementsAre(43));
}

struct Rows {
    const char *name;
    uint32_t level_1;
    uint32_t level_2;
};

class RowsThatCanonsMenuDoesNotHave : public testing::TestWithParam<Rows> {};

INSTANTIATE_TEST_SUITE_P(As, RowsThatCanonsMenuDoesNotHave, Values(Rows{"OneTooFar", 19, 9}, Rows{"TooHigh", 19, 21}, Rows{"Unreadable", ~0u, ~0u}),
    CaseName{});

TEST_P(RowsThatCanonsMenuDoesNotHave, GiveNoLine)
{
    const FakeMap map = drawn(LINE | CINE_ZEBRA, movie_with_zebra(BOTH, GetParam().level_1, GetParam().level_2));

    EXPECT_EQ(map.cells_with(CINE_SECOND), 0u);
}

TEST(Zebra, SettingsThatAreNotKnownGiveNoLine)
{
    struct cine_picture picture = movie_with_zebra(BOTH);
    picture.zebra_known = 0;

    EXPECT_EQ(drawn(LINE | CINE_ZEBRA, picture).cells_with(CINE_SECOND), 0u);
}

// The narrow Y of YPbPr has no room for "10000" and a name in one row: the name stays.
TEST(YPbPr, NameOfTheZebraGoesBeforeALongNumber)
{
    struct cine_picture picture = movie_with_zebra(BOTH, 18, 20);
    picture.curve = CINE_CURVE_PQ;

    const FakeMap map = drawn(YPBPR | CINE_SCALE | CINE_LIGHT | CINE_ZEBRA, picture);

    EXPECT_EQ(map.row(0, 0, 8), "########");  // the line begins at the edge
    EXPECT_THAT(map.letter(32, 0, 4, 2), ElementsAre("#####", "....#", "...#.", "..#..", ".#...", "#....", "#####"));  // a Z
}

struct Highest {
    const char *name;
    uint32_t choice;
    uint32_t code;
    Lines lines;
};

class HighestCode : public testing::TestWithParam<Highest> {};

INSTANTIATE_TEST_SUITE_P(Is, HighestCode, Values(
    Highest{"All", LINE, 0xFFFF, {0}}, Highest{"Code613", LINE, 613, {51}}, Highest{"NotKnown", LINE, 0, {}}, Highest{"NoCode", LINE, 1024, {}},
    Highest{"AboveThePartThatIsShown", CINE_CHOICE_MAKE(CINE_LINE, CINE_SIZE_NORMAL, 1, 0), 613, {}}), CaseName{});

TEST_P(HighestCode, HasTheLineOfClipping)
{
    struct cine_picture picture = movie();
    picture.highest = GetParam().code;

    const FakeMap map = drawn(GetParam().choice | CINE_CLIPPING, picture);

    EXPECT_THAT(map.lines_drawn(0, 512), ElementsAreArray(GetParam().lines));
}

TEST(Clipping, LineIsWhole) { EXPECT_EQ(drawn(LINE | CINE_CLIPPING).row(0, 0, 512), std::string(512, '#')); }

// ---- below the trace ----

struct Trace {
    const char *name;
    uint32_t choice;
};

class ScaleBelowTheTrace : public testing::TestWithParam<Trace> {};

INSTANTIATE_TEST_SUITE_P(Of, ScaleBelowTheTrace, Values(Trace{"AWaveform", LINE | CINE_SCALE}, Trace{"AVectorscope", VECTOR | CINE_SCALE | CINE_CIRCLE}),
    CaseName{});

TEST_P(ScaleBelowTheTrace, TraceThatIsSeenStays) { EXPECT_EQ(drawn(GetParam().choice, movie(), 16).cells_with(CINE_SECOND), 0u); }

TEST_P(ScaleBelowTheTrace, WeakTraceGivesWay) { EXPECT_GT(drawn(GetParam().choice, movie(), 15).cells_with(CINE_SECOND), 500u); }

TEST(Scale, ColorOfACellStays)
{
    const FakeMap map = drawn(LINE | CINE_SCALE);

    EXPECT_EQ(map.quarter(127, 127), 0u);
    EXPECT_EQ(map.quarter(384, 127), 3u);
}

// The red of the scale belongs to the square then.
TEST(Scale, HasItsOwnCountBesideSpot)
{
    const FakeMap map = drawn(LINE | CINE_SCALE | CINE_SPOT);

    EXPECT_EQ(map.cells_with(CINE_SECOND), 0u);
    EXPECT_EQ(map.row(127, FREE, 8, CINE_BESIDE_SPOT), "########");
}

TEST(Scale, NothingIsDrawnWithoutAChoice) { EXPECT_EQ(drawn(VECTOR).cells_with(CINE_SECOND), 0u); }

TEST(Scale, VectorscopeHasNoLevels) { EXPECT_EQ(drawn(VECTOR | CINE_ZEBRA | CINE_CLIPPING, movie_with_zebra(BOTH)).cells_with(CINE_SECOND), 0u); }

// ---- vectorscope ----

TEST(Vectorscope, CrossStandsOnGray)
{
    const FakeMap map = drawn(VECTOR | CINE_SCALE);

    EXPECT_EQ(map.row(127, 0, 256), std::string(3, '.') + std::string(251, '#') + "..");
    EXPECT_EQ(map.row(2, 120, 16), "........#.......");
    EXPECT_EQ(map.row(252, 120, 16), "........#.......");
}

struct Box {
    const char *name;
    uint32_t curve;
    uint32_t x, y;  // its middle
    uint32_t text_x, text_y;
    std::vector<std::string> letter;
};

class BoxOfAColor : public testing::TestWithParam<Box> {};

static const std::vector<std::string> R = {"####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"};
static const std::vector<std::string> M = {"#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#"};
static const std::vector<std::string> B = {"####.", "#...#", "#...#", "####.", "#...#", "#...#", "####."};
static const std::vector<std::string> C = {".###.", "#...#", "#....", "#....", "#....", "#...#", ".###."};
static const std::vector<std::string> G = {".###.", "#...#", "#....", "#.###", "#...#", "#...#", ".###."};
static const std::vector<std::string> Y = {"#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.."};

INSTANTIATE_TEST_SUITE_P(In, BoxOfAColor, Values(
    Box{"Bt709Red", 0, 106, 31, 101, 39, R},
    Box{"Bt709Magenta", 0, 201, 40, 190, 48, M},
    Box{"Bt709Blue", 0, 224, 136, 219, 144, B},
    Box{"Bt709Cyan", 0, 150, 223, 139, 201, C},
    Box{"Bt709Green", 0, 54, 214, 49, 192, G},
    Box{"Bt709Yellow", 0, 32, 119, 21, 97, Y},
    Box{"PqRed", CINE_CURVE_PQ, 101, 31, 96, 39, R},
    Box{"CanonLogRed", CINE_CURVE_LOG, 104, 43, 99, 51, R},
    Box{"CanonLog3Red", CINE_CURVE_LOG_3, 104, 43, 99, 51, R},
    Box{"HlgRed", CINE_CURVE_HLG, 106, 31, 101, 39, R}), CaseName{});

TEST_P(BoxOfAColor, HasItsFourSides)
{
    const auto &[name, curve, x, y, text_x, text_y, letter] = GetParam();

    const FakeMap map = drawn(VECTOR | CINE_SCALE, movie(curve));

    EXPECT_EQ(map.row(y - 5, x - 5, 11), "###########");
    EXPECT_EQ(map.row(y - 1, x - 5, 11), "#.........#");
    EXPECT_EQ(map.row(y + 5, x - 5, 11), "###########");
}

TEST_P(BoxOfAColor, HasItsLetter)
{
    const auto &[name, curve, x, y, text_x, text_y, letter] = GetParam();

    const FakeMap map = drawn(VECTOR | CINE_SCALE, movie(curve));

    EXPECT_EQ(map.letter(text_x, text_y, 2, 2), letter);
}

TEST(Vectorscope, CircleAndSkinLineStandAloneToo)
{
    const FakeMap map = drawn(VECTOR | CINE_CIRCLE);

    EXPECT_EQ(map.row(127, 0, 8), "...#....");             // the circle, without the cross
    EXPECT_EQ(map.count(128 + 88, 127 + 89), CINE_SECOND);  // at 45 degrees
    EXPECT_EQ(map.count(128 - 32, 127 - 49), CINE_SECOND);  // skin: 33 degrees left of the upper half of the cross
}

TEST(Vectorscope, ScaleAloneHasNoCircle)
{
    const FakeMap map = drawn(VECTOR | CINE_SCALE);

    EXPECT_EQ(map.count(128 + 88, 127 + 89), 0u);
    EXPECT_EQ(map.count(128 - 32, 127 - 49), 0u);
}

// ---- CIE diagram ----

static FakeMap drawn_axes(uint32_t size)
{
    const struct cine_plan plan = plan_of(CINE_CHOICE_MAKE(CINE_CIE, size, 0, 0));
    FakeMap map(256);
    cine_scopes_lines_cie_draw(&plan, map.words());
    return map;
}

TEST(Cie, AxesCrossAtZero)
{
    const FakeMap map = drawn_axes(CINE_SIZE_NORMAL);

    EXPECT_EQ(map.row(CINE_CIE_Y0, 0, 256, CINE_BESIDE_SPOT), std::string(256, '#'));
    EXPECT_EQ(map.row(250, 0, 16, CINE_BESIDE_SPOT), "........#.......");
}

// 0.2 is 56 cells.
TEST(Cie, EachFifthHasAMark)
{
    const FakeMap map = drawn_axes(CINE_SIZE_NORMAL);

    EXPECT_EQ(map.row(CINE_CIE_Y0 - 56, 0, 16, CINE_BESIDE_SPOT), "........#####...");
    EXPECT_EQ(map.row(CINE_CIE_Y0 - 4, 56, 16, CINE_BESIDE_SPOT), "........#.......");
}

struct AxisNumber {
    const char *name;
    uint32_t size;
    uint32_t x, y;  // of its last digit, for 0.2
    uint32_t wide, tall;
};

class NumberOfAnAxis : public testing::TestWithParam<AxisNumber> {};

INSTANTIATE_TEST_SUITE_P(At, NumberOfAnAxis, Values(
    AxisNumber{"TheLeft", CINE_SIZE_NORMAL, 40, 184, 2, 2}, AxisNumber{"TheBottom", CINE_SIZE_NORMAL, 70, 225, 2, 2},
    AxisNumber{"TheLeftOfALargeOne", CINE_SIZE_TWICE, 28, 188, 1, 1}, AxisNumber{"TheBottomOfALargeOne", CINE_SIZE_TWICE, 67, 232, 1, 1}), CaseName{});

TEST_P(NumberOfAnAxis, IsReadable)
{
    const FakeMap map = drawn_axes(GetParam().size);

    EXPECT_THAT(map.letter(GetParam().x, GetParam().y, GetParam().wide, GetParam().tall, CINE_BESIDE_SPOT),
        ElementsAre(".###.", "#...#", "....#", "..##.", ".#...", "#....", "#####"));
}
