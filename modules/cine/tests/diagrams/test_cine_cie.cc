// The CIE diagram: where a color of the picture lies in it, which pictures it cannot show, how points are counted, and the outlines.
// How to run it: README.md
// FROM: cine_cie.c
#include <gmock/gmock.h>
#include <algorithm>
#include <vector>

#include "case_name.h"

extern "C" {
#include "cine_waveform.h"
}

using testing::Contains;
using testing::Each;
using testing::Values;

constexpr uint32_t SIDE = CINE_CIE_SIDE;
constexpr uint32_t POINTS = 115200;
enum { BT_709, BT_601, BT_2020, CINEMA_GAMUT, NO_MATRIX };
enum { SRGB, ADOBE_RGB, NO_CURVE = 6 };
enum { ALL_CODES = 3, FROM_64_TO_940 = 5, NO_RANGE = 6 };

static struct cine_picture picture_of(uint32_t matrix, uint32_t curve, uint32_t range)
{
    struct cine_picture picture = {};
    picture.known = 1;
    picture.matrix = matrix;
    picture.curve = curve;
    picture.range = range;
    return picture;
}

static uint32_t is_possible(const struct cine_picture &picture, uint32_t points = POINTS) { return cine_counted_cie_begin(&picture, points); }

// ---- the place of a color ----

struct Color {
    const char *name;
    uint32_t matrix, curve, range;
    uint32_t luma, cb, cr;  // codes of 10 bits
    double x, y;            // in CIE 1931
};

class ColorOfThePicture : public testing::TestWithParam<Color> {};

INSTANTIATE_TEST_SUITE_P(Is, ColorOfThePicture, Values(
    Color{"White", BT_709, SRGB, ALL_CODES, 1023, 512, 512, 0.3127, 0.3290},
    Color{"Red709", BT_709, SRGB, ALL_CODES, 217, 395, 1023, 0.64, 0.33},
    Color{"Green709", BT_709, SRGB, ALL_CODES, 732, 118, 47, 0.30, 0.60},
    Color{"Blue709", BT_709, SRGB, ALL_CODES, 74, 1023, 465, 0.15, 0.06},
    Color{"Red709From64To940", BT_709, SRGB, FROM_64_TO_940, 250, 409, 960, 0.64, 0.33},
    Color{"GrayOf601", BT_601, SRGB, ALL_CODES, 500, 512, 512, 0.3127, 0.3290},
    Color{"GrayOfAdobeRgb", BT_709, ADOBE_RGB, ALL_CODES, 500, 512, 512, 0.3127, 0.3290},
    Color{"Red2020InPq", BT_2020, CINE_CURVE_PQ, ALL_CODES, 269, 369, 1023, 0.708, 0.292},
    Color{"GrayInPq", BT_2020, CINE_CURVE_PQ, ALL_CODES, 520, 512, 512, 0.3127, 0.3290},
    Color{"GrayInCanonLog", BT_2020, CINE_CURVE_LOG, ALL_CODES, 400, 512, 512, 0.3127, 0.3290},
    Color{"GrayInCanonLog3", CINEMA_GAMUT, CINE_CURVE_LOG_3, ALL_CODES, 400, 512, 512, 0.3127, 0.3290}), CaseName{});

TEST_P(ColorOfThePicture, HasItsPlace)
{
    const Color &color = GetParam();
    ASSERT_EQ(is_possible(picture_of(color.matrix, color.curve, color.range)), 1u);
    int32_t place[2];

    EXPECT_EQ(cine_counted_cie_cell_find(color.luma, color.cb, color.cr, place), 1u);

    EXPECT_NEAR(place[0], 8 + 280 * color.x, 1.6);
    EXPECT_NEAR(place[1], 247 - 280 * color.y, 1.6);
}

struct Dark {
    const char *name;
    uint32_t range;
    uint32_t luma;
};

class DarkPoint : public testing::TestWithParam<Dark> {};

// The noise decides its color.
INSTANTIATE_TEST_SUITE_P(Is, DarkPoint, Values(Dark{"Black", ALL_CODES, 0}, Dark{"NearlyBlack", ALL_CODES, 60}, Dark{"BlackAt64", FROM_64_TO_940, 64}),
    CaseName{});

TEST_P(DarkPoint, HasNoPlace)
{
    ASSERT_EQ(is_possible(picture_of(BT_709, SRGB, GetParam().range)), 1u);
    int32_t place[2];

    EXPECT_EQ(cine_counted_cie_cell_find(GetParam().luma, 512, 512, place), 0u);
}

// ---- pictures that it cannot show ----

struct Unknown {
    const char *name;
    uint32_t matrix, curve, range;
};

class UnknownColors : public testing::TestWithParam<Unknown> {};

INSTANTIATE_TEST_SUITE_P(By, UnknownColors, Values(
    Unknown{"Hlg", BT_2020, CINE_CURVE_HLG, ALL_CODES}, Unknown{"Curve", BT_709, NO_CURVE, ALL_CODES}, Unknown{"Matrix", NO_MATRIX, SRGB, ALL_CODES},
    Unknown{"Range", BT_709, SRGB, NO_RANGE}), CaseName{});

TEST_P(UnknownColors, HaveNoDiagram) { EXPECT_EQ(is_possible(picture_of(GetParam().matrix, GetParam().curve, GetParam().range)), 0u); }

