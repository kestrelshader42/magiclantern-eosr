// Each swatch in the false color key should match the color painted on the picture.
// Adding the key must leave the recording frame and the fallback color alone.
// How to run it: README.md
// FROM: door_ml_bmp.c
#include <gtest/gtest.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

extern "C" {
int key_ends_palette();
uint32_t key_color(int range);
void picture_color(int range, int *y, int *cb, int *cr);
uint32_t recording_frame_color();
uint32_t first_missing_color();
uint32_t indexed2rgb(uint8_t index);
}

struct Swatch {
    const char *name;
    int range;
    uint32_t argb;
};

class FalseColorKey : public testing::TestWithParam<Swatch> {};

INSTANTIATE_TEST_SUITE_P(Exposure, FalseColorKey,
    testing::Values(Swatch{"Purple", 0, 0xffb200fe}, Swatch{"Blue", 1, 0xff0101ff},
                    Swatch{"Green", 2, 0xff01ff01}, Swatch{"Pink", 3, 0xffffb2b2},
                    Swatch{"Yellow", 4, 0xffffff01}, Swatch{"Red", 5, 0xffff0101}),
    [](const testing::TestParamInfo<Swatch> &info) { return info.param.name; });

// The display uses narrow range BT.709. Allow less than four levels for rounding in each channel.
static void expect_picture_color(uint32_t key, int range)
{
    int luma, blue, red;
    picture_color(range, &luma, &blue, &red);
    const double y = 1.1644 * (luma - 16), cb = blue - 128, cr = red - 128;
    const auto channel = [](double value) { return std::clamp(value, 0.0, 255.0); };
    EXPECT_EQ(key >> 24, 255u);
    EXPECT_LT(std::abs(((key >> 16) & 255) - channel(y + 1.7927 * cr)), 4);
    EXPECT_LT(std::abs(((key >> 8) & 255) - channel(y - 0.2132 * cb - 0.5329 * cr)), 4);
    EXPECT_LT(std::abs((key & 255) - channel(y + 2.1124 * cb)), 4);
}

TEST_P(FalseColorKey, OpaqueSwatchMatchesThePicture)
{
    const auto swatch = GetParam();

    const auto color = key_color(swatch.range);

    EXPECT_EQ(color, swatch.argb);
    expect_picture_color(color, swatch.range);
}

// The key occupies the end of the palette.
TEST(BitmapPalette, KeyEndsAtTheLastColor)
{
    EXPECT_TRUE(key_ends_palette());
}

TEST(BitmapPalette, RecordingFrameStaysRed)
{
    EXPECT_EQ(recording_frame_color(), 0xffea0001u);
}

TEST(BitmapPalette, MissingColorStillUsesEntryFour)
{
    const auto fallback = indexed2rgb(4);

    EXPECT_EQ(first_missing_color(), fallback);
}
