// What a choice of the user means for the waveform unit and for the layer of the display: which numbers the unit gets, how large the
// diagram is and where it stands, its colors, and where it goes when the user moves it. Only calculation.
// How to run it: README.md
// FROM: door_cine_waveform_plan.c cine_waveform_open_driver.c cine_waveform_program.c cine_crc.c
#include <algorithm>
#include <array>
#include <tuple>
#include <vector>

#include "case_name.h"
#include "fake_live_view.h"

extern "C" {
const struct cine_canon cine_canon = canon_that_reads();
void door_layer(uint32_t choice, uint16_t width, uint16_t height, uint16_t left, uint16_t right, uint32_t *layer);
}

using testing::AllOf;
using testing::AnyOf;
using testing::Combine;
using testing::ElementsAre;
using testing::Gt;
using testing::Le;
using testing::Range;
using testing::Values;
using testing::ValuesIn;

constexpr uint32_t REAR = 0, FINDER = 1;
constexpr uint32_t RIGHT = 0, LEFT = 1;

static constexpr uint32_t choice(uint32_t type, uint32_t size = CINE_SIZE_NORMAL, uint32_t gain = 0, uint32_t left = RIGHT)
{
    return CINE_CHOICE_MAKE(type, size, gain, left);
}

static uint32_t is_possible(uint32_t what, uint32_t width = WIDTH, uint32_t height = HEIGHT, uint32_t display = REAR)
{
    struct cine_plan plan;
    return cine_plan_make(what, width, height, display, &plan);
}

static struct cine_plan plan_of(uint32_t what, uint32_t display = REAR)
{
    struct cine_plan plan = {};
    EXPECT_EQ(cine_plan_make(what, WIDTH, HEIGHT, display, &plan), 1u);
    return plan;
}

// ---- what the unit gets ----

TEST(UnitGets, TheWholePicture)
{
    const struct cine_plan plan = plan_of(choice(CINE_LINE));

    EXPECT_EQ(plan.area[2], WIDTH);
    EXPECT_EQ(plan.area[3], HEIGHT);
    EXPECT_EQ(plan.area[4], SIZES[0][2]);
    EXPECT_EQ(plan.area[5], HEIGHT);
}

struct Kind {
    const char *name;
    uint32_t type;
    uint32_t canons;
};

class KindOfDiagram : public testing::TestWithParam<Kind> {};

INSTANTIATE_TEST_SUITE_P(Of, KindOfDiagram, Values(
    Kind{"Line", CINE_LINE, 0}, Kind{"SelectedLine", CINE_SELECT, 1}, Kind{"YPbPr", CINE_YPBPR, 2}, Kind{"Rgb", CINE_RGB, 4},
    Kind{"Vectorscope", CINE_VECTOR, 8}), CaseName{});

TEST_P(KindOfDiagram, HasCanonsNumber) { EXPECT_EQ(plan_of(choice(GetParam().type)).area[6], GetParam().canons); }

// Canon's function takes the address of the vectorscope 256 lines too far on. With another number the unit writes in front of the map.
TEST(UnitGets, HalfALineOfCellsForTheVectorscopeOnly)
{
    EXPECT_EQ(plan_of(choice(CINE_LINE)).area[7], 512u);
    EXPECT_EQ(plan_of(choice(CINE_VECTOR)).area[7], 256u);
}

TEST(UnitGets, AllLevelsWithoutGain)
{
    const struct cine_plan plan = plan_of(choice(CINE_LINE) | CINE_Y(3));

    EXPECT_THAT(plan.levels, ElementsAre(0, 0));
}

TEST(UnitGets, AllLevelsForTheVectorscopeAlsoWithGain)
{
    const struct cine_plan plan = plan_of(choice(CINE_VECTOR, CINE_SIZE_NORMAL, 2) | CINE_Y(3));

    EXPECT_THAT(plan.levels, ElementsAre(0, 0));
}

struct Start {
    const char *name;
    uint32_t gain;
    uint32_t y;
    uint32_t percent;
};

class PartOfTheLevels : public testing::TestWithParam<Start> {};

