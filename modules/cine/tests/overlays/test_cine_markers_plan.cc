// The markers over the live picture, as rectangles. cine_markers_plan.c works them out from the choices of the user and
// from the place of the picture on the display. The places expected here are worked out by hand.
// How to run it: README.md
// FROM: cine_markers_plan.c
#include <gmock/gmock.h>
#include <algorithm>
#include <ostream>
#include <string>
#include <vector>
#include "case_name.h"

extern "C" {
#include "cine_markers.h"
}

using testing::Contains;
using testing::Each;
using testing::ElementsAre;
using testing::IsEmpty;
using testing::Range;
using testing::Truly;
using testing::UnorderedElementsAre;
using testing::Values;
using testing::ValuesIn;

struct Rectangle {
    int x, y, w, h;
};

static bool operator==(const Rectangle &a, const Rectangle &b)
{
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}

static void PrintTo(const Rectangle &r, std::ostream *out)
{
    *out << '{' << r.x << ", " << r.y << ", " << r.w << ", " << r.h << '}';
}

// 16:9 on a rear screen of 1280 x 960. Lines are 4 points thick there, and 3 points of the user's picture, which is
// 1080 high, are 2 on the screen.
constexpr cine_marker_picture REAR = {1280, 960, 0, 120, 1280, 720};

class MarkersPlan : public testing::Test {
protected:
    cine_marker_settings settings;
    int *const common = settings.common;
    int *const first = settings.user[0];
    int *const second = settings.user[1];
    int *const third = settings.user[2];

    MarkersPlan()
    {
        for (uint32_t i = 0; i < MARKERS_COMMON; i++)
            common[i] = cine_markers_plan_limits(MARKER_USERS, i).start;
        for (uint32_t user = 0; user < MARKER_USERS; user++)
            for (uint32_t i = 0; i < MARKER_SETTINGS; i++)
                settings.user[user][i] = cine_markers_plan_limits(user, i).start;
    }

    std::vector<cine_marker_box> boxes(const cine_marker_picture &picture = REAR) const
    {
        std::vector<cine_marker_box> list(MARKER_BOXES);
        list.resize(cine_markers_plan_make(&settings, &picture, list.data()));
        return list;
    }

    std::vector<Rectangle> places(const cine_marker_picture &picture = REAR) const
    {
        std::vector<Rectangle> list;
        for (const auto &box : boxes(picture))
            list.push_back({box.x, box.y, box.w, box.h});
        return list;
    }

    // From the bottom to the top. Neighbors of one color count once.
    std::vector<int> colors() const
    {
        std::vector<int> list;
        for (const auto &box : boxes())
            if (list.empty() || list.back() != box.colour)
                list.push_back(box.colour);
        return list;
    }

    void switch_everything_on()
    {
        common[MARKERS_ASPECT] = MARKER_MASK_75;
        common[MARKERS_SAFE] = MARKER_RED;
        common[MARKERS_GRID] = MARKER_BLUE;
        common[MARKERS_HORIZONTAL] = MARKER_GRAY;
        common[MARKERS_VERTICAL] = MARKER_GREEN;
        common[MARKERS_CENTER] = MARKER_WHITE;
        common[MARKERS_CENTER_TYPE] = MARKER_CROSS_2;
        first[MARKER_COLOUR] = MARKER_YELLOW;
        second[MARKER_COLOUR] = MARKER_BLUE;
        third[MARKER_COLOUR] = MARKER_BLACK;
    }
};

TEST_F(MarkersPlan, NothingIsDrawnBeforeTheUserChoosesAMarker)
{
    EXPECT_THAT(boxes(), IsEmpty());
}

// ---- lines through the picture, and its center ----

TEST_F(MarkersPlan, HorizontalLineGoesThroughTheMiddle)
{
    common[MARKERS_HORIZONTAL] = MARKER_RED;

    EXPECT_THAT(places(), ElementsAre(Rectangle{0, 478, 1280, 4}));
    EXPECT_THAT(colors(), ElementsAre(MARKER_RED));
}

