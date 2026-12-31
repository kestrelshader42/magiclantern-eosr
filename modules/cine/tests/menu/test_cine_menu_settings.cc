// The settings behind the Canon-style menu and the quick row: which values can be chosen, what a damaged settings file
// does, the line of Select Line, the places of diagrams that a finger has moved, and the numbers of the markers.
// How to run it: README.md
// FROM: cine_menu_settings.c cine_markers_plan.c cine_waveform_plan.c
#include <gmock/gmock.h>
#include <string>
#include <vector>
#include "case_name.h"
#include "fake_cine_settings.h"

using testing::IsEmpty;
using testing::Values;
using testing::WithParamInterface;

class CineSettings : public testing::Test {
protected:
    static uint32_t changes() { return cine_settings_changes; }
};

// ---- the values of a list ----

// Each setting alone, with the others at 0. The first levels of the waveform can all be chosen with gain 4x only.
static std::vector<std::string> values_that_are_not_taken()
{
    std::vector<std::string> faults;
    for (uint32_t setting = 0; setting < CINE_SETTINGS; setting++) {
        settings[CINE_SET_WAVEFORM_GAIN] = CINE_GAIN_FOUR;
        for (uint32_t value = 0; value < cine_setting_choices_count(setting); value++) {
            cine_setting_choose(setting, value);
            if (cine_setting_read(setting) != value)
                faults.push_back("setting " + std::to_string(setting) + ", value " + std::to_string(value));
        }
        settings[setting] = 0;
    }
    return faults;
}

TEST_F(CineSettings, EachValueOfEachSettingCanBeChosen)
{
    EXPECT_THAT(values_that_are_not_taken(), IsEmpty());
}

// As many as there are lines in its list. With one too few the last line could never be chosen.
struct Count {
    const char *name;
    uint32_t setting, values;
};

class NumberOfValues : public testing::TestWithParam<Count> {};

INSTANTIATE_TEST_SUITE_P(Diagram, NumberOfValues, Values(
    Count{"RearScreen", CINE_SET_SCOPE_REAR, 2}, Count{"Viewfinder", CINE_SET_SCOPE_FINDER, 2},
    Count{"Opacity", CINE_SET_SCOPE_OPACITY, 6}, Count{"Kind", CINE_SET_SCOPE_KIND, 4},
    Count{"CanonHistogram", CINE_SET_CANON_HISTOGRAM, 2}, Count{"TraceAttack", CINE_SET_TRACE_ATTACK, 3},
    Count{"TracePersistence", CINE_SET_TRACE_PERSISTENCE, 3}), CaseName{});
INSTANTIATE_TEST_SUITE_P(Waveform, NumberOfValues, Values(
    Count{"Size", CINE_SET_WAVEFORM_SIZE, 3}, Count{"Side", CINE_SET_WAVEFORM_SIDE, 2},
    Count{"Type", CINE_SET_WAVEFORM_TYPE, 5}, Count{"Gain", CINE_SET_WAVEFORM_GAIN, 3},
    Count{"HdrScale", CINE_SET_WAVEFORM_HDR_SCALE, 2}, Count{"Level", CINE_SET_WAVEFORM_LEVEL, 7},
    Count{"Lines", CINE_SET_WAVEFORM_LINES, 4}, Count{"Scale", CINE_SET_WAVEFORM_SCALE, 2}), CaseName{});
INSTANTIATE_TEST_SUITE_P(Vectorscope, NumberOfValues, Values(
    Count{"Size", CINE_SET_VECTOR_SIZE, 3}, Count{"Side", CINE_SET_VECTOR_SIDE, 2},
    Count{"Type", CINE_SET_VECTOR_TYPE, 2}, Count{"Gain", CINE_SET_VECTOR_GAIN, 3},
    Count{"Lines", CINE_SET_VECTOR_LINES, 2}, Count{"Scale", CINE_SET_VECTOR_SCALE, 2}), CaseName{});
INSTANTIATE_TEST_SUITE_P(FalseColor, NumberOfValues, Values(
    Count{"Display", CINE_SET_FALSE_COLOR, 4}, Count{"Levels", CINE_SET_COLOUR_LEVELS, 4},
    Count{"Key", CINE_SET_COLOUR_KEY, 2}), CaseName{});