TEST(NoDiagram, WithoutPoints) { EXPECT_EQ(is_possible(picture_of(BT_709, SRGB, ALL_CODES), 0), 0u); }

TEST(NoDiagram, WhenNothingIsKnownAboutThePicture)
{
    struct cine_picture picture = picture_of(BT_709, SRGB, ALL_CODES);
    picture.known = 0;

    EXPECT_EQ(is_possible(picture), 0u);
}

// ---- counting ----

// Two points in a word: Cb, Y, Cr, Y from the lowest byte on, the colors as signed bytes.
constexpr uint32_t RED = 0x367F36E3;
constexpr uint32_t BLACK = 0x00000000;
constexpr uint32_t BLUE_OF_CINEMA_GAMUT = 0x30F53070;  // y is below 0 there: no cell

class Counted : public testing::Test {
protected:
    std::vector<uint8_t> counts = std::vector<uint8_t>(SIDE * SIDE);

    void count(uint32_t two_points, uint32_t pairs, const struct cine_picture &picture = picture_of(BT_709, SRGB, ALL_CODES))
    {
        ASSERT_EQ(is_possible(picture), 1u);
        const std::vector<uint32_t> line(pairs, two_points);
        cine_counted_cie_line_count(line.data(), pairs, counts.data());
    }
};

TEST_F(Counted, PairOfPointsIsOneAtItsPlace)
{
    count(RED, 3);

    const auto most = std::max_element(counts.begin(), counts.end());
    EXPECT_EQ(*most, 3);
    EXPECT_NEAR((most - counts.begin()) % SIDE, 8 + 280 * 0.64, 1.6);
    EXPECT_NEAR((most - counts.begin()) / SIDE, 247 - 280 * 0.33, 1.6);
}

TEST_F(Counted, CountStopsAt255)
{
    count(RED, 300);

    EXPECT_THAT(counts, Contains(255).Times(1));
}

TEST_F(Counted, DarkPointsAreLeftOut)
{
    count(BLACK, 3);

    EXPECT_THAT(counts, Each(0));
}

TEST_F(Counted, ColorBesideTheDiagramIsLeftOut)
{
    count(BLUE_OF_CINEMA_GAMUT, 3, picture_of(CINEMA_GAMUT, CINE_CURVE_LOG_3, ALL_CODES));

    int32_t place[2];
    ASSERT_EQ(cine_counted_cie_cell_find(192, 960, 468, place), 1u);
    EXPECT_GE(place[1], int32_t(SIDE));
    EXPECT_THAT(counts, Each(0));
}

// ---- the finished diagram ----

struct Bright {
    const char *name;
    uint32_t points;  // of the picture that are counted
    uint8_t count;
    uint8_t light;
};

class LightOfACount : public testing::TestWithParam<Bright> {};

// As bright as the unit of the camera makes a vectorscope, 254 at most, and never dark.
INSTANTIATE_TEST_SUITE_P(Of, LightOfACount, Values(Bright{"One", 115200, 1, 2}, Bright{"Hundred", 115200, 100, 239}, Bright{"TwoHundred", 115200, 200, 254},
    Bright{"OneInALargePicture", 1u << 22, 1, 1}), CaseName{});

TEST_P(LightOfACount, IsLikeThatOfTheUnit)
{
    std::vector<uint8_t> counts(SIDE * SIDE);
    counts[0] = GetParam().count;
    ASSERT_EQ(is_possible(picture_of(BT_709, SRGB, ALL_CODES), GetParam().points), 1u);

    cine_counted_cie_map_finish(counts.data());

    EXPECT_EQ(counts[0], GetParam().light);
}

struct Corner {
    const char *name;
    uint32_t x, y;
    uint32_t light;
};

class Outline : public testing::TestWithParam<Corner> {};

INSTANTIATE_TEST_SUITE_P(Of, Outline, Values(
    Corner{"Red709", 187, 155, CINE_SECOND}, Corner{"Green709", 92, 79, CINE_SECOND}, Corner{"Blue709", 50, 230, CINE_SECOND},
    Corner{"Red2020", 206, 165, CINE_SECOND}, Corner{"Green2020", 56, 24, CINE_SECOND}, Corner{"Blue2020", 45, 234, CINE_SECOND},
    Corner{"Wavelength520", 31, 13, 64}, Corner{"Wavelength700", 214, 173, 64}, Corner{"NoLineBetweenTheFigures", 196, 160, 0},
    Corner{"White", 96, 155, 0}), CaseName{});

TEST_P(Outline, IsDrawn)
{
    std::vector<uint8_t> counts(SIDE * SIDE);

    cine_counted_cie_map_finish(counts.data());

    EXPECT_EQ(counts[GetParam().y * SIDE + GetParam().x], GetParam().light);
}

TEST(Outlines, ColorOfThePictureStays)
{
    std::vector<uint8_t> counts(SIDE * SIDE);
    counts[155 * SIDE + 187] = 100;
    ASSERT_EQ(is_possible(picture_of(BT_709, SRGB, ALL_CODES)), 1u);

    cine_counted_cie_map_finish(counts.data());

    EXPECT_EQ(counts[155 * SIDE + 187], 239);
}