TEST_F(MarkersPlan, VerticalLineGoesThroughTheMiddle)
{
    common[MARKERS_VERTICAL] = MARKER_BLACK;

    EXPECT_THAT(places(), ElementsAre(Rectangle{638, 120, 4, 720}));
    EXPECT_THAT(colors(), ElementsAre(MARKER_BLACK));
}

TEST_F(MarkersPlan, GridDividesThePictureIntoThirds)
{
    common[MARKERS_GRID] = MARKER_WHITE;

    EXPECT_THAT(places(), UnorderedElementsAre(Rectangle{425, 120, 4, 720}, Rectangle{851, 120, 4, 720},
                                               Rectangle{0, 358, 1280, 4}, Rectangle{0, 598, 1280, 4}));
}

struct Center {
    const char *name;
    int type;
    std::vector<Rectangle> places;
};

class CenterMarker : public MarkersPlan, public testing::WithParamInterface<Center> {};

INSTANTIATE_TEST_SUITE_P(Kind, CenterMarker, Values(
    Center{"Cross", MARKER_CROSS_1, {{613, 478, 54, 4}, {638, 453, 4, 54}}},
    Center{"CrossWithAGap", MARKER_CROSS_2,
           {{613, 478, 18, 4}, {638, 453, 4, 18}, {649, 478, 18, 4}, {638, 489, 4, 18}}},
    Center{"SmallDot", MARKER_DOT_1, {{638, 478, 4, 4}}},
    Center{"LargeDot", MARKER_DOT_2, {{636, 476, 8, 8}}}),
    CaseName{});

TEST_P(CenterMarker, StandsInTheMiddle)
{
    common[MARKERS_CENTER] = MARKER_WHITE;
    common[MARKERS_CENTER_TYPE] = GetParam().type;

    EXPECT_THAT(places(), testing::UnorderedElementsAreArray(GetParam().places));
}

// A line has 2 points for each 540 lines of the display, to the nearest even number.
struct Display {
    uint32_t height;
    int thickness;
};

class LineOnDisplay : public MarkersPlan, public testing::WithParamInterface<Display> {};

INSTANTIATE_TEST_SUITE_P(High, LineOnDisplay,
    Values(Display{100, 2}, Display{540, 2}, Display{809, 2}, Display{810, 4}, Display{1349, 4}, Display{1350, 6}),
    [](const auto &info) { return std::to_string(info.param.height); });

TEST_P(LineOnDisplay, ThicknessGrowsWithTheHeightButIsNeverBelowTwo)
{
    const cine_marker_picture picture = {1600, GetParam().height, 0, 0, 178, 100};
    common[MARKERS_HORIZONTAL] = MARKER_RED;

    EXPECT_THAT(places(picture), ElementsAre(Rectangle{0, 50 - GetParam().thickness / 2, 178, GetParam().thickness}));
}

// ---- aspect marker ----

TEST_F(MarkersPlan, NarrowerAspectRatioHasALineAtEachSide)
{
    common[MARKERS_ASPECT] = MARKER_GREEN;
    common[MARKERS_RATIO] = MARKER_4_3;

    EXPECT_THAT(places(), UnorderedElementsAre(Rectangle{159, 120, 4, 720}, Rectangle{1117, 120, 4, 720}));
    EXPECT_THAT(colors(), ElementsAre(MARKER_GREEN));
}

TEST_F(MarkersPlan, AspectMaskAlsoCoversThePlacesOfTheLines)
{
    common[MARKERS_ASPECT] = MARKER_MASK_100;
    common[MARKERS_RATIO] = MARKER_4_3;

    EXPECT_THAT(places(), UnorderedElementsAre(Rectangle{0, 120, 163, 720}, Rectangle{1117, 120, 163, 720}));
}

TEST_F(MarkersPlan, WiderAspectRatioIsMaskedAboveAndBelow)
{
    common[MARKERS_ASPECT] = MARKER_MASK_100;
    common[MARKERS_RATIO] = MARKER_239;

    EXPECT_THAT(places(), UnorderedElementsAre(Rectangle{0, 120, 1280, 95}, Rectangle{0, 745, 1280, 95}));
}