INSTANTIATE_TEST_SUITE_P(Use, NumberOfValues, Values(
    Count{"QuickButton", CINE_SET_QUICK_BUTTON, 4}, Count{"ButtonSwitches", CINE_SET_BUTTON_SWITCHES, 6},
    Count{"Tap", CINE_SET_SCOPE_TAP, 3}, Count{"QuickBar", CINE_SET_QUICK_BAR, 2},
    Count{"QuickHint", CINE_SET_QUICK_HINT, 2}, Count{"MenuColor", CINE_SET_MENU_COLOUR, 7}), CaseName{});
INSTANTIATE_TEST_SUITE_P(Marker, NumberOfValues, Values(
    Count{"Display", CINE_SET_MARKERS, 4}, Count{"Center", CINE_SET_MARKER_CENTER, 8},
    Count{"CenterType", CINE_SET_MARKER_CENTER_TYPE, 4}, Count{"Horizontal", CINE_SET_MARKER_HORIZONTAL, 8},
    Count{"Vertical", CINE_SET_MARKER_VERTICAL, 8}, Count{"Grid", CINE_SET_MARKER_GRID, 8},
    Count{"Aspect", CINE_SET_MARKER_ASPECT, 12}, Count{"Ratio", CINE_SET_MARKER_RATIO, 16},
    Count{"SafeArea", CINE_SET_MARKER_SAFE, 12}, Count{"SafeAreaBasis", CINE_SET_MARKER_SAFE_BASIS, 2},
    Count{"SafeAreaPercent", CINE_SET_MARKER_SAFE_PERCENT, 9}), CaseName{});

// A marker takes its area and its place only from one before it.
constexpr uint32_t SECOND_FRAME = CINE_SET_OF_USER, THIRD_FRAME = 2 * CINE_SET_OF_USER;
INSTANTIATE_TEST_SUITE_P(FirstFrame, NumberOfValues, Values(
    Count{"Color", CINE_SET_USER_COLOUR, 8}, Count{"SizeBy", CINE_SET_USER_SIZE, 3},
    Count{"Area", CINE_SET_USER_AREA, 1}, Count{"Ratio", CINE_SET_USER_RATIO, 16},
    Count{"Place", CINE_SET_USER_PLACE, 2}), CaseName{});
INSTANTIATE_TEST_SUITE_P(SecondFrame, NumberOfValues, Values(
    Count{"Color", SECOND_FRAME + CINE_SET_USER_COLOUR, 8}, Count{"SizeBy", SECOND_FRAME + CINE_SET_USER_SIZE, 3},
    Count{"Area", SECOND_FRAME + CINE_SET_USER_AREA, 2}, Count{"Ratio", SECOND_FRAME + CINE_SET_USER_RATIO, 16},
    Count{"Place", SECOND_FRAME + CINE_SET_USER_PLACE, 3}), CaseName{});
INSTANTIATE_TEST_SUITE_P(ThirdFrame, NumberOfValues, Values(
    Count{"Color", THIRD_FRAME + CINE_SET_USER_COLOUR, 8}, Count{"SizeBy", THIRD_FRAME + CINE_SET_USER_SIZE, 3},
    Count{"Area", THIRD_FRAME + CINE_SET_USER_AREA, 3}, Count{"Ratio", THIRD_FRAME + CINE_SET_USER_RATIO, 16},
    Count{"Place", THIRD_FRAME + CINE_SET_USER_PLACE, 4}), CaseName{});

TEST_P(NumberOfValues, IsThatOfItsList)
{
    EXPECT_EQ(cine_setting_choices_count(GetParam().setting), GetParam().values);
}

static std::vector<uint32_t> settings_changed_by_a_value_behind_the_last()
{
    std::vector<uint32_t> found;
    for (uint32_t setting = 0; setting < CINE_SETTINGS; setting++) {
        cine_setting_choose(setting, cine_setting_choices_count(setting));
        if (settings[setting])
            found.push_back(setting);
    }
    return found;
}

TEST_F(CineSettings, ValueBehindTheLastChangesNothing)
{
    EXPECT_THAT(settings_changed_by_a_value_behind_the_last(), IsEmpty());
}