INSTANTIATE_TEST_SUITE_P(With, PartOfTheLevels, Values(
    Start{"Gain2xAt0", 1, 0, 0}, Start{"Gain2xAt15", 1, 1, 15}, Start{"Gain2xAt30", 1, 2, 30}, Start{"Gain2xAt45", 1, 3, 45},
    Start{"Gain2xAt50", 1, 4, 50}, Start{"Gain4xAt0", 2, 0, 0}, Start{"Gain4xAt50", 2, 4, 50}, Start{"Gain4xAt60", 2, 5, 60},
    Start{"Gain4xAt75", 2, 6, 75}), CaseName{});

TEST_P(PartOfTheLevels, BeginsWhereTheUserWants)
{
    const struct cine_plan plan = plan_of(choice(CINE_LINE, CINE_SIZE_NORMAL, GetParam().gain) | CINE_Y(GetParam().y));

    EXPECT_THAT(plan.levels, ElementsAre(GetParam().gain, GetParam().percent));
}

// ---- what there is no plan for ----

struct Impossible {
    const char *name;
    uint32_t choice;
};

class ImpossibleChoice : public testing::TestWithParam<Impossible> {};

INSTANTIATE_TEST_SUITE_P(Of, ImpossibleChoice, Values(
    Impossible{"Kind", choice(8)},
    Impossible{"Size", choice(CINE_LINE, 3)},
    Impossible{"Gain", choice(CINE_LINE, CINE_SIZE_NORMAL, 3)},
    Impossible{"YPosition", choice(CINE_LINE) | CINE_Y(7)},
    Impossible{"YPositionOfAVectorscope", choice(CINE_VECTOR) | CINE_Y(7)},
    Impossible{"LevelsAbove100Percent", choice(CINE_LINE, CINE_SIZE_NORMAL, 1) | CINE_Y(5)},  // Canon's function would stop the camera
    Impossible{"Opacity", choice(CINE_LINE) | CINE_OPACITY(6)},
    Impossible{"Attack", choice(CINE_LINE) | CINE_ATTACK(3u)},
    Impossible{"Persistence", choice(CINE_LINE) | CINE_FADE(3u)},
    Impossible{"LargeVectorscopeWithGain4x", choice(CINE_VECTOR, CINE_SIZE_TWICE, 2)},  // the display has no 8 points for a cell
    Impossible{"FullVectorscopeWithGain4x", choice(CINE_VECTOR, CINE_SIZE_FULL, 2)},
    Impossible{"HistogramWithGain", choice(CINE_HISTOGRAM, CINE_SIZE_NORMAL, 1)}), CaseName{});

TEST_P(ImpossibleChoice, HasNoPlan) { EXPECT_EQ(is_possible(GetParam().choice), 0u); }

TEST(NoPlan, ForAPictureThatTheUnitDoesNotKnow) { EXPECT_EQ(is_possible(choice(CINE_LINE), WIDTH, HEIGHT + 1), 0u); }

TEST(NoPlan, ForAThirdDisplay) { EXPECT_EQ(is_possible(choice(CINE_LINE), WIDTH, HEIGHT, 2), 0u); }

class DrawnDiagram : public testing::TestWithParam<uint32_t> {};

INSTANTIATE_TEST_SUITE_P(Kind, DrawnDiagram, Values(CINE_HISTOGRAM, CINE_HISTOGRAM_RGB, CINE_CIE));

TEST_P(DrawnDiagram, NeedsNoPictureOfTheUnit) { EXPECT_EQ(is_possible(choice(GetParam()), 0, 0), 1u); }

// ---- size and place on the display ----

struct Shape {
    const char *name;
    uint32_t type;
    uint32_t size;
    uint32_t gain;
    uint32_t width;  // points of the display
    uint32_t height;
};

struct Display {
    const char *name;
    uint16_t width, height;
    uint16_t left, right;  // so far from the sides a diagram stands
};

class Place : public testing::TestWithParam<std::tuple<Shape, Display>> {
protected:
    const Shape &shape = std::get<0>(GetParam());
    const Display &display = std::get<1>(GetParam());

    struct cine_plan plan(uint32_t left) const
    {
        struct cine_plan plan = {};
        door_layer(choice(shape.type, shape.size, shape.gain, left), display.width, display.height, display.left, display.right, plan.layer);
        return plan;
    }

    static std::array<uint32_t, 2> size_of(const struct cine_plan &plan)
    {
        std::array<uint32_t, 2> size;
        cine_plan_size(&plan, size.data());
        return size;
    }
};