// A picture that has the ratio already needs no lines, whether the ratio comes from the list or was typed.
struct Shape {
    const char *name;
    cine_marker_picture picture;
    std::vector<std::string> own_ratios;
};

class PictureShape : public MarkersPlan, public testing::WithParamInterface<Shape> {
protected:
    std::vector<std::string> ratios_that_draw_nothing()
    {
        static const struct {
            const char *name;
            int choice, wide, high;
        } ratios[] = {
            {"1.90:1", MARKER_190, 100, 100},  {"1.90 typed", MARKER_CUSTOM, 190, 100},
            {"16:9", MARKER_16_9, 100, 100},   {"1.78 typed", MARKER_CUSTOM, 178, 100},
            {"4:3", MARKER_4_3, 100, 100},     {"1.33 typed", MARKER_CUSTOM, 133, 100},
            {"1:1", MARKER_1_1, 100, 100},     {"1.00 typed", MARKER_CUSTOM, 100, 100},
            {"1.50 typed", MARKER_CUSTOM, 150, 100},
        };
        std::vector<std::string> names;
        common[MARKERS_ASPECT] = MARKER_RED;
        for (const auto &ratio : ratios) {
            common[MARKERS_RATIO] = ratio.choice;
            common[MARKERS_WIDE] = ratio.wide;
            common[MARKERS_HIGH] = ratio.high;
            if (boxes(GetParam().picture).empty())
                names.push_back(ratio.name);
        }
        return names;
    }
};

INSTANTIATE_TEST_SUITE_P(Of, PictureShape, Values(
    Shape{"MovieSeventeenToNine", {1280, 960, 0, 142, 1280, 675}, {"1.90:1", "1.90 typed"}},
    Shape{"MovieSixteenToNine", {1280, 960, 0, 120, 1280, 720}, {"16:9", "1.78 typed"}},
    Shape{"PhotoThreeToTwo", {960, 640, 0, 0, 960, 640}, {"1.50 typed"}},
    Shape{"PhotoFourToThree", {960, 640, 53, 0, 853, 640}, {"4:3", "1.33 typed"}},
    Shape{"PhotoOneToOne", {960, 640, 160, 0, 640, 640}, {"1:1", "1.00 typed"}}),
    CaseName{});

TEST_P(PictureShape, OnlyItsOwnRatioDrawsNoAspectMarker)
{
    EXPECT_THAT(ratios_that_draw_nothing(), testing::ElementsAreArray(GetParam().own_ratios));
}

// The live picture is a few points off its shape, so the limits lie between the shapes.
INSTANTIATE_TEST_SUITE_P(AtTheLimit, PictureShape, Values(
    Shape{"LowestSeventeenToNine", {1280, 960, 0, 131, 1280, 698}, {"1.90:1", "1.90 typed"}},
    Shape{"WidestSixteenToNine", {1280, 960, 0, 130, 1280, 699}, {"16:9", "1.78 typed"}},
    Shape{"NarrowestSixteenToNine", {1280, 960, 0, 104, 1280, 752}, {"16:9", "1.78 typed"}},
    Shape{"WidestThreeToTwo", {1280, 960, 0, 103, 1280, 753}, {"1.50 typed"}},
    Shape{"NarrowestThreeToTwo", {1280, 960, 0, 23, 1280, 914}, {"1.50 typed"}},
    Shape{"WidestFourToThree", {1280, 960, 0, 22, 1280, 915}, {"4:3", "1.33 typed"}},
    Shape{"NarrowestFourToThree", {960, 640, 96, 0, 768, 640}, {"4:3", "1.33 typed"}},
    Shape{"WidestOneToOne", {960, 640, 96, 0, 767, 640}, {"1:1", "1.00 typed"}}), CaseName{});

// ---- safe area ----