// The file can hold anything. Value 0 is the first one of each list.
static std::vector<uint32_t> settings_not_at_their_first_value_with(int in_file)
{
    std::vector<uint32_t> found;
    for (uint32_t setting = 0; setting < CINE_SETTINGS; setting++) {
        settings[setting] = in_file;
        if (cine_setting_read(setting))
            found.push_back(setting);
        settings[setting] = 0;
    }
    return found;
}

// In a list with "On" and "Off", 0 in the file is Off, which is the second value.
TEST_F(CineSettings, DamagedValueInTheFileIsReadAsTheFirstValue)
{
    EXPECT_THAT(settings_not_at_their_first_value_with(-7), IsEmpty());
    EXPECT_THAT(settings_not_at_their_first_value_with(1000), IsEmpty());
}

TEST_F(CineSettings, UnknownSettingHasNoValues)
{
    EXPECT_EQ(cine_setting_choices_count(CINE_SETTINGS), 0u);
    EXPECT_EQ(cine_setting_read(CINE_SETTINGS), 0u);
}

// "On" is the first line of its list, and 1 on the page.
TEST_F(CineSettings, OnIsKeptAsOne)
{
    cine_setting_choose(CINE_SET_SCOPE_REAR, CINE_ON);

    EXPECT_EQ(settings[CINE_SET_SCOPE_REAR], 1);
    EXPECT_EQ(cine_setting_read(CINE_SET_SCOPE_REAR), CINE_ON);
}

TEST_F(CineSettings, OffIsKeptAsZero)
{
    settings[CINE_SET_SCOPE_REAR] = 1;

    cine_setting_choose(CINE_SET_SCOPE_REAR, CINE_OFF);

    EXPECT_EQ(settings[CINE_SET_SCOPE_REAR], 0);
    EXPECT_EQ(cine_setting_read(CINE_SET_SCOPE_REAR), CINE_OFF);
}

TEST_F(CineSettings, WaveformAndVectorscopeHaveAScaleEach)
{
    cine_setting_choose(CINE_SET_WAVEFORM_SCALE, CINE_ON);

    EXPECT_EQ(cine_setting_read(CINE_SET_WAVEFORM_SCALE), CINE_ON);
    EXPECT_EQ(cine_setting_read(CINE_SET_VECTOR_SCALE), CINE_OFF);
}

// The page saves its settings a while after the last change.
TEST_F(CineSettings, NewValueCountsAsAChange)
{
    const uint32_t before = changes();

    cine_setting_choose(CINE_SET_SCOPE_KIND, CINE_KIND_CIE);

    EXPECT_EQ(changes(), before + 1);
}

TEST_F(CineSettings, SameValueAgainIsNoChange)
{
    cine_setting_choose(CINE_SET_SCOPE_KIND, CINE_KIND_CIE);
    const uint32_t before = changes();

    cine_setting_choose(CINE_SET_SCOPE_KIND, CINE_KIND_CIE);

    EXPECT_EQ(changes(), before);
}

struct Displays {
    const char *name;
    uint32_t before, display, after;
};

class MarkersOnDisplay : public CineSettings, public WithParamInterface<Displays> {};

INSTANTIATE_TEST_SUITE_P(Switch, MarkersOnDisplay, Values(
    Displays{"RearScreenOn", 0, 0, 1}, Displays{"RearScreenOff", 3, 0, 2}, Displays{"ViewfinderOn", 1, 1, 3},
    Displays{"ViewfinderOff", 2, 1, 0}), CaseName{});

TEST_P(MarkersOnDisplay, LeavesTheOtherDisplayAsItIs)
{
    settings[CINE_SET_MARKERS] = GetParam().before;

    cine_setting_markers_toggle(GetParam().display);

    EXPECT_EQ(settings[CINE_SET_MARKERS], int(GetParam().after));
}

// ---- values that depend on each other ----

// With half of the levels Canon's function stops the camera when the waveform begins above 50 %.
TEST_F(CineSettings, WaveformBeginsAtHalfAtMostWithGain2x)
{
    settings[CINE_SET_WAVEFORM_LEVEL] = 6;

    settings[CINE_SET_WAVEFORM_GAIN] = CINE_GAIN_TWO;

    EXPECT_EQ(cine_setting_allowed_count(CINE_SET_WAVEFORM_LEVEL), 5u);
    EXPECT_EQ(cine_setting_read(CINE_SET_WAVEFORM_LEVEL), 4u);
}