static std::string shape_on_display(const testing::TestParamInfo<Place::ParamType> &info)
{
    return std::string(std::get<0>(info.param).name) + std::get<1>(info.param).name;
}

static const Display DISPLAYS[] = {
    {"On900x600", 900, 600, 116, 112},
    {"On1024x682", 1024, 682, 132, 124},
    {"On1280x960", 1280, 960, 144, 96},
    {"On1600x1200", 1600, 1200, 176, 120},
};

static const Shape SHAPES_AT_A_SIDE[] = {
    {"Line", CINE_LINE, CINE_SIZE_NORMAL, 0, 256, 128},
    {"LineWithGain", CINE_LINE, CINE_SIZE_NORMAL, 1, 256, 128},
    {"LargeLine", CINE_LINE, CINE_SIZE_TWICE, 0, 512, 256},
    {"SelectedLine", CINE_SELECT, CINE_SIZE_NORMAL, 0, 256, 128},
    {"Rgb", CINE_RGB, CINE_SIZE_NORMAL, 0, 192, 128},
    {"LargeRgb", CINE_RGB, CINE_SIZE_TWICE, 0, 384, 256},
    {"YPbPrWithGain", CINE_YPBPR, CINE_SIZE_NORMAL, 2, 192, 128},
    {"Histogram", CINE_HISTOGRAM, CINE_SIZE_NORMAL, 0, 256, 128},
    {"LargeHistogramRgb", CINE_HISTOGRAM_RGB, CINE_SIZE_TWICE, 0, 384, 256},
    {"Vectorscope", CINE_VECTOR, CINE_SIZE_NORMAL, 0, 256, 256},
    {"VectorscopeWithGain2x", CINE_VECTOR, CINE_SIZE_NORMAL, 1, 256, 256},
    {"VectorscopeWithGain4x", CINE_VECTOR, CINE_SIZE_NORMAL, 2, 256, 256},
    {"LargeVectorscope", CINE_VECTOR, CINE_SIZE_TWICE, 0, 512, 512},
    {"LargeVectorscopeWithGain2x", CINE_VECTOR, CINE_SIZE_TWICE, 1, 512, 512},
    {"Cie", CINE_CIE, CINE_SIZE_NORMAL, 0, 256, 256},
};

class PlaceAtASide : public Place {};

INSTANTIATE_TEST_SUITE_P(Of, PlaceAtASide, Combine(ValuesIn(SHAPES_AT_A_SIDE), ValuesIn(DISPLAYS)), shape_on_display);

TEST_P(PlaceAtASide, HasTheSizeOfItsName) { EXPECT_THAT(size_of(plan(LEFT)), ElementsAre(shape.width, shape.height)); }

TEST_P(PlaceAtASide, BeginsAtTheLeftMargin) { EXPECT_EQ(plan(LEFT).layer[CINE_LAYER_X], display.left); }

TEST_P(PlaceAtASide, EndsAtTheRightMargin)
{
    EXPECT_EQ(plan(RIGHT).layer[CINE_LAYER_X] + shape.width, uint32_t(display.width - display.right));
}

TEST_P(PlaceAtASide, StandsInTheMiddleOfTheHeight)
{
    const uint32_t above = plan(LEFT).layer[CINE_LAYER_Y];

    EXPECT_EQ(above + shape.height + above, display.height);
}

class PlaceOverThePicture : public Place {};

INSTANTIATE_TEST_SUITE_P(Of, PlaceOverThePicture, Combine(Values(
    Shape{"Rgb", CINE_RGB, CINE_SIZE_FULL, 0, 768, 512},
    Shape{"YPbPr", CINE_YPBPR, CINE_SIZE_FULL, 0, 768, 512},
    Shape{"HistogramRgb", CINE_HISTOGRAM_RGB, CINE_SIZE_FULL, 0, 768, 512},
    Shape{"Vectorscope", CINE_VECTOR, CINE_SIZE_FULL, 0, 512, 512},
    Shape{"Cie", CINE_CIE, CINE_SIZE_FULL, 0, 512, 512}), ValuesIn(DISPLAYS)), shape_on_display);