// 80 % of each side are 1024 x 576 points. The lines lie around them.
TEST_F(MarkersPlan, SafeAreaIsAFrameAroundItsPartOfThePicture)
{
    common[MARKERS_SAFE] = MARKER_YELLOW;
    common[MARKERS_PERCENT] = MARKER_SIDE_80;

    EXPECT_THAT(places(), UnorderedElementsAre(Rectangle{124, 188, 1032, 4}, Rectangle{124, 768, 1032, 4},
                                               Rectangle{124, 188, 4, 584}, Rectangle{1152, 188, 4, 584}));
}

TEST_F(MarkersPlan, SafeAreaMaskDarkensAllAroundThePart)
{
    common[MARKERS_SAFE] = MARKER_MASK_50;
    common[MARKERS_PERCENT] = MARKER_SIDE_80;

    EXPECT_THAT(places(), UnorderedElementsAre(Rectangle{0, 120, 1280, 72}, Rectangle{0, 768, 1280, 72},
                                               Rectangle{0, 120, 128, 720}, Rectangle{1152, 120, 128, 720}));
}

struct SafePart {
    const char *name;
    int percent;
    Rectangle part;
};

class SafeAreaPart : public MarkersPlan, public testing::WithParamInterface<SafePart> {
protected:
    // What a mask leaves free of the picture. It has a box at each of the four edges.
    Rectangle free_part() const
    {
        int left = 0, top = 0, right = 0, bottom = 0;
        for (const Rectangle &box : places()) {
            if (box.w == REAR.w)
                (box.y == REAR.y ? top : bottom) = box.y == REAR.y ? box.y + box.h : box.y;
            else
                (box.x == REAR.x ? left : right) = box.x == REAR.x ? box.x + box.w : box.x;
        }
        return {left, top, right - left, bottom - top};
    }
};

// Of the 1280 x 720 points of the picture.
INSTANTIATE_TEST_SUITE_P(PercentOfEachSide, SafeAreaPart, Values(
    SafePart{"80", MARKER_SIDE_80, {128, 192, 1024, 576}}, SafePart{"88", MARKER_SIDE_88, {77, 164, 1126, 632}},
    SafePart{"90", MARKER_SIDE_90, {64, 156, 1152, 648}}, SafePart{"93", MARKER_SIDE_93, {45, 146, 1190, 668}},
    SafePart{"95", MARKER_SIDE_95, {32, 138, 1216, 684}}), CaseName{});
// Each side has the square root of it: 0.894, 0.949, 0.962 and 0.975.
INSTANTIATE_TEST_SUITE_P(PercentOfTheArea, SafeAreaPart, Values(
    SafePart{"80", MARKER_AREA_80, {68, 159, 1144, 642}}, SafePart{"90", MARKER_AREA_90, {33, 139, 1214, 682}},
    SafePart{"92AndAHalf", MARKER_AREA_925, {25, 134, 1230, 692}},
    SafePart{"95", MARKER_AREA_95, {17, 130, 1246, 700}}), CaseName{});

TEST_P(SafeAreaPart, HasItsShareOfThePicture)
{
    common[MARKERS_SAFE] = MARKER_MASK_50;
    common[MARKERS_PERCENT] = GetParam().percent;

    EXPECT_EQ(free_part(), GetParam().part);
}

TEST_F(MarkersPlan, SafeAreaOfTheAspectMarkerIsAPartOfThatMarker)
{
    common[MARKERS_SAFE] = MARKER_MASK_50;
    common[MARKERS_PERCENT] = MARKER_SIDE_80;
    common[MARKERS_BASIS] = 1;
    common[MARKERS_ASPECT] = MARKER_RED;
    common[MARKERS_RATIO] = MARKER_4_3;

    EXPECT_THAT(places(), UnorderedElementsAre(Rectangle{159, 120, 4, 720}, Rectangle{1117, 120, 4, 720},
                                               Rectangle{0, 120, 1280, 72}, Rectangle{0, 768, 1280, 72},
                                               Rectangle{0, 120, 257, 720}, Rectangle{1023, 120, 257, 720}));
    EXPECT_THAT(colors(), ElementsAre(MARKER_RED, MARKER_MASK_50));
}

