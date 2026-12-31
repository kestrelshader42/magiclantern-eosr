// False color on the page Cine: what its settings ask for, when Magic Lantern's own false color rests, and the names of the colors
// at the upper left of the picture.
// How to run it: README.md
// FROM: cine_page.c cine_page_rows.c fake_cine_page.c fake_magic_lantern.c cine_menu_settings.c cine_memory.c cine_testkit_log.c cine_crc.c
// FROM: cine_waveform.c cine_waveform_driver.c cine_waveform_layer_driver.c cine_waveform_program.c cine_waveform_open_driver.c cine_waveform_plan.c cine_scale.c cine_trace.c
// FROM: cine_drawn.c cine_cie.c cine_false_color.c cine_level_ranges_driver.c cine_markers.c cine_markers_plan.c
#include "fake_cine_page.h"

using testing::Values;
using testing::WithParamInterface;

class FalseColor : public CinePage {
protected:
    static void set(const Rows &rows) { choose(rows, "False Color"); }
};

TEST_F(FalseColor, IsAskedForWithDisplaysAndLevels)
{
    set({{"Show on", 3}, {"Levels", CINE_LEVELS_PQ}});

    tick();

    EXPECT_EQ(ml_wants.colours, 3u);
    EXPECT_EQ(ml_wants.levels, uint32_t(CINE_LEVELS_PQ));
}

TEST_F(FalseColor, IsAskedForAlsoOverPhotos)
{
    set({{"Show on", 2}, {"Photo mode", 1}});

    tick();

    EXPECT_EQ(ml_wants.colours, 2u | CINE_IN_PHOTOS);
}

TEST_F(FalseColor, IsOffWithAutomaticLevelsWhenTheFileIsDamaged)
{
    set({{"Show on", 9}, {"Levels", -1}});

    tick();

    EXPECT_EQ(ml_wants.colours, 0u);
    EXPECT_EQ(ml_wants.levels, uint32_t(CINE_LEVELS_AUTO));
}

// ---- Magic Lantern's own false color ----

constexpr int RESTS = 0, AS_THE_USER_HAS_SET_IT = -1;

struct Mode {
    const char *name;
    int movie, show_on, photo_mode;
    int own, row_hidden;
};

class OwnFalseColor : public FalseColor, public WithParamInterface<Mode> {};

INSTANTIATE_TEST_SUITE_P(In, OwnFalseColor, Values(
    Mode{"AMovie", 1, 0, 0, RESTS, 1}, Mode{"AMovieWithOurs", 1, 1, 0, RESTS, 1},
    Mode{"PhotoMode", 0, 3, 0, AS_THE_USER_HAS_SET_IT, 0}, Mode{"PhotoModeWithOurs", 0, 2, 1, RESTS, 1},
    Mode{"PhotoModeWithOursSwitchedOff", 0, 0, 1, AS_THE_USER_HAS_SET_IT, 0}), CaseName{});

TEST_P(OwnFalseColor, RestsWhereThePageCineHasIts)
{
    ml.movie = GetParam().movie;
    set({{"Show on", GetParam().show_on}, {"Photo mode", GetParam().photo_mode}});

    tick();

    EXPECT_EQ(own_tools().false_color, GetParam().own);
    EXPECT_EQ(ml_row_hidden("False color"), GetParam().row_hidden);
}

TEST_F(FalseColor, OverPhotosLeavesMagicLanternsHistogram)
{
    ml.movie = 0;
    set({{"Show on", 2}, {"Photo mode", 1}});

    tick();

    EXPECT_EQ(ml_row_hidden("Histogram"), 0);
    EXPECT_EQ(own_tools().histogram, AS_THE_USER_HAS_SET_IT);
}

TEST_F(FalseColor, HidesTheOldRowAgainInTheNextMovie)
{
    ml.movie = 0;
    tick();
    ml.movie = 1;

    tick();

    EXPECT_EQ(ml_row_hidden("False color"), 1);
}

// ---- the names of the colors ----

constexpr uint32_t NAMES = CINE_FALSE_RANGES;
constexpr int DRAWN_AGAIN_AFTER = 500;  // ms: something can have cleared them meanwhile

class ColorKey : public FalseColor {
protected:
    ColorKey()
    {
        cine_false_color.shown = 1;
        tick();
    }
};

TEST_F(FalseColor, HasNoNamesWhileNoColorIsSeen)
{
    pass_time(2000);

    EXPECT_EQ(ml.prints, 0u);
    EXPECT_EQ(ml.fills, 0u);
}

TEST_F(ColorKey, HasEachNameOnItsColor)
{
    EXPECT_EQ(ml.prints, NAMES);
    EXPECT_EQ(ml.fills, NAMES);
    EXPECT_STREQ(ml.printed[0], "Clip ");
    EXPECT_EQ(ml.fill_colour, color_of_first_range + CINE_RED);
}

TEST_F(ColorKey, IsNotDrawnAtEachTick)
{
    pass_time(DRAWN_AGAIN_AFTER - 20);

    EXPECT_EQ(ml.prints, NAMES);
}

TEST_F(ColorKey, IsDrawnAgainFromTimeToTime)
{
    pass_time(DRAWN_AGAIN_AFTER);

    EXPECT_EQ(ml.prints, 2 * NAMES);
}

TEST_F(ColorKey, IsNotDrawnOverMagicLanternsMenu)
{
    ml.menu_open = 1;

    pass_time(1200);

    EXPECT_EQ(ml.prints, NAMES);
}

TEST_F(ColorKey, IsDrawnAtOnceWhenTheMenuIsClosed)
{
    ml.menu_open = 1;
    pass_time(1200);
    ml.menu_open = 0;

    tick();

    EXPECT_EQ(ml.prints, 2 * NAMES);
}

TEST_F(ColorKey, IsDrawnInPhotoModeToo)
{
    ml.movie = 0;

    pass_time(DRAWN_AGAIN_AFTER);

    EXPECT_EQ(ml.prints, 2 * NAMES);
}

TEST_F(ColorKey, IsTakenAwayOnceWhenItIsSwitchedOff)
{
    set({{"Color Key", 0}});

    pass_time(2000);

    EXPECT_EQ(ml.fills, NAMES + 1);
    EXPECT_EQ(ml.fill_colour, color_of_nothing);
    EXPECT_EQ(ml.fill_x, 10);
}

TEST_F(ColorKey, IsTakenAwayWhileTheSelfTestRuns)
{
    cine_testkit_running = 1;

    pass_time(2000);

    EXPECT_EQ(ml.fills, NAMES + 1);
    EXPECT_EQ(ml.fill_colour, color_of_nothing);
}

// The layer does not belong to the live view then.
TEST_F(ColorKey, IsNotDrawnAgainWithoutALiveView)
{
    lv = 0;

    pass_time(2000);

    EXPECT_EQ(ml.fills, NAMES);
    EXPECT_EQ(ml.prints, NAMES);
}

TEST_F(ColorKey, IsNotTakenAwayWithoutALiveView)
{
    lv = 0;
    cine_false_color.shown = 0;

    pass_time(2000);

    EXPECT_EQ(ml.fills, NAMES);
}

TEST_F(ColorKey, IsTakenAwayWhenTheLiveViewIsBackWithoutColors)
{
    lv = 0;
    cine_false_color.shown = 0;
    tick();
    lv = 1;

    tick();

    EXPECT_EQ(ml.fills, NAMES + 1);
    EXPECT_EQ(ml.fill_colour, color_of_nothing);
}