// 1024 points are too many for a display of 900: there these stay half as wide.
INSTANTIATE_TEST_SUITE_P(OfANarrow, PlaceOverThePicture, Combine(Values(
    Shape{"Line", CINE_LINE, CINE_SIZE_FULL, 0, 512, 512},
    Shape{"Histogram", CINE_HISTOGRAM, CINE_SIZE_FULL, 0, 512, 512}), Values(DISPLAYS[0])), shape_on_display);

INSTANTIATE_TEST_SUITE_P(OfAWide, PlaceOverThePicture, Combine(Values(
    Shape{"Line", CINE_LINE, CINE_SIZE_FULL, 0, 1024, 512},
    Shape{"Histogram", CINE_HISTOGRAM, CINE_SIZE_FULL, 0, 1024, 512}), Values(DISPLAYS[1], DISPLAYS[2], DISPLAYS[3])), shape_on_display);

TEST_P(PlaceOverThePicture, HasTheSizeOfItsName) { EXPECT_THAT(size_of(plan(LEFT)), ElementsAre(shape.width, shape.height)); }

// The display takes columns in steps of 16, or 4 points behind such a step.
TEST_P(PlaceOverThePicture, StandsInTheMiddleAsNearAsTheColumnsAllow)
{
    const uint32_t x = plan(LEFT).layer[CINE_LAYER_X];

    EXPECT_NEAR(x + shape.width / 2.0, display.width / 2.0, 12);
    EXPECT_THAT(x % 16, AnyOf(0, 4));
}

// The two displays of this camera, by the numbers of its own header.
struct OwnDisplay {
    const char *name;
    uint32_t number;
    Display display;
};

class DisplayOfTheCamera : public testing::TestWithParam<OwnDisplay> {
protected:
    const Display &display = GetParam().display;

    uint32_t line_at(uint32_t side, uint32_t word) const { return plan_of(choice(CINE_LINE, CINE_SIZE_NORMAL, 0, side), GetParam().number).layer[word]; }
};

INSTANTIATE_TEST_SUITE_P(Is, DisplayOfTheCamera, Values(
    OwnDisplay{"Rear", REAR, {"", CINE_REAR_WIDTH, CINE_REAR_HEIGHT, CINE_REAR_MARGINS}},
    OwnDisplay{"Finder", FINDER, {"", CINE_FINDER_WIDTH, CINE_FINDER_HEIGHT, CINE_FINDER_MARGINS}}), CaseName{});

TEST_P(DisplayOfTheCamera, HasALineOf256PointsAtEachMargin)
{
    EXPECT_EQ(line_at(LEFT, CINE_LAYER_X), display.left);
    EXPECT_EQ(line_at(RIGHT, CINE_LAYER_X), display.width - display.right - 256u);
}

TEST_P(DisplayOfTheCamera, HasALineOf128PointsInItsMiddle) { EXPECT_EQ(line_at(LEFT, CINE_LAYER_Y), display.height / 2u - 64); }

TEST(Layer, IsOnTheDisplayInUse)
{
    const struct cine_plan plan = plan_of(choice(CINE_LINE), FINDER);

    EXPECT_EQ(plan.layer[CINE_LAYER_DISPLAY], FINDER);
    EXPECT_EQ(plan.colour[0], FINDER);
}

struct Map {
    const char *name;
    uint32_t type;
    uint32_t cells;  // in a line
    uint32_t lines;
};

class MapOfADiagram : public testing::TestWithParam<Map> {};

INSTANTIATE_TEST_SUITE_P(Of, MapOfADiagram, Values(
    Map{"Line", CINE_LINE, 512, 128}, Map{"Rgb", CINE_RGB, 512, 128}, Map{"Histogram", CINE_HISTOGRAM, 512, 128},
    Map{"Vectorscope", CINE_VECTOR, 256, 256}, Map{"Cie", CINE_CIE, 256, 256}), CaseName{});

TEST_P(MapOfADiagram, HasItsCellsAndLines)
{
    const struct cine_plan plan = plan_of(choice(GetParam().type));

    EXPECT_EQ(plan.layer[4], GetParam().cells);
    EXPECT_EQ(plan.layer[5], GetParam().lines);
    EXPECT_EQ(plan.layer[13], 0u);  // nothing else is known to work
}

// With gain the unit counts all other levels into the lowest line, where they would look like a dark part of the picture.
TEST(Layer, LowestLineIsNotShownWithGain)
{
    EXPECT_EQ(plan_of(choice(CINE_LINE)).layer[CINE_LAYER_LINES], 128u);
    EXPECT_EQ(plan_of(choice(CINE_LINE, CINE_SIZE_NORMAL, 1)).layer[CINE_LAYER_LINES], 127u);
}