TEST_F(MarkersPlan, SafeAreaCountsFromTheWholePictureWhenTheAspectMarkerIsOff)
{
    common[MARKERS_SAFE] = MARKER_MASK_50;
    common[MARKERS_PERCENT] = MARKER_SIDE_80;
    common[MARKERS_BASIS] = 1;
    common[MARKERS_ASPECT] = MARKER_OFF;

    EXPECT_THAT(places(), UnorderedElementsAre(Rectangle{0, 120, 1280, 72}, Rectangle{0, 768, 1280, 72},
                                               Rectangle{0, 120, 128, 720}, Rectangle{1152, 120, 128, 720}));
}

// ---- the three frames of the user ----

// A square of 1080 x 1080 is as high as the picture, so half of its upper and lower line is cut off.
TEST_F(MarkersPlan, UserFrameWithARatioFillsTheHeightOfThePicture)
{
    first[MARKER_COLOUR] = MARKER_BLUE;
    first[MARKER_SIZE_BY] = MARKER_AREA_RATIO;
    first[MARKER_RATIO] = MARKER_1_1;

    EXPECT_THAT(places(), UnorderedElementsAre(Rectangle{278, 120, 724, 2}, Rectangle{278, 838, 724, 2},
                                               Rectangle{278, 120, 4, 720}, Rectangle{998, 120, 4, 720}));
}

TEST_F(MarkersPlan, UserFrameAsLargeAsThePictureIsCutAtAllEdges)
{
    first[MARKER_COLOUR] = MARKER_BLUE;
    first[MARKER_SIZE_BY] = MARKER_AREA_RATIO;
    first[MARKER_RATIO] = MARKER_16_9;

    EXPECT_THAT(places(), UnorderedElementsAre(Rectangle{0, 120, 1280, 2}, Rectangle{0, 838, 1280, 2},
                                               Rectangle{0, 120, 2, 720}, Rectangle{1278, 120, 2, 720}));
}

TEST_F(MarkersPlan, UserFrameWithFiftyPercentHasHalfOfEachSide)
{
    first[MARKER_COLOUR] = MARKER_BLUE;
    first[MARKER_SIZE_BY] = MARKER_AREA_MAGNIFIED;
    first[MARKER_MAGNIFICATION] = 50;

    EXPECT_THAT(places(), UnorderedElementsAre(Rectangle{318, 298, 644, 4}, Rectangle{318, 658, 644, 4},
                                               Rectangle{318, 298, 4, 364}, Rectangle{958, 298, 4, 364}));
}

TEST_F(MarkersPlan, UserFrameCanStandInTheUpperLeftCorner)
{
    first[MARKER_COLOUR] = MARKER_BLUE;
    first[MARKER_WIDTH] = 960;
    first[MARKER_HEIGHT] = 540;
    first[MARKER_PLACE_BY] = MARKER_UPPER_LEFT;

    EXPECT_THAT(places(), UnorderedElementsAre(Rectangle{0, 120, 642, 2}, Rectangle{0, 478, 642, 4},
                                               Rectangle{0, 120, 2, 362}, Rectangle{638, 120, 4, 362}));
}

TEST_F(MarkersPlan, UserFrameKeepsItsDistanceFromTheUpperLeftCorner)
{
    first[MARKER_COLOUR] = MARKER_BLUE;
    first[MARKER_WIDTH] = 960;
    first[MARKER_HEIGHT] = 540;
    first[MARKER_PLACE_BY] = MARKER_UPPER_LEFT;
    first[MARKER_LEFT] = 300;
    first[MARKER_TOP] = 150;

    EXPECT_THAT(places(), UnorderedElementsAre(Rectangle{198, 218, 644, 4}, Rectangle{198, 578, 644, 4},
                                               Rectangle{198, 218, 4, 364}, Rectangle{838, 218, 4, 364}));
}

TEST_F(MarkersPlan, UserFrameOutsideOfThePictureIsNotDrawn)
{
    first[MARKER_COLOUR] = MARKER_BLUE;
    first[MARKER_WIDTH] = 2;
    first[MARKER_HEIGHT] = 2;
    first[MARKER_X] = 1024;
    first[MARKER_Y] = 540;

    EXPECT_THAT(boxes(), IsEmpty());
}