TEST_F(CineSettings, HigherFirstLevelComesBackWithGain4x)
{
    settings[CINE_SET_WAVEFORM_LEVEL] = 6;
    settings[CINE_SET_WAVEFORM_GAIN] = CINE_GAIN_TWO;

    settings[CINE_SET_WAVEFORM_GAIN] = CINE_GAIN_FOUR;

    EXPECT_EQ(cine_setting_allowed_count(CINE_SET_WAVEFORM_LEVEL), 7u);
    EXPECT_EQ(cine_setting_read(CINE_SET_WAVEFORM_LEVEL), 6u);
}

// The display cannot make a cell of the vectorscope 8 points large. The CIE diagram has the same size but no gain, so
// both values can be there from it.
struct SizeAndGain {
    const char *name;
    uint32_t kind, size, gain;       // as they are kept
    uint32_t size_read;
    uint32_t sizes, gains;           // how many can be chosen
};

class VectorSizeAndGain : public CineSettings, public WithParamInterface<SizeAndGain> {};

INSTANTIATE_TEST_SUITE_P(With, VectorSizeAndGain, Values(
    SizeAndGain{"Normal1x", CINE_KIND_VECTOR, CINE_NORMAL, CINE_GAIN_NONE, CINE_NORMAL, 3, 3},
    SizeAndGain{"Normal4x", CINE_KIND_VECTOR, CINE_NORMAL, CINE_GAIN_FOUR, CINE_NORMAL, 1, 3},
    SizeAndGain{"Twice2x", CINE_KIND_VECTOR, CINE_TWICE, CINE_GAIN_TWO, CINE_TWICE, 3, 2},
    SizeAndGain{"Fullscreen1x", CINE_KIND_VECTOR, CINE_FULLSCREEN, CINE_GAIN_NONE, CINE_FULLSCREEN, 3, 2},
    SizeAndGain{"BothFromTheFile", CINE_KIND_VECTOR, CINE_FULLSCREEN, CINE_GAIN_FOUR, CINE_NORMAL, 1, 3},
    SizeAndGain{"CieDiagramWithBoth", CINE_KIND_CIE, CINE_FULLSCREEN, CINE_GAIN_FOUR, CINE_FULLSCREEN, 3, 3}),
    CaseName{});

TEST_P(VectorSizeAndGain, NeverMakesCellsOfEightPoints)
{
    settings[CINE_SET_SCOPE_KIND] = GetParam().kind;
    settings[CINE_SET_VECTOR_SIZE] = GetParam().size;
    settings[CINE_SET_VECTOR_GAIN] = GetParam().gain;

    EXPECT_EQ(cine_setting_read(CINE_SET_VECTOR_SIZE), GetParam().size_read);
    EXPECT_EQ(cine_setting_allowed_count(CINE_SET_VECTOR_SIZE), GetParam().sizes);
    EXPECT_EQ(cine_setting_allowed_count(CINE_SET_VECTOR_GAIN), GetParam().gains);
}

class LargerVectorscope : public CineSettings {
protected:
    LargerVectorscope()
    {
        settings[CINE_SET_SCOPE_KIND] = CINE_KIND_VECTOR;
        settings[CINE_SET_VECTOR_SIZE] = CINE_TWICE;
    }
};

TEST_F(LargerVectorscope, TakesNoGain4x)
{
    cine_setting_choose(CINE_SET_VECTOR_GAIN, CINE_GAIN_FOUR);

    EXPECT_EQ(settings[CINE_SET_VECTOR_GAIN], CINE_GAIN_NONE);
}

TEST_F(LargerVectorscope, KeepsItsSizeWithGain2x)
{
    cine_setting_choose(CINE_SET_VECTOR_GAIN, CINE_GAIN_TWO);

    EXPECT_EQ(cine_setting_read(CINE_SET_VECTOR_GAIN), CINE_GAIN_TWO);
    EXPECT_EQ(cine_setting_read(CINE_SET_VECTOR_SIZE), CINE_TWICE);
}