struct Middle {
    const char *name;
    uint32_t gain;
    uint32_t cells;
    uint32_t first;
};

class VectorscopeWithGain : public testing::TestWithParam<Middle> {};

INSTANTIATE_TEST_SUITE_P(Of, VectorscopeWithGain, Values(Middle{"1x", 0, 256, 0}, Middle{"2x", 1, 128, 64}, Middle{"4x", 2, 64, 96}), CaseName{});

TEST_P(VectorscopeWithGain, ShowsTheMiddleOfItsMap)
{
    const struct cine_plan plan = plan_of(choice(CINE_VECTOR, CINE_SIZE_NORMAL, GetParam().gain));

    EXPECT_EQ(plan.layer[6], GetParam().first);
    EXPECT_EQ(plan.layer[7], GetParam().first);
    EXPECT_EQ(plan.layer[CINE_LAYER_COLUMNS], GetParam().cells);
    EXPECT_EQ(plan.layer[CINE_LAYER_LINES], GetParam().cells);
}

// ---- colors ----

// Red, green, blue and opacity.
static std::vector<uint32_t> color(const struct cine_plan &plan, uint32_t first)
{
    return {plan.colour + first, plan.colour + first + 4};
}

constexpr uint32_t BACKGROUND = 1, LINES = 5, QUARTER_1 = 9, QUARTER_2 = 13, QUARTER_3 = 17, QUARTER_4 = 21;

TEST(Colors, LineIsGreenOverADarkerPicture)
{
    const struct cine_plan plan = plan_of(choice(CINE_LINE));

    EXPECT_THAT(color(plan, BACKGROUND), ElementsAre(0, 0, 0, 153));
    EXPECT_THAT(color(plan, QUARTER_1), ElementsAre(0, 255, 0, 255));
}

TEST(Colors, PartsOfRgbHaveTheirOwn)
{
    const struct cine_plan plan = plan_of(choice(CINE_RGB));

    EXPECT_THAT(color(plan, QUARTER_1), ElementsAre(255, 0, 0, 255));
    EXPECT_THAT(color(plan, QUARTER_2), ElementsAre(0, 255, 0, 255));
    EXPECT_THAT(color(plan, QUARTER_3), ElementsAre(0, 0, 255, 255));
}

TEST(Colors, VectorscopeIsGreenInAllQuarters)
{
    const struct cine_plan plan = plan_of(choice(CINE_VECTOR));

    EXPECT_THAT(color(plan, QUARTER_1), ElementsAre(0, 255, 0, 255));
    EXPECT_THAT(color(plan, QUARTER_2), ElementsAre(0, 255, 0, 255));
    EXPECT_THAT(color(plan, QUARTER_3), ElementsAre(0, 255, 0, 255));
    EXPECT_THAT(color(plan, QUARTER_4), ElementsAre(0, 255, 0, 255));
}

TEST(Colors, ScaleIsGray) { EXPECT_THAT(color(plan_of(choice(CINE_LINE)), LINES), ElementsAre(0xB0, 0xB0, 0xB0, 255)); }

TEST(Colors, SquareIsRed) { EXPECT_THAT(color(plan_of(choice(CINE_LINE) | CINE_SPOT), LINES), ElementsAre(255, 0, 0, 255)); }

struct Opacity {
    const char *name;
    uint32_t number;
    uint32_t of_255;
};

class OpacityOfTheDiagram : public testing::TestWithParam<Opacity> {};

INSTANTIATE_TEST_SUITE_P(At, OpacityOfTheDiagram, Values(
    Opacity{"Standard", 0, 153}, Opacity{"100", 1, 255}, Opacity{"80", 2, 204}, Opacity{"60", 3, 153}, Opacity{"40", 4, 102},
    Opacity{"20", 5, 51}), CaseName{});

TEST_P(OpacityOfTheDiagram, IsAsChosen)
{
    EXPECT_EQ(plan_of(choice(CINE_LINE) | CINE_OPACITY(GetParam().number)).opacity, GetParam().of_255);
}

// ---- Spot and Select Line ----