// The frame begins 140.8 points left of the picture and is 213 wide. Rounded down, it would end one point too early.
TEST_F(MarkersPlan, PlaceLeftOfThePictureIsRoundedTowardsIt)
{
    const cine_marker_picture picture = {1024, 682, 0, 53, 1024, 576};
    first[MARKER_COLOUR] = MARKER_BLUE;
    first[MARKER_WIDTH] = 400;
    first[MARKER_HEIGHT] = 400;
    first[MARKER_X] = -1024;

    EXPECT_THAT(places(picture),
                UnorderedElementsAre(Rectangle{0, 233, 74, 2}, Rectangle{0, 446, 74, 2}, Rectangle{72, 233, 2, 215}));
}

// 100 x 100 points with 0.01 : 9.99 are less than one point wide.
TEST_F(MarkersPlan, VeryNarrowRatioLeavesAFrameOfOnePoint)
{
    second[MARKER_COLOUR] = MARKER_GRAY;
    second[MARKER_SIZE_BY] = MARKER_AREA_RATIO;
    second[MARKER_AREA] = MARKER_OF_1;
    second[MARKER_RATIO] = MARKER_CUSTOM;
    second[MARKER_WIDE] = 1;
    second[MARKER_HIGH] = 999;

    EXPECT_THAT(places(), Contains(Rectangle{638, 444, 4, 70}));
    EXPECT_THAT(colors(), ElementsAre(MARKER_GRAY));
}

TEST_F(MarkersPlan, VeryWideRatioLeavesAFrameOfOnePoint)
{
    second[MARKER_COLOUR] = MARKER_GRAY;
    second[MARKER_SIZE_BY] = MARKER_AREA_RATIO;
    second[MARKER_AREA] = MARKER_OF_1;
    second[MARKER_RATIO] = MARKER_CUSTOM;
    second[MARKER_WIDE] = 999;
    second[MARKER_HIGH] = 1;

    EXPECT_THAT(places(), Contains(Rectangle{604, 478, 70, 4}));
}

// 108 wide with 0.10 : 1.00 would be 1080 high, more than the 1074 of the first frame.
TEST_F(MarkersPlan, RatioNeverMakesAFrameHigherThanItsArea)
{
    first[MARKER_WIDTH] = 108;
    first[MARKER_HEIGHT] = 1074;
    second[MARKER_COLOUR] = MARKER_YELLOW;
    second[MARKER_SIZE_BY] = MARKER_AREA_RATIO;
    second[MARKER_AREA] = MARKER_OF_1;
    second[MARKER_RATIO] = MARKER_CUSTOM;
    second[MARKER_WIDE] = 10;
    second[MARKER_HIGH] = 100;

    EXPECT_THAT(places(), UnorderedElementsAre(Rectangle{602, 120, 76, 4}, Rectangle{602, 836, 76, 4},
                                               Rectangle{602, 120, 4, 720}, Rectangle{674, 120, 4, 720}));
}

TEST_F(MarkersPlan, FrameCanTakeSizeAndPlaceFromAnotherThatIsOff)
{
    second[MARKER_COLOUR] = MARKER_OFF;
    second[MARKER_WIDTH] = 600;
    second[MARKER_HEIGHT] = 300;
    second[MARKER_X] = 300;
    second[MARKER_Y] = 150;
    third[MARKER_COLOUR] = MARKER_RED;
    third[MARKER_SIZE_BY] = MARKER_AREA_MAGNIFIED;
    third[MARKER_AREA] = MARKER_OF_2;
    third[MARKER_MAGNIFICATION] = 100;
    third[MARKER_PLACE_BY] = MARKER_ON_2;

    EXPECT_THAT(places(), UnorderedElementsAre(Rectangle{638, 278, 404, 4}, Rectangle{638, 478, 404, 4},
                                               Rectangle{638, 278, 4, 204}, Rectangle{1038, 278, 4, 204}));
}

// ---- all markers at once ----