TEST_F(CineSettings, VectorscopeWithGain4xTakesNoLargerSize)
{
    settings[CINE_SET_SCOPE_KIND] = CINE_KIND_VECTOR;
    settings[CINE_SET_VECTOR_GAIN] = CINE_GAIN_FOUR;

    cine_setting_choose(CINE_SET_VECTOR_SIZE, CINE_FULLSCREEN);

    EXPECT_EQ(settings[CINE_SET_VECTOR_SIZE], CINE_NORMAL);
}

// ---- the next size, for the quick row and a tap ----

struct NextSize {
    const char *name;
    uint32_t setting, kind, gain, now;
    uint32_t with_fullscreen, without_it;
};

class SizeAfter : public CineSettings, public WithParamInterface<NextSize> {};

INSTANTIATE_TEST_SUITE_P(Waveform, SizeAfter, Values(
    NextSize{"Normal", CINE_SET_WAVEFORM_SIZE, CINE_KIND_WAVEFORM, CINE_GAIN_NONE, CINE_NORMAL, CINE_TWICE, CINE_TWICE},
    NextSize{"Twice", CINE_SET_WAVEFORM_SIZE, CINE_KIND_WAVEFORM, CINE_GAIN_NONE, CINE_TWICE, CINE_FULLSCREEN,
        CINE_NORMAL},
    NextSize{"Fullscreen", CINE_SET_WAVEFORM_SIZE, CINE_KIND_WAVEFORM, CINE_GAIN_NONE, CINE_FULLSCREEN, CINE_NORMAL,
        CINE_NORMAL}),
    CaseName{});
INSTANTIATE_TEST_SUITE_P(Vectorscope, SizeAfter, Values(
    NextSize{"Normal", CINE_SET_VECTOR_SIZE, CINE_KIND_VECTOR, CINE_GAIN_NONE, CINE_NORMAL, CINE_TWICE, CINE_TWICE},
    NextSize{"Twice", CINE_SET_VECTOR_SIZE, CINE_KIND_VECTOR, CINE_GAIN_NONE, CINE_TWICE, CINE_FULLSCREEN, CINE_NORMAL},
    NextSize{"Fullscreen", CINE_SET_VECTOR_SIZE, CINE_KIND_VECTOR, CINE_GAIN_NONE, CINE_FULLSCREEN, CINE_NORMAL,
        CINE_NORMAL},
    NextSize{"NormalWithGain4x", CINE_SET_VECTOR_SIZE, CINE_KIND_VECTOR, CINE_GAIN_FOUR, CINE_NORMAL, CINE_NORMAL,
        CINE_NORMAL},
    NextSize{"NormalAsCieDiagram", CINE_SET_VECTOR_SIZE, CINE_KIND_CIE, CINE_GAIN_FOUR, CINE_NORMAL, CINE_TWICE,
        CINE_TWICE}),
    CaseName{});

TEST_P(SizeAfter, IsTheNextOneOrNormalAgain)
{
    settings[CINE_SET_SCOPE_KIND] = GetParam().kind;
    settings[CINE_SET_VECTOR_GAIN] = GetParam().gain;
    settings[GetParam().setting] = GetParam().now;

    EXPECT_EQ(cine_setting_next_size(GetParam().setting, 1), GetParam().with_fullscreen);
    EXPECT_EQ(cine_setting_next_size(GetParam().setting, 0), GetParam().without_it);
}

// ---- the line of Select Line ----

struct Movie {
    const char *name;
    uint32_t height;
    int32_t last;
    uint32_t step, middle;
};

class SelectLine : public CineSettings {
protected:
    SelectLine() { others[CINE_OTHER_LINE] = CINE_LINE_MIDDLE; }
};

class SelectLineOfMovie : public SelectLine, public WithParamInterface<Movie> {
protected:
    SelectLineOfMovie() { cine_waveform_state.height = GetParam().height; }

    // The first line that can be typed and is another one afterwards, in the menu or in the diagram; -1: none.
    static int first_wrong_line()
    {
        const cine_number range = cine_line_range();
        const uint32_t height = cine_waveform_state.height ? cine_waveform_state.height : 1080;
        for (int32_t line = 0; line <= range.highest; line += range.step) {
            cine_line_choose(line);
            if (int32_t(cine_line_read()) != line || int32_t(cine_plan_line(cine_line_position_read(), height)) != line)
                return line;
        }
        return -1;
    }
};