TEST(Spot, IsASquareOfAFifthOfTheHeightInTheMiddle)
{
    struct cine_plan plan;

    ASSERT_EQ(cine_plan_make(choice(CINE_LINE) | CINE_SPOT, 4096, 2160, REAR, &plan), 1u);

    EXPECT_EQ(plan.spot, 0x100u);
    EXPECT_THAT(plan.edges, ElementsAre(2048 - 216, 2048 + 216, 1080 - 216, 1080 + 216));
}

// Every picture of this camera, also one that the unit counts wider than it gets it.
class SpotInAPicture : public testing::TestWithParam<size_t> {};

INSTANTIATE_TEST_SUITE_P(Number, SpotInAPicture, Range(size_t{0}, std::size(SIZES)));

TEST_P(SpotInAPicture, IsStillASquare)
{
    const auto &[width, height, counted] = SIZES[GetParam()];
    struct cine_plan plan;

    ASSERT_EQ(cine_plan_make(choice(CINE_LINE) | CINE_SPOT, width, height, REAR, &plan), 1u);

    const double wide = double(plan.edges[1] - plan.edges[0]) * width / counted;
    EXPECT_NEAR(wide, plan.edges[3] - plan.edges[2], 2);
}

TEST(Spot, IsThereForTheVectorscopeToo) { EXPECT_EQ(plan_of(choice(CINE_VECTOR) | CINE_SPOT).spot, 0x100u); }

TEST(Spot, IsNotThereForRgb) { EXPECT_EQ(plan_of(choice(CINE_RGB) | CINE_SPOT).spot, 0u); }

TEST(SelectedLine, IsInThePlanOfItsDiagramOnly)
{
    cine_selected_line = 0x4000;

    EXPECT_EQ(plan_of(choice(CINE_SELECT)).line, HEIGHT / 4);
    EXPECT_EQ(plan_of(choice(CINE_LINE)).line, 0u);
}

struct Line {
    const char *name;
    uint32_t place;
    uint32_t height;
    uint32_t line;
};

class LineOfAPlace : public testing::TestWithParam<Line> {};

INSTANTIATE_TEST_SUITE_P(At, LineOfAPlace, Values(
    Line{"TheTop", 0, 1080, 0}, Line{"TheMiddle", 0x8000, 1080, 540}, Line{"TheBottom", 0xFFFF, 1080, 1079},
    Line{"JustBeforeLine1", 30, 1080, 0}, Line{"Line1", 31, 1080, 1}, Line{"Line2", 92, 1080, 2},
    Line{"TheTopOf2160", 0, 2160, 0}, Line{"TheMiddleOf2160", 0x8000, 2160, 1080}, Line{"TheBottomOf2160", 0xFFFF, 2160, 2158},
    Line{"JustBeforeLine2Of2160", 30, 2160, 0}, Line{"Line2Of2160", 33, 2160, 2}, Line{"StillLine2Of2160", 91, 2160, 2},
    Line{"Line4Of2160", 92, 2160, 4}), CaseName{});

TEST_P(LineOfAPlace, IsTheNearest) { EXPECT_EQ(cine_plan_line(GetParam().place, GetParam().height), GetParam().line); }

class PlaceInALargePicture : public testing::TestWithParam<uint32_t> {};

INSTANTIATE_TEST_SUITE_P(At, PlaceInALargePicture, Range(0u, 0x10000u, 4999u));

TEST_P(PlaceInALargePicture, IsAnEvenLine) { EXPECT_EQ(cine_plan_line(GetParam(), 2160) % 2, 0u); }

// ---- a diagram that was moved ----

static std::array<uint32_t, 2> corner(const struct cine_plan &plan)
{
    std::array<uint32_t, 2> to;
    cine_plan_corner(&plan, to.data());
    return to;
}

struct Mover {
    const char *name;
    uint32_t choice;
    uint32_t display;
    uint32_t moves;
};

class PositionOfADiagram : public testing::TestWithParam<Mover> {};