TEST_F(MarkersPlan, TheListHasRoomForAllMarkersAtOnce)
{
    switch_everything_on();

    EXPECT_EQ(boxes().size(), MARKER_BOXES);
}

TEST_F(MarkersPlan, MasksLieUnderTheLinesAndTheFirstFrameOnTop)
{
    switch_everything_on();

    EXPECT_THAT(colors(), ElementsAre(MARKER_MASK_75, MARKER_RED, MARKER_BLUE, MARKER_GRAY, MARKER_GREEN, MARKER_WHITE,
                                      MARKER_BLACK, MARKER_BLUE, MARKER_YELLOW));
}

TEST_F(MarkersPlan, NoRectangleLeavesThePictureOrIsEmpty)
{
    switch_everything_on();

    EXPECT_THAT(places(), Each(Truly([](const Rectangle &r) {
        return r.w > 0 && r.h > 0 && r.x >= 0 && r.y >= 120 && r.x + r.w <= 1280 && r.y + r.h <= 840;
    })));
}

// ---- the settings file can hold anything ----

struct Limits {
    const char *name;
    uint32_t setting;
    int least, most, start;
};

static const Limits common_limits[] = {
    {"Show", MARKERS_SHOW, 0, 3, 3},
    {"Center", MARKERS_CENTER, 0, MARKER_WHITE, 0},
    {"CenterType", MARKERS_CENTER_TYPE, 0, MARKER_DOT_2, MARKER_CROSS_1},
    {"Horizontal", MARKERS_HORIZONTAL, 0, MARKER_WHITE, 0},
    {"Vertical", MARKERS_VERTICAL, 0, MARKER_WHITE, 0},
    {"Grid", MARKERS_GRID, 0, MARKER_WHITE, 0},
    {"Aspect", MARKERS_ASPECT, 0, MARKER_MASK_25, 0},
    {"Ratio", MARKERS_RATIO, 0, MARKER_CUSTOM, MARKER_239},
    {"RatioWide", MARKERS_WIDE, 1, 999, 100},
    {"RatioHigh", MARKERS_HIGH, 1, 999, 100},
    {"SafeArea", MARKERS_SAFE, 0, MARKER_MASK_25, 0},
    {"SafeAreaBasis", MARKERS_BASIS, 0, 1, 0},
    {"SafeAreaPercent", MARKERS_PERCENT, 0, MARKER_AREA_95, MARKER_SIDE_95},
};

static const Limits frame_limits[] = {
    {"Color", MARKER_COLOUR, 0, MARKER_WHITE, 0},
    {"SizeBy", MARKER_SIZE_BY, 0, MARKER_AREA_MAGNIFIED, MARKER_PIXEL},
    {"Magnification", MARKER_MAGNIFICATION, 50, 150, 95},
    {"Ratio", MARKER_RATIO, 0, MARKER_CUSTOM, MARKER_239},
    {"RatioWide", MARKER_WIDE, 1, 999, 100},
    {"RatioHigh", MARKER_HIGH, 1, 999, 100},
    {"X", MARKER_X, -1024, 1024, 0},
    {"Y", MARKER_Y, -540, 540, 0},
    {"Left", MARKER_LEFT, 0, 2048, 0},
    {"Top", MARKER_TOP, 0, 1080, 0},
};

// These differ: the third frame starts larger, and a frame can count from those before it.
static const Limits first_frame_limits[] = {
    {"Area", MARKER_AREA, 0, MARKER_WHOLE, MARKER_WHOLE},
    {"PlaceBy", MARKER_PLACE_BY, 0, MARKER_UPPER_LEFT, MARKER_CENTER},
    {"Width", MARKER_WIDTH, 2, 2048, 100},
    {"Height", MARKER_HEIGHT, 2, 1080, 100},
};
static const Limits second_frame_limits[] = {
    {"Area", MARKER_AREA, 0, MARKER_OF_1, MARKER_WHOLE},
    {"PlaceBy", MARKER_PLACE_BY, 0, MARKER_ON_1, MARKER_CENTER},
    {"Width", MARKER_WIDTH, 2, 2048, 100},
    {"Height", MARKER_HEIGHT, 2, 1080, 100},
};
static const Limits third_frame_limits[] = {
    {"Area", MARKER_AREA, 0, MARKER_OF_2, MARKER_WHOLE},
    {"PlaceBy", MARKER_PLACE_BY, 0, MARKER_ON_2, MARKER_CENTER},
    {"Width", MARKER_WIDTH, 2, 2048, 1000},
    {"Height", MARKER_HEIGHT, 2, 1080, 1000},
};

