// Cine can show or hide the vectorscope and magnify a color for one picture.
// The user's own visibility and gain must survive those choices.
// How to run it: README.md
// FROM: door_ml_vectorscope.c
#include <gtest/gtest.h>
#include <cstdint>

#include "case_name.h"

extern "C" {
void prepare_screen();
int screen_has_ink();
int screen_locks();
void vectorscope_request_draw(int show);
int vectorscope_should_draw();
void vectorscope_start();
void vectorscope_redraw();
void vectorscope_addpixel(uint8_t y, int8_t u, int8_t v);
void page_visibility(int show);
void page_gain(int gain);
void user_gain(int gain);
int saved_gain();
int count_points(int *right, int *down);
int red_at_right(int distance);
}

constexpr int follow_user = -1;
// The page controls the screen while the menu keeps the user's setting.
struct Visibility {
    const char *name;
    int user;
    int page;
    int visible;
};

class VectorscopeVisibility : public testing::TestWithParam<Visibility> {};

INSTANTIATE_TEST_SUITE_P(Cine, VectorscopeVisibility,
    testing::Values(Visibility{"FollowOff", 0, follow_user, 0}, Visibility{"FollowOn", 1, follow_user, 1},
                    Visibility{"KeepHidden", 0, 0, 0}, Visibility{"Hide", 1, 0, 0},
                    Visibility{"Show", 0, 1, 1}, Visibility{"KeepVisible", 1, 1, 1}), CaseName{});

TEST_P(VectorscopeVisibility, ScreenFollowsPageAndMenuKeepsUserChoice)
{
    prepare_screen();
    vectorscope_request_draw(GetParam().user);
    page_visibility(GetParam().page);
    vectorscope_start();

    vectorscope_redraw();

    EXPECT_EQ(screen_has_ink(), GetParam().visible);
    EXPECT_EQ(screen_locks(), 0);
    EXPECT_EQ(vectorscope_should_draw(), GetParam().user);
}

// Each step doubles the distance from the centre. Magnification can add a pixel in either direction.
struct Gain {
    const char *name;
    int user;
    int page;
    int nearest;
    int farthest;
};

class VectorscopeGain : public testing::TestWithParam<Gain> {};

INSTANTIATE_TEST_SUITE_P(Cine, VectorscopeGain,
    testing::Values(Gain{"FollowNormal", 0, follow_user, 20, 20}, Gain{"FollowDouble", 1, follow_user, 40, 41},
                    Gain{"FollowQuadruple", 2, follow_user, 80, 81},
                    Gain{"NormalToNormal", 0, 0, 20, 20}, Gain{"NormalToDouble", 0, 1, 40, 41},
                    Gain{"NormalToQuadruple", 0, 2, 80, 81}, Gain{"DoubleToNormal", 1, 0, 20, 20},
                    Gain{"DoubleToDouble", 1, 1, 40, 41}, Gain{"DoubleToQuadruple", 1, 2, 80, 81},
                    Gain{"QuadrupleToNormal", 2, 0, 20, 20}, Gain{"QuadrupleToDouble", 2, 1, 40, 41},
                    Gain{"QuadrupleToQuadruple", 2, 2, 80, 81}), CaseName{});

TEST_P(VectorscopeGain, WeakColorMovesRightWithoutChangingSavedGain)
{
    const auto gain = GetParam();
    user_gain(gain.user);
    page_gain(gain.page);
    vectorscope_start();

    vectorscope_addpixel(128, 20, 0);

    int right = 0, down = 0;
    ASSERT_EQ(count_points(&right, &down), 1);
    EXPECT_GE(right, gain.nearest);
    EXPECT_LE(right, gain.farthest);
    EXPECT_GE(down, 0);
    EXPECT_LE(down, 1);
    EXPECT_EQ(saved_gain(), gain.user);
}

TEST(Vectorscope, NewPictureClearsOldPointsAndUsesTheNewGain)
{
    user_gain(0);
    vectorscope_start();
    vectorscope_addpixel(128, 20, 0);
    page_gain(2);

    vectorscope_start();
    vectorscope_addpixel(128, 20, 0);

    int right = 0, down = 0;
    ASSERT_EQ(count_points(&right, &down), 1);
    EXPECT_GE(right, 80);
    EXPECT_LE(right, 81);
    EXPECT_EQ(saved_gain(), 0);
}

TEST(Vectorscope, StrongColorLeavesFourRedMarksAtTheRightEdge)
{
    user_gain(2);
    vectorscope_start();

    vectorscope_addpixel(128, 100, 0);

    EXPECT_TRUE(red_at_right(124));
    EXPECT_TRUE(red_at_right(125));
    EXPECT_TRUE(red_at_right(126));
    EXPECT_TRUE(red_at_right(127));
}