INSTANTIATE_TEST_SUITE_P(Of, PositionOfADiagram, Values(
    Mover{"Waveform", choice(CINE_LINE), REAR, CINE_MOVES_WAVEFORM},
    Mover{"HistogramAsOfTheWaveform", choice(CINE_HISTOGRAM), REAR, CINE_MOVES_WAVEFORM},
    Mover{"Vectorscope", choice(CINE_VECTOR), REAR, CINE_MOVES_VECTOR},
    Mover{"CieAsOfTheVectorscope", choice(CINE_CIE), REAR, CINE_MOVES_VECTOR},
    Mover{"WaveformInTheViewfinder", choice(CINE_LINE), FINDER, CINE_MOVES_FINDER + CINE_MOVES_WAVEFORM},
    Mover{"VectorscopeInTheViewfinder", choice(CINE_VECTOR), FINDER, CINE_MOVES_FINDER + CINE_MOVES_VECTOR},
    Mover{"NoneOverThePicture", choice(CINE_VECTOR, CINE_SIZE_FULL), REAR, CINE_MOVES_NOT}), CaseName{});

TEST_P(PositionOfADiagram, IsKeptForItself) { EXPECT_EQ(plan_of(GetParam().choice, GetParam().display).moves, GetParam().moves); }

TEST(Moved, WithoutAPositionItStandsAtItsSide)
{
    const struct cine_plan plan = plan_of(choice(CINE_LINE));

    EXPECT_THAT(corner(plan), ElementsAre(plan.layer[CINE_LAYER_X], plan.layer[CINE_LAYER_Y]));
    EXPECT_FALSE(cine_plan_position_has_changed(&plan));
}

TEST(Moved, ItsMiddleGoesNearTheFinger)
{
    const struct cine_plan plan = plan_of(choice(CINE_LINE));  // 256 x 128 points

    cine_position[CINE_MOVES_WAVEFORM] = cine_plan_position_near(&plan, 400, 300);

    EXPECT_NEAR(corner(plan)[0] + 128, 400, 16);
    EXPECT_NEAR(corner(plan)[1] + 64, 300, 4);
    EXPECT_TRUE(cine_plan_position_has_changed(&plan));
}

struct Room { uint32_t left, right, top, bottom; };
constexpr Room REAR_ROOM = CINE_FREE, FINDER_ROOM = CINE_FINDER_FREE;

TEST(Moved, ItStaysInsideThePictureAtTheUpperLeft)
{
    const struct cine_plan plan = plan_of(choice(CINE_LINE));

    cine_position[CINE_MOVES_WAVEFORM] = cine_plan_position_near(&plan, -100, -100);

    EXPECT_THAT(corner(plan), ElementsAre(REAR_ROOM.left, REAR_ROOM.top));
}

TEST(Moved, ItStaysInsideThePictureAtTheLowerRight)
{
    const struct cine_plan plan = plan_of(choice(CINE_VECTOR), FINDER);  // 256 x 256 points

    cine_position[CINE_MOVES_FINDER + CINE_MOVES_VECTOR] = cine_plan_position_near(&plan, 5000, 5000);

    EXPECT_THAT(corner(plan)[0] + 256, AllOf(Gt(FINDER_ROOM.right - 16), Le(FINDER_ROOM.right)));
    EXPECT_THAT(corner(plan)[1] + 256, AllOf(Gt(FINDER_ROOM.bottom - 8), Le(FINDER_ROOM.bottom)));
}

TEST(Moved, StepOfADialIs16Points)
{
    const struct cine_plan plan = plan_of(choice(CINE_LINE));
    const uint32_t start = cine_plan_position_near(&plan, 400, 300);
    cine_position[CINE_MOVES_WAVEFORM] = start;
    const auto before = corner(plan);

    cine_position[CINE_MOVES_WAVEFORM] = cine_plan_position_move(&plan, start, 2, -1);

    EXPECT_THAT(corner(plan), ElementsAre(before[0] + 32, before[1] - 16));
}

TEST(Moved, FirstStepBeginsAtItsSide)
{
    const struct cine_plan plan = plan_of(choice(CINE_LINE));

    cine_position[CINE_MOVES_WAVEFORM] = cine_plan_position_move(&plan, 0, -1, 0);

    EXPECT_THAT(corner(plan)[0], AllOf(testing::Ge(plan.home[0] - 32), testing::Lt(plan.home[0])));
}

TEST(Moved, DiagramOverThePictureStaysWhereItIs)
{
    cine_position[CINE_MOVES_VECTOR] = 0x4040;

    const struct cine_plan plan = plan_of(choice(CINE_VECTOR, CINE_SIZE_FULL));

    EXPECT_FALSE(cine_plan_position_has_changed(&plan));
}
