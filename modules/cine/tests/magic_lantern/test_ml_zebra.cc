// Cine can take over Magic Lantern's diagrams without changing the user's settings.
// Check which diagrams count pixels and which ones appear on the screen.
// How to run it: README.md
// FROM: door_ml_zebra.c
#include <gtest/gtest.h>
#include <cstdlib>
#include <string>
#include <tuple>

extern "C" {
int has_overlay_row(const char *name);
void choose_waveform(int user, int page);
void choose_size(int user, int page);
void choose_false_color(int user, int page);
void choose_histogram(int user, int page);
void choose_vectorscope(int user, int page);
int save_preset();
void load_preset(int bits);
int user_waveform();
int user_size();
int page_waveform();
int page_false_color();
int waveform_fullscreen();
int waveform_factor();
int histogram_or_small_waveform_enabled();
void prepare_live_view();
void prepare_playback();
void clear_previous_picture();
void draw_histogram_and_waveform(int allow_play);
int histogram_pixels();
int waveform_pixels();
extern int falsecolor_draw, lv, overlay_menu_open;
extern int scope_starts, scope_points, scope_draws, histograms_drawn, frames;

[[noreturn]] void unexpected_call(const char *name)
{
    ADD_FAILURE() << "Unexpected camera call while drawing overlays: " << name;
    std::exit(EXIT_FAILURE);
}
}

using testing::Values;
constexpr int follow_user = -1;

// Cine finds the original rows by name. Presets belong to the user.
TEST(OverlayMenu, CineCanFindAllThreeRows)
{
    EXPECT_TRUE(has_overlay_row("False color"));
    EXPECT_TRUE(has_overlay_row("Histogram"));
    EXPECT_TRUE(has_overlay_row("Waveform"));
}

constexpr int waveform_bit = 1 << 4, false_color_bit = 1 << 5, vectorscope_bit = 1 << 13;

TEST(OverlayMenu, PresetSavesUserChoicesWhileCineShowsTheOpposite)
{
    choose_waveform(0, 1);
    choose_false_color(1, 0);

    const int preset = save_preset();

    EXPECT_EQ(preset & waveform_bit, 0);
    EXPECT_EQ(preset & false_color_bit, false_color_bit);
    EXPECT_EQ(preset & vectorscope_bit, 0);
}

TEST(OverlayMenu, LoadingPresetChangesOnlyUserChoices)
{
    choose_waveform(0, 1);
    choose_false_color(1, 0);

    load_preset(waveform_bit);

    EXPECT_EQ(user_waveform(), 1);
    EXPECT_EQ(falsecolor_draw, 0);
    EXPECT_EQ(page_waveform(), 1);
    EXPECT_EQ(page_false_color(), 0);
}

struct Choice {
    const char *name;
    int user;
    int page;
    bool visible;
};

static const auto choices = Values(
    Choice{"FollowOff", 0, follow_user, false}, Choice{"FollowOn", 1, follow_user, true},
    Choice{"KeepHidden", 0, 0, false}, Choice{"Hide", 1, 0, false},
    Choice{"Show", 0, 1, true}, Choice{"KeepVisible", 1, 1, true});

// Visibility and size can be taken over independently.
struct Size {
    const char *name;
    int user;
    int page;
    int factor;
    bool small;
    bool full;

    void expect_space(bool visible) const
    {
        EXPECT_EQ(histogram_or_small_waveform_enabled(), visible && small);
        EXPECT_EQ(waveform_fullscreen(), visible && full);
        EXPECT_EQ(waveform_factor(), factor);
    }
};

using WaveformSettings = std::tuple<Choice, Size>;
class WaveformSize : public testing::TestWithParam<WaveformSettings> {};

static std::string waveform_case(const testing::TestParamInfo<WaveformSettings> &info)
{
    const auto &[choice, size] = info.param;
    return std::string(choice.name) + size.name;
}

INSTANTIATE_TEST_SUITE_P(Cine, WaveformSize,
    testing::Combine(choices, Values(
        Size{"FollowSmall", 0, follow_user, 1, true, false}, Size{"FollowLarge", 1, follow_user, 2, false, false},
        Size{"FollowFull", 2, follow_user, 4, false, true},
        Size{"SmallToSmall", 0, 0, 1, true, false}, Size{"SmallToLarge", 0, 1, 2, false, false},
        Size{"SmallToFull", 0, 2, 4, false, true}, Size{"LargeToSmall", 1, 0, 1, true, false},
        Size{"LargeToLarge", 1, 1, 2, false, false}, Size{"LargeToFull", 1, 2, 4, false, true},
        Size{"FullToSmall", 2, 0, 1, true, false}, Size{"FullToLarge", 2, 1, 2, false, false},
        Size{"FullToFull", 2, 2, 4, false, true})), waveform_case);