// From 2160 lines on the waveform unit counts each second line.
INSTANTIATE_TEST_SUITE_P(With, SelectLineOfMovie, Values(
    Movie{"NoPictureYet", 0, 1079, 1, 540}, Movie{"Lines720", 720, 719, 1, 360}, Movie{"Lines1080", 1080, 1079, 1, 540},
    Movie{"Lines2160", 2160, 2158, 2, 1080}), CaseName{});

TEST_P(SelectLineOfMovie, HasTheLinesOfThePicture)
{
    const cine_number range = cine_line_range();

    EXPECT_EQ(range.lowest, 0);
    EXPECT_EQ(range.highest, GetParam().last);
    EXPECT_EQ(range.step, GetParam().step);
    EXPECT_EQ(range.point, 0u);
}

TEST_P(SelectLineOfMovie, BeginsInTheMiddle)
{
    EXPECT_EQ(cine_line_read(), GetParam().middle);
}

TEST_P(SelectLineOfMovie, CountsEachLineThatCanBeTyped)
{
    EXPECT_EQ(first_wrong_line(), -1);
}

TEST_P(SelectLineOfMovie, LineBelowThePictureChangesNothing)
{
    cine_line_choose(100);

    cine_line_choose(GetParam().last + GetParam().step);

    EXPECT_EQ(cine_line_read(), 100u);
}

TEST_P(SelectLineOfMovie, GoesBackToTheMiddle)
{
    cine_line_choose(100);

    cine_line_center();

    EXPECT_EQ(cine_line_read(), GetParam().middle);
    EXPECT_EQ(others[CINE_OTHER_LINE], 540);
}

TEST_F(SelectLine, NewLineCountsAsAChange)
{
    const uint32_t before = changes();

    cine_line_choose(100);

    EXPECT_EQ(changes(), before + 1);
}

TEST_F(SelectLine, StaysAtItsPlaceInAMovieOfAnotherSize)
{
    cine_waveform_state.height = 2160;
    cine_line_choose(540);

    cine_waveform_state.height = 1080;
    EXPECT_EQ(cine_line_read(), 270u);
    cine_waveform_state.height = 720;
    EXPECT_EQ(cine_line_read(), 180u);
}

// Two places of 1080 are one line of 720: the exact one is not lost.
TEST_F(SelectLine, ChoosingTheLineThatIsShownKeepsTheExactPlace)
{
    cine_waveform_state.height = 720;
    others[CINE_OTHER_LINE] = 541;

    cine_line_choose(cine_line_read());

    EXPECT_EQ(others[CINE_OTHER_LINE], 541);
}

struct DamagedPlace {
    const char *name;
    int place;
};

class SelectLineFromFile : public SelectLine, public WithParamInterface<DamagedPlace> {};

INSTANTIATE_TEST_SUITE_P(With, SelectLineFromFile, Values(
    DamagedPlace{"NegativePlace", -5}, DamagedPlace{"FirstPlaceBelowThePicture", 1080},
    DamagedPlace{"HighPlace", 77777}),
    CaseName{});

TEST_P(SelectLineFromFile, IsInTheMiddle)
{
    others[CINE_OTHER_LINE] = GetParam().place;

    EXPECT_EQ(cine_line_read(), 540u);
    EXPECT_EQ(cine_line_position_read(), 0x8000u);
}

// ---- diagrams that a finger has moved ----

enum Moved : uint32_t { WAVEFORM_REAR, VECTOR_REAR, WAVEFORM_FINDER, VECTOR_FINDER };

struct Diagram {
    const char *name;
    uint32_t moved, on_other_display, beside_it;
};

class OneMovedDiagram : public CineSettings, public WithParamInterface<Diagram> {
protected:
    OneMovedDiagram() { cine_position_choose(GetParam().moved, CINE_PLACE(400u, 200u)); }
};

INSTANTIATE_TEST_SUITE_P(Is, OneMovedDiagram, Values(
    Diagram{"WaveformOnRear", WAVEFORM_REAR, WAVEFORM_FINDER, VECTOR_REAR},
    Diagram{"VectorscopeOnRear", VECTOR_REAR, VECTOR_FINDER, WAVEFORM_REAR},
    Diagram{"WaveformInFinder", WAVEFORM_FINDER, WAVEFORM_REAR, VECTOR_FINDER},
    Diagram{"VectorscopeInFinder", VECTOR_FINDER, VECTOR_REAR, WAVEFORM_FINDER}), CaseName{});

