// The Cine tab has a waveform icon. Its two axes should be solid with clear space above and below.
// How to run it: README.md
// FROM: door_ml_ico.c
#include <gtest/gtest.h>
#include <string>

extern "C" {
int cine_is_last_icon();
int cine_character();
int cine_offset_points_to_icon();
int icon_width();
int icon_height();
int display_width();
int icon_pixel(int x, int y);
}

static std::string first_difference(int left, int top, int width, int height, bool ink)
{
    for (int y = top; y < top + height; ++y)
        for (int x = left; x < left + width; ++x)
            if (icon_pixel(x, y) != ink)
                return "Pixel (" + std::to_string(x) + ", " + std::to_string(y) + ")";
    return "";
}

// The menu must find the bitmap and reserve enough space for it.
TEST(CineIcon, LastCharacterSelectsTheCineBitmap)
{
    EXPECT_TRUE(cine_is_last_icon());
    EXPECT_EQ(cine_character(), 's');
    EXPECT_TRUE(cine_offset_points_to_icon());
}

TEST(CineIcon, MenuShowsAllFortyColumns)
{
    EXPECT_EQ(icon_width(), 40);
    EXPECT_EQ(icon_height(), 34);
    EXPECT_EQ(display_width(), 40);
}

// Pixel positions count from the top left.
TEST(CineIcon, BothAxesAreTwoPixelsThick)
{
    EXPECT_EQ(first_difference(5, 5, 2, 24, true), "");
    EXPECT_EQ(first_difference(5, 27, 30, 2, true), "");
}

TEST(CineIcon, FiveBlankRowsAboveAndBelow)
{
    EXPECT_EQ(first_difference(0, 0, 40, 5, false), "");
    EXPECT_EQ(first_difference(0, 29, 40, 5, false), "");
}