TEST_P(WaveformSize, PageChoosesScreenSpaceWithoutChangingSavedSettings)
{
    const auto &[choice, size] = GetParam();
    choose_waveform(choice.user, choice.page);

    choose_size(size.user, size.page);

    size.expect_space(choice.visible);
    EXPECT_EQ(user_waveform(), choice.user);
    EXPECT_EQ(user_size(), size.user);
}

// A redraw request always reaches the vectorscope. The vectorscope decides whether to show it.
class LiveView : public testing::Test {
protected:
    void SetUp() override { prepare_live_view(); }
    void draw()
    {
        clear_previous_picture();
        draw_histogram_and_waveform(0);
    }

    void expect_waveform(bool visible)
    {
        EXPECT_EQ(waveform_pixels() > 0, visible);
        EXPECT_EQ(frames > 0, visible);
    }

    void expect_scope(bool visible)
    {
        EXPECT_EQ(scope_starts > 0, visible);
        EXPECT_EQ(scope_points > 0, visible);
        EXPECT_EQ(scope_draws, 1);
    }

    void expect_histogram(bool visible)
    {
        EXPECT_EQ(histogram_pixels() > 0, visible);
        EXPECT_EQ(histograms_drawn > 0, visible);
    }
};

TEST_F(LiveView, AllDiagramsOffLeavesThePictureAlone)
{
    draw();

    expect_waveform(false);
    expect_scope(false);
    expect_histogram(false);
}

class Overlay : public LiveView, public testing::WithParamInterface<Choice> {};

INSTANTIATE_TEST_SUITE_P(Cine, Overlay, choices,
    [](const testing::TestParamInfo<Choice> &info) { return info.param.name; });

TEST_P(Overlay, OnlyWaveformCountsPixelsAndDrawsItsFrameWhenEnabled)
{
    choose_waveform(GetParam().user, GetParam().page);

    draw();

    expect_waveform(GetParam().visible);
    expect_scope(false);
    expect_histogram(false);
}

TEST_P(Overlay, OnlyVectorscopeReceivesPointsWhenEnabled)
{
    choose_vectorscope(GetParam().user, GetParam().page);

    draw();

    expect_waveform(false);
    expect_scope(GetParam().visible);
    expect_histogram(false);
}

TEST_P(Overlay, OnlyHistogramCountsAndDrawsWhenEnabled)
{
    choose_histogram(GetParam().user, GetParam().page);

    draw();

    expect_waveform(false);
    expect_scope(false);
    expect_histogram(GetParam().visible);
}

// Cine controls the histogram only in live view.
TEST_P(Overlay, LiveViewReservesSpaceForTheHistogramChosenByCine)
{
    choose_histogram(GetParam().user, GetParam().page);

    const int enabled = histogram_or_small_waveform_enabled();

    EXPECT_EQ(enabled, GetParam().visible);
}

TEST_P(Overlay, OutsideLiveViewTheUserChoosesTheHistogram)
{
    lv = 0;
    choose_histogram(GetParam().user, GetParam().page);

    const int enabled = histogram_or_small_waveform_enabled();

    EXPECT_EQ(enabled, GetParam().user);
}

// The menu and the full screen waveform need the space for themselves.
TEST_F(LiveView, OpenMenuStopsTheWaveform)
{
    choose_waveform(0, 1);
    overlay_menu_open = 1;

    draw();

    expect_waveform(false);
}

TEST_F(LiveView, ClosingTheMenuBringsBackTheWaveform)
{
    choose_waveform(0, 1);
    overlay_menu_open = 1;
    draw();
    overlay_menu_open = 0;

    draw();

    expect_waveform(true);
}

TEST_F(LiveView, SmallWaveformLeavesRoomForTheHistogram)
{
    choose_waveform(0, 1);
    choose_histogram(1, 1);

    draw();

    expect_waveform(true);
    expect_histogram(true);
}

TEST_F(LiveView, FullScreenWaveformHidesTheHistogram)
{
    choose_waveform(0, 1);
    choose_histogram(1, 1);
    draw();
    ASSERT_GT(histograms_drawn, 0);
    choose_size(0, 2);

    draw();

    EXPECT_GT(waveform_pixels(), 0);
    EXPECT_EQ(histograms_drawn, 0);
}

// Cine hides the histogram in live view only. A picture in playback keeps the user's own.
TEST(Playback, HistogramStillCountsWhenCineHidesTheLiveOne)
{
    prepare_playback();
    choose_histogram(1, 0);

    draw_histogram_and_waveform(1);

    ASSERT_EQ(histograms_drawn, 1);
    EXPECT_GT(histogram_pixels(), 0) << "The histogram was drawn without counting any pixels";
}