TEST_P(OneMovedDiagram, HasAPlaceOfItsOwn)
{
    EXPECT_EQ(cine_position_read(GetParam().moved), CINE_PLACE(400u, 200u));
    EXPECT_EQ(cine_position_read(GetParam().on_other_display), 0u);
    EXPECT_EQ(cine_position_read(GetParam().beside_it), 0u);
}

TEST_P(OneMovedDiagram, CountsAsMoved)
{
    EXPECT_TRUE(cine_positions_are_moved());
}

TEST_P(OneMovedDiagram, GoesBackWithTheReset)
{
    cine_positions_reset();

    EXPECT_FALSE(cine_positions_are_moved());
    EXPECT_EQ(cine_position_read(GetParam().moved), 0u);
}

TEST_F(CineSettings, NewPlaceCountsAsAChange)
{
    const uint32_t before = changes();

    cine_position_choose(WAVEFORM_REAR, CINE_PLACE(400u, 200u));

    EXPECT_EQ(changes(), before + 1);
}

class MovedDiagrams : public CineSettings {
protected:
    MovedDiagrams()
    {
        cine_position_choose(WAVEFORM_REAR, 11);
        cine_position_choose(VECTOR_REAR, 22);
        cine_position_choose(WAVEFORM_FINDER, 33);
        cine_position_choose(VECTOR_FINDER, 44);
    }
};

// Also when the row Position says so already: then this is the way back.
TEST_F(MovedDiagrams, SideOfTheWaveformBringsItBackOnBothDisplays)
{
    cine_setting_choose(CINE_SET_WAVEFORM_SIDE, cine_setting_read(CINE_SET_WAVEFORM_SIDE));

    EXPECT_EQ(cine_position_read(WAVEFORM_REAR), 0u);
    EXPECT_EQ(cine_position_read(WAVEFORM_FINDER), 0u);
    EXPECT_EQ(cine_position_read(VECTOR_REAR), 22u);
    EXPECT_EQ(cine_position_read(VECTOR_FINDER), 44u);
}

TEST_F(MovedDiagrams, SideOfTheVectorscopeBringsItBackOnBothDisplays)
{
    cine_setting_choose(CINE_SET_VECTOR_SIDE, cine_setting_read(CINE_SET_VECTOR_SIDE));

    EXPECT_EQ(cine_position_read(VECTOR_REAR), 0u);
    EXPECT_EQ(cine_position_read(VECTOR_FINDER), 0u);
    EXPECT_EQ(cine_position_read(WAVEFORM_REAR), 11u);
    EXPECT_EQ(cine_position_read(WAVEFORM_FINDER), 33u);
}

TEST_F(CineSettings, DamagedPlaceInTheFileIsNoMove)
{
    others[CINE_OTHER_PLACE_WAVEFORM] = -1;
    others[CINE_OTHER_PLACE_VECTOR] = 0x10000;

    EXPECT_EQ(cine_position_read(WAVEFORM_REAR), 0u);
    EXPECT_EQ(cine_position_read(VECTOR_REAR), 0u);
    EXPECT_FALSE(cine_positions_are_moved());
}

// ---- the numbers of the markers ----

struct MarkerNumber {
    const char *name;
    uint32_t number;
    int32_t lowest, highest, start;
    uint32_t step, point;
    uint32_t user, setting;          // where the page keeps it
};

class TypedMarkerNumber : public CineSettings, public WithParamInterface<MarkerNumber> {
protected:
    static int &kept() { return marker_numbers[GetParam().user][GetParam().setting]; }
    static int32_t after_choosing(int32_t value)
    {
        cine_marker_choose(GetParam().number, value);
        return cine_marker_read(GetParam().number);
    }
};

constexpr uint32_t SECOND = CINE_MARKER_OF_USER, THIRD = 2 * CINE_MARKER_OF_USER;

INSTANTIATE_TEST_SUITE_P(AspectMarker, TypedMarkerNumber, Values(
    MarkerNumber{"Wide", CINE_MARKER_WIDE, 1, 999, 100, 1, 1, MARKER_USERS, MARKERS_WIDE},
    MarkerNumber{"High", CINE_MARKER_HIGH, 1, 999, 100, 1, 1, MARKER_USERS, MARKERS_HIGH}), CaseName{});