// Gives a setting a value, repairs all of them, and looks at what became of it.
class SettingFromFile : public MarkersPlan {
protected:
    uint32_t repaired = 0;

    int after_repair(int &setting, int value)
    {
        setting = value;
        repaired = cine_markers_plan_repair(&settings);
        return setting;
    }

    void expect_limits(int &setting, const Limits &limits)
    {
        EXPECT_EQ(after_repair(setting, limits.least - 1), limits.start);
        EXPECT_EQ(repaired, 1u);
        EXPECT_EQ(after_repair(setting, limits.most + 1), limits.start);
        EXPECT_EQ(repaired, 1u);
        EXPECT_EQ(after_repair(setting, limits.least), limits.least);
        EXPECT_EQ(repaired, 0u);
        EXPECT_EQ(after_repair(setting, limits.most), limits.most);
        EXPECT_EQ(repaired, 0u);
    }
};

class CommonSetting : public SettingFromFile, public testing::WithParamInterface<Limits> {};
INSTANTIATE_TEST_SUITE_P(Of, CommonSetting, ValuesIn(common_limits), CaseName{});

TEST_P(CommonSetting, OnlyAValueOutsideItsLimitsBecomesTheStartValue)
{
    expect_limits(common[GetParam().setting], GetParam());
}

class AnyFrame : public SettingFromFile, public testing::WithParamInterface<std::tuple<uint32_t, Limits>> {};
INSTANTIATE_TEST_SUITE_P(Of, AnyFrame, testing::Combine(Range(0u, MARKER_USERS), ValuesIn(frame_limits)),
    [](const auto &info) {
        return "Frame" + std::to_string(std::get<0>(info.param) + 1) + std::get<1>(info.param).name;
    });

TEST_P(AnyFrame, OnlyAValueOutsideItsLimitsBecomesTheStartValue)
{
    const auto &[frame, limits] = GetParam();

    expect_limits(settings.user[frame][limits.setting], limits);
}

class FirstFrame : public SettingFromFile, public testing::WithParamInterface<Limits> {};
INSTANTIATE_TEST_SUITE_P(Of, FirstFrame, ValuesIn(first_frame_limits), CaseName{});

TEST_P(FirstFrame, CountsOnlyFromTheWholePicture)
{
    expect_limits(first[GetParam().setting], GetParam());
}

class SecondFrame : public SettingFromFile, public testing::WithParamInterface<Limits> {};
INSTANTIATE_TEST_SUITE_P(Of, SecondFrame, ValuesIn(second_frame_limits), CaseName{});

TEST_P(SecondFrame, CanAlsoCountFromTheFirst)
{
    expect_limits(second[GetParam().setting], GetParam());
}

class ThirdFrame : public SettingFromFile, public testing::WithParamInterface<Limits> {};
INSTANTIATE_TEST_SUITE_P(Of, ThirdFrame, ValuesIn(third_frame_limits), CaseName{});

TEST_P(ThirdFrame, CanCountFromBothOthersAndStartsLarger)
{
    expect_limits(third[GetParam().setting], GetParam());
}

TEST_F(SettingFromFile, StartValuesNeedNoRepair)
{
    EXPECT_EQ(cine_markers_plan_repair(&settings), 0u);
}

// Only an even size has a middle. An odd one is no fault.
TEST_F(SettingFromFile, OddSizeBecomesEven)
{
    EXPECT_EQ(after_repair(first[MARKER_WIDTH], 3), 2);
    EXPECT_EQ(after_repair(second[MARKER_HEIGHT], 1079), 1078);
    EXPECT_EQ(repaired, 0u);
}