INSTANTIATE_TEST_SUITE_P(FirstFrame, TypedMarkerNumber, Values(
    MarkerNumber{"Width", CINE_MARKER_WIDTH, 2, 2048, 100, 2, 0, 0, MARKER_WIDTH},
    MarkerNumber{"Height", CINE_MARKER_HEIGHT, 2, 1080, 100, 2, 0, 0, MARKER_HEIGHT},
    MarkerNumber{"Magnification", CINE_MARKER_MAGNIFICATION, 50, 150, 95, 1, 0, 0, MARKER_MAGNIFICATION},
    MarkerNumber{"RatioWide", CINE_MARKER_USER_WIDE, 1, 999, 100, 1, 1, 0, MARKER_WIDE},
    MarkerNumber{"RatioHigh", CINE_MARKER_USER_HIGH, 1, 999, 100, 1, 1, 0, MARKER_HIGH},
    MarkerNumber{"X", CINE_MARKER_X, -1024, 1024, 0, 1, 0, 0, MARKER_X},
    MarkerNumber{"Y", CINE_MARKER_Y, -540, 540, 0, 1, 0, 0, MARKER_Y},
    MarkerNumber{"Left", CINE_MARKER_LEFT, 0, 2048, 0, 1, 0, 0, MARKER_LEFT},
    MarkerNumber{"Top", CINE_MARKER_TOP, 0, 1080, 0, 1, 0, 0, MARKER_TOP}), CaseName{});
INSTANTIATE_TEST_SUITE_P(SecondFrame, TypedMarkerNumber, Values(
    MarkerNumber{"Width", SECOND + CINE_MARKER_WIDTH, 2, 2048, 100, 2, 0, 1, MARKER_WIDTH},
    MarkerNumber{"Top", SECOND + CINE_MARKER_TOP, 0, 1080, 0, 1, 0, 1, MARKER_TOP}), CaseName{});
INSTANTIATE_TEST_SUITE_P(ThirdFrame, TypedMarkerNumber, Values(
    MarkerNumber{"Width", THIRD + CINE_MARKER_WIDTH, 2, 2048, 1000, 2, 0, 2, MARKER_WIDTH},
    MarkerNumber{"Top", THIRD + CINE_MARKER_TOP, 0, 1080, 0, 1, 0, 2, MARKER_TOP}), CaseName{});

TEST_P(TypedMarkerNumber, HasItsRange)
{
    const cine_number range = cine_marker_range(GetParam().number);

    EXPECT_EQ(range.lowest, GetParam().lowest);
    EXPECT_EQ(range.highest, GetParam().highest);
    EXPECT_EQ(range.step, GetParam().step);
    EXPECT_EQ(range.point, GetParam().point);
}

TEST_P(TypedMarkerNumber, TakesItsLowestAndItsHighest)
{
    EXPECT_EQ(after_choosing(GetParam().lowest), GetParam().lowest);
    EXPECT_EQ(after_choosing(GetParam().highest), GetParam().highest);
}

TEST_P(TypedMarkerNumber, StaysWithANumberOutsideItsRange)
{
    cine_marker_choose(GetParam().number, GetParam().highest);

    EXPECT_EQ(after_choosing(GetParam().highest + 1), GetParam().highest);
    EXPECT_EQ(after_choosing(GetParam().lowest - 1), GetParam().highest);
}

TEST_P(TypedMarkerNumber, IsKeptAtItsPlaceOnThePage)
{
    cine_marker_choose(GetParam().number, GetParam().highest);

    EXPECT_EQ(kept(), GetParam().highest);
}

TEST_P(TypedMarkerNumber, NewNumberCountsAsAChange)
{
    const uint32_t before = changes();

    cine_marker_choose(GetParam().number, GetParam().highest);

    EXPECT_EQ(changes(), before + 1);
}

TEST_P(TypedMarkerNumber, DamagedNumberInTheFileIsReadAsTheStartValue)
{
    kept() = GetParam().highest + 1;
    EXPECT_EQ(cine_marker_read(GetParam().number), GetParam().start);

    kept() = GetParam().lowest - 1;
    EXPECT_EQ(cine_marker_read(GetParam().number), GetParam().start);
}
