// The rows of the Canon-style menu: which setting each one changes, the words of its values, and why a row is gray.
// How to run it: README.md
// FROM: cine_menu_rows.c cine_menu_settings.c cine_markers_plan.c cine_waveform_plan.c
#include <gmock/gmock.h>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "case_name.h"
#include "fake_cine_settings.h"

extern "C" {
#include "cine_menu.h"

// The page Cine can say of a setting that its tool cannot work now
static std::map<uint32_t, const char *> refused;
const char *cine_page_why_refused(uint32_t setting) { return refused.count(setting) ? refused[setting] : nullptr; }
}

using testing::Each;
using testing::IsEmpty;
using testing::Values;
using testing::WithParamInterface;

static std::vector<cine_row> all_rows()
{
    std::vector<cine_row> rows;
    for (const cine_menu_rows &page : cine_pages)
        rows.insert(rows.end(), page.rows, page.rows + page.count);
    return rows;
}

static bool has_list(const cine_row &row) { return !CINE_KIND(row.setting) || CINE_KIND(row.setting) == CINE_LONG; }
static uint32_t setting_of_list(const cine_row &row) { return row.setting - CINE_KIND(row.setting); }

// ---- which rows there are ----

static uint32_t rows_with(uint32_t setting)
{
    uint32_t count = 0;
    for (const cine_row &row : all_rows())
        count += row.setting == setting;
    return count;
}

// The rows of user marker 1 stand for 2 and 3 too.
static std::map<uint32_t, uint32_t> lists_of_each_setting()
{
    std::map<uint32_t, uint32_t> lists;
    for (uint32_t setting = 0; setting < CINE_SET_USER_2; setting++)
        lists[setting] = rows_with(setting) + rows_with(CINE_LONG + setting);
    return lists;
}

TEST(MenuRows, EachSettingHasOneList)
{
    EXPECT_THAT(lists_of_each_setting(), Each(testing::Pair(testing::_, 1u)));
}

struct Page {
    const char *name;
    uint32_t page;
};

class PageBehindARow : public testing::TestWithParam<Page> {};

INSTANTIATE_TEST_SUITE_P(Of, PageBehindARow, Values(
    Page{"Waveform", CINE_PAGE_WAVEFORM}, Page{"Vectorscope", CINE_PAGE_VECTOR}, Page{"Trace", CINE_PAGE_TRACE},
    Page{"Touch", CINE_PAGE_TOUCH}, Page{"FalseColor", CINE_PAGE_FALSE_COLOR}, Page{"Markers", CINE_PAGE_MARKERS},
    Page{"CenterMarker", CINE_PAGE_CENTER}, Page{"Frames", CINE_PAGE_FRAMES}, Page{"UserMarkers", CINE_PAGE_USERS},
    Page{"UserSize", CINE_PAGE_USER_SIZE}, Page{"UserPlace", CINE_PAGE_USER_PLACE}), CaseName{});

TEST_P(PageBehindARow, IsOpenedByOneRow)
{
    EXPECT_EQ(rows_with(CINE_OPENS + GetParam().page), 1u);
}

struct RowOnPage {
    const char *name;
    uint32_t page, setting;
};

class RowOfDiagram : public testing::TestWithParam<RowOnPage> {
protected:
    static uint32_t count_on_page()
    {
        const cine_menu_rows &page = cine_pages[GetParam().page];
        uint32_t count = 0;
        for (uint32_t i = 0; i < page.count; i++)
            count += page.rows[i].setting == GetParam().setting;
        return count;
    }
};

INSTANTIATE_TEST_SUITE_P(Is, RowOfDiagram, Values(
    RowOnPage{"ScaleOfWaveform", CINE_PAGE_WAVEFORM, CINE_SET_WAVEFORM_SCALE},
    RowOnPage{"ScaleOfVectorscope", CINE_PAGE_VECTOR, CINE_SET_VECTOR_SCALE},
    RowOnPage{"SizeOfVectorscope", CINE_PAGE_VECTOR, CINE_SET_VECTOR_SIZE}), CaseName{});

TEST_P(RowOfDiagram, StandsOnThePageOfThisDiagram)
{
    EXPECT_EQ(count_on_page(), 1u);
}

// ---- the words ----

static bool is_a_word(const char *letters) { return letters[0] && memchr(letters, 0, CINE_WORDS_BYTES); }

static std::vector<std::string> values_without_a_word()
{
    std::vector<std::string> faults;
    for (const cine_row &row : all_rows())
        for (uint32_t value = 0; has_list(row) && value < cine_setting_choices_count(setting_of_list(row)); value++)
            if (!row.values || !is_a_word(row.values[value]))
                faults.push_back(std::string(row.name) + ", value " + std::to_string(value));
    return faults;
}

TEST(MenuWords, EachValueHasOne)
{
    EXPECT_THAT(values_without_a_word(), IsEmpty());
}

static std::vector<uint32_t> rows_without_a_name()
{
    std::vector<uint32_t> found;
    for (const cine_row &row : all_rows())
        if (!is_a_word(row.name) && CINE_KIND(row.setting) != CINE_CHOICE)  // these get theirs when the page opens
            found.push_back(row.setting);
    return found;
}

TEST(MenuWords, EachRowHasAName)
{
    EXPECT_THAT(rows_without_a_name(), IsEmpty());
}

struct Word {
    const char *name;
    uint32_t setting, value;
    const char *word;
};

class ValueWord : public testing::TestWithParam<Word> {
protected:
    static const char *word_of(uint32_t setting, uint32_t value)
    {
        for (const cine_row &row : all_rows())
            if (has_list(row) && setting_of_list(row) == setting)
                return row.values[value];
        return "no row";
    }
};

INSTANTIATE_TEST_SUITE_P(Diagram, ValueWord, Values(
    Word{"On", CINE_SET_SCOPE_REAR, CINE_ON, "On"}, Word{"Off", CINE_SET_SCOPE_REAR, CINE_OFF, "Off"},
    Word{"Waveform", CINE_SET_SCOPE_KIND, CINE_KIND_WAVEFORM, "Waveform Monitor"},
    Word{"Vectorscope", CINE_SET_SCOPE_KIND, CINE_KIND_VECTOR, "Vectorscope"},
    Word{"Histogram", CINE_SET_SCOPE_KIND, CINE_KIND_HISTOGRAM, "Histogram"},
    Word{"Cie", CINE_SET_SCOPE_KIND, CINE_KIND_CIE, "CIE Diagram"},
    Word{"Normal", CINE_SET_WAVEFORM_SIZE, CINE_NORMAL, "Normal"},
    Word{"Twice", CINE_SET_VECTOR_SIZE, CINE_TWICE, "2x"},
    Word{"Fullscreen", CINE_SET_VECTOR_SIZE, CINE_FULLSCREEN, "Fullscreen"},
    Word{"NoGain", CINE_SET_WAVEFORM_GAIN, CINE_GAIN_NONE, "1x"},
    Word{"Gain2x", CINE_SET_WAVEFORM_GAIN, CINE_GAIN_TWO, "2x"},
    Word{"Gain4x", CINE_SET_VECTOR_GAIN, CINE_GAIN_FOUR, "4x"},
    Word{"HighestLevelWithGain2x", CINE_SET_WAVEFORM_LEVEL, CINE_LEVELS_TWICE - 1, "50%"},
    Word{"HighestLevel", CINE_SET_WAVEFORM_LEVEL, 6, "75%"}), CaseName{});
INSTANTIATE_TEST_SUITE_P(WaveformType, ValueWord, Values(
    Word{"Line", CINE_SET_WAVEFORM_TYPE, CINE_TYPE_LINE, "Line"},
    Word{"Spot", CINE_SET_WAVEFORM_TYPE, CINE_TYPE_SPOT, "Line+Spot"},
    Word{"OneLine", CINE_SET_WAVEFORM_TYPE, CINE_TYPE_ONE_LINE, "Select Line"},
    Word{"Rgb", CINE_SET_WAVEFORM_TYPE, CINE_TYPE_RGB, "RGB"},
    Word{"YPbPr", CINE_SET_WAVEFORM_TYPE, CINE_TYPE_YPBPR, "YPbPr"}),
    CaseName{});
INSTANTIATE_TEST_SUITE_P(Touch, ValueWord, Values(
    Word{"NoButton", CINE_SET_QUICK_BUTTON, CINE_BUTTON_OFF, "Off"},
    Word{"DepthOfField", CINE_SET_QUICK_BUTTON, CINE_BUTTON_DOF, "DOF button"},
    Word{"Magnify", CINE_SET_QUICK_BUTTON, CINE_BUTTON_MAGNIFY, "Magnify button"},
    Word{"Set", CINE_SET_QUICK_BUTTON, CINE_BUTTON_SET, "SET button"},
    Word{"SwitchesBoth", CINE_SET_BUTTON_SWITCHES, CINE_SWITCHES_ALL, "WFM: All"},
    Word{"SwitchesRear", CINE_SET_BUTTON_SWITCHES, CINE_SWITCHES_REAR, "WFM: LCD"},
    Word{"SwitchesFinder", CINE_SET_BUTTON_SWITCHES, CINE_SWITCHES_FINDER, "WFM: VF"},
    Word{"SwitchesBar", CINE_SET_BUTTON_SWITCHES, CINE_SWITCHES_BAR, "Quick Bar"},
    Word{"SwitchesFalseColor", CINE_SET_BUTTON_SWITCHES, CINE_SWITCHES_COLOUR, "False Color"},
    Word{"SwitchesMarkers", CINE_SET_BUTTON_SWITCHES, CINE_SWITCHES_MARKERS, "Markers"},
    Word{"TapTwice", CINE_SET_SCOPE_TAP, CINE_TAP_TWICE, "Normal / 2x"},
    Word{"TapFullscreen", CINE_SET_SCOPE_TAP, CINE_TAP_FULLSCREEN, "Normal / 2x / Fullscreen"},
    Word{"NoTap", CINE_SET_SCOPE_TAP, CINE_TAP_OFF, "Off"}), CaseName{});
INSTANTIATE_TEST_SUITE_P(MarkerColor, ValueWord, Values(
    Word{"Off", CINE_SET_MARKER_ASPECT, MARKER_OFF, "Off"},
    Word{"Yellow", CINE_SET_MARKER_ASPECT, MARKER_YELLOW, "Yellow"},
    Word{"Blue", CINE_SET_MARKER_ASPECT, MARKER_BLUE, "Blue"},
    Word{"Green", CINE_SET_MARKER_ASPECT, MARKER_GREEN, "Green"},
    Word{"Red", CINE_SET_MARKER_ASPECT, MARKER_RED, "Red"},
    Word{"Black", CINE_SET_MARKER_ASPECT, MARKER_BLACK, "Black"},
    Word{"Gray", CINE_SET_MARKER_ASPECT, MARKER_GRAY, "Gray"},
    Word{"White", CINE_SET_MARKER_ASPECT, MARKER_WHITE, "White"},
    Word{"Mask100", CINE_SET_MARKER_ASPECT, MARKER_MASK_100, "Mask 100%"},
    Word{"Mask25", CINE_SET_MARKER_ASPECT, MARKER_MASK_25, "Mask 25%"}), CaseName{});
INSTANTIATE_TEST_SUITE_P(Marker, ValueWord, Values(
    Word{"BothDisplays", CINE_SET_MARKERS, 3, "LCD+VF"}, Word{"RearScreen", CINE_SET_MARKERS, 1, "LCD"},
    Word{"Cross2", CINE_SET_MARKER_CENTER_TYPE, MARKER_CROSS_2, "Cross 2"},
    Word{"Dot1", CINE_SET_MARKER_CENTER_TYPE, MARKER_DOT_1, "Dot 1"},
    Word{"Ratio16To9", CINE_SET_MARKER_RATIO, MARKER_16_9, "16:9"},
    Word{"Ratio239", CINE_SET_MARKER_RATIO, MARKER_239, "2.39:1"},
    Word{"Ratio9To16", CINE_SET_USER_RATIO, MARKER_9_16, "9:16"},
    Word{"RatioCustom", CINE_SET_USER_RATIO, MARKER_CUSTOM, "Custom"},
    Word{"Side95", CINE_SET_MARKER_SAFE_PERCENT, MARKER_SIDE_95, "95% (Side Length)"},
    Word{"Area80", CINE_SET_MARKER_SAFE_PERCENT, MARKER_AREA_80, "80% (Area)"},
    Word{"Area95", CINE_SET_MARKER_SAFE_PERCENT, MARKER_AREA_95, "95% (Area)"},
    Word{"SizeInPixels", CINE_SET_USER_SIZE, MARKER_PIXEL, "Pixel"},
    Word{"SizeByRatio", CINE_SET_USER_SIZE, MARKER_AREA_RATIO, "Ref. Area & Aspect Ratio"},
    Word{"SizeMagnified", CINE_SET_USER_SIZE, MARKER_AREA_MAGNIFIED, "Ref. Area & Magn. Ratio"},
    Word{"PlaceFromCenter", CINE_SET_USER_PLACE, MARKER_CENTER, "Center Coordinates"},
    Word{"PlaceFromCorner", CINE_SET_USER_PLACE, MARKER_UPPER_LEFT, "Upper-left Coordinates"},
    Word{"PlaceOnFirst", CINE_SET_USER_PLACE, MARKER_ON_1, "Centering (Marker 1)"},
    Word{"AreaOfSecond", CINE_SET_USER_AREA, MARKER_OF_2, "User Marker 2"}), CaseName{});

TEST_P(ValueWord, SaysWhatTheValueDoes)
{
    EXPECT_STREQ(word_of(GetParam().setting, GetParam().value), GetParam().word);
}

// ---- the three user markers share their rows ----

struct RowOfMarker {
    const char *name;
    uint32_t row, marker, place_by, setting;
};

class SharedRow : public testing::TestWithParam<RowOfMarker> {};

constexpr uint32_t LIST = CINE_SET_OF_USER, NUMBER = CINE_MARKER_OF_USER;  // from one user marker to the next

INSTANTIATE_TEST_SUITE_P(List, SharedRow, Values(
    RowOfMarker{"OfFirst", CINE_SET_USER_AREA, 0, MARKER_CENTER, CINE_SET_USER_AREA},
    RowOfMarker{"OfThird", CINE_SET_USER_AREA, 2, MARKER_CENTER, CINE_SET_USER_AREA + 2 * LIST},
    RowOfMarker{"LongOfSecond", CINE_LONG + CINE_SET_USER_RATIO, 1, MARKER_CENTER,
        CINE_LONG + CINE_SET_USER_RATIO + LIST}),
    CaseName{});
INSTANTIATE_TEST_SUITE_P(Number, SharedRow, Values(
    RowOfMarker{"WidthOfSecond", CINE_TYPED + CINE_MARKER_WIDTH, 1, MARKER_UPPER_LEFT,
        CINE_TYPED + CINE_MARKER_WIDTH + NUMBER},
    RowOfMarker{"FromCenter", CINE_TYPED + CINE_MARKER_X, 0, MARKER_CENTER, CINE_TYPED + CINE_MARKER_X},
    RowOfMarker{"FromLeft", CINE_TYPED + CINE_MARKER_X, 0, MARKER_UPPER_LEFT, CINE_TYPED + CINE_MARKER_LEFT},
    RowOfMarker{"FromTopOfThird", CINE_TYPED + CINE_MARKER_Y, 2, MARKER_UPPER_LEFT,
        CINE_TYPED + CINE_MARKER_TOP + 2 * NUMBER}),
    CaseName{});
INSTANTIATE_TEST_SUITE_P(NotShared, SharedRow, Values(
    RowOfMarker{"Grid", CINE_SET_MARKER_GRID, 2, MARKER_CENTER, CINE_SET_MARKER_GRID},
    RowOfMarker{"CustomRatio", CINE_TYPED + CINE_MARKER_WIDE, 2, MARKER_CENTER, CINE_TYPED + CINE_MARKER_WIDE},
    RowOfMarker{"Page", CINE_OPENS + CINE_PAGE_USER_SIZE, 2, MARKER_CENTER, CINE_OPENS + CINE_PAGE_USER_SIZE}),
    CaseName{});

TEST_P(SharedRow, MeansTheSettingOfTheOpenMarker)
{
    settings[CINE_SET_USER_PLACE + GetParam().marker * CINE_SET_OF_USER] = GetParam().place_by;

    EXPECT_EQ(cine_row_setting_for_marker(GetParam().row, GetParam().marker), GetParam().setting);
}

struct ShownValue {
    const char *name;
    uint32_t row, setting;
};

class RowThatShowsAValue : public testing::TestWithParam<ShownValue> {};

INSTANTIATE_TEST_SUITE_P(Of, RowThatShowsAValue, Values(
    ShownValue{"LongList", CINE_LONG + CINE_SET_MARKER_RATIO, CINE_SET_MARKER_RATIO},
    ShownValue{"CenterMarker", CINE_OPENS + CINE_PAGE_CENTER, CINE_SET_MARKER_CENTER},
    ShownValue{"FirstUserMarker", CINE_USER, CINE_SET_USER_COLOUR},
    ShownValue{"ThirdUserMarker", CINE_USER + 2, CINE_SET_USER_COLOUR + 2 * CINE_SET_OF_USER},
    ShownValue{"AnyOtherPage", CINE_OPENS + CINE_PAGE_TRACE, CINE_NOTHING},
    ShownValue{"SelectLine", CINE_NUMBER, CINE_NOTHING}),
    CaseName{});

TEST_P(RowThatShowsAValue, TakesItFromItsSetting)
{
    EXPECT_EQ(cine_row_value_setting(GetParam().row), GetParam().setting);
}

// ---- rows that have no effect now ----

struct Row {
    const char *name;
    std::map<uint32_t, int> chosen;  // all other settings are at their first value, and "Off"
    uint32_t row;
    const char *why;
};

static void PrintTo(const Row &row, std::ostream *out) { *out << row.name; }

class GrayRow : public testing::TestWithParam<Row> {
protected:
    GrayRow()
    {
        for (const auto &[setting, value] : GetParam().chosen)
            settings[setting] = value;
    }
};
class UsableRow : public GrayRow {};

constexpr char WAVEFORM[] = "Set WFM Function to Waveform Monitor to use this function.";
constexpr char VECTORSCOPE[] = "Set WFM Function to Vectorscope to use this function.";
constexpr char NOT_DRAWN[] = "Not available for Histogram and CIE Diagram.";
static const std::map<uint32_t, int> vectorscope = {{CINE_SET_SCOPE_KIND, CINE_KIND_VECTOR}};
static const std::map<uint32_t, int> histogram = {{CINE_SET_SCOPE_KIND, CINE_KIND_HISTOGRAM}};
static const std::map<uint32_t, int> cie = {{CINE_SET_SCOPE_KIND, CINE_KIND_CIE}};

// The histogram and the CIE diagram count whole pictures, each one alone.
INSTANTIATE_TEST_SUITE_P(WithHistogram, GrayRow, Values(
    Row{"WaveformGain", histogram, CINE_SET_WAVEFORM_GAIN, WAVEFORM},
    Row{"YPosition", histogram, CINE_SET_WAVEFORM_LEVEL, WAVEFORM},
    Row{"SelectLine", histogram, CINE_NUMBER, WAVEFORM},
    Row{"VectorscopeGain", histogram, CINE_SET_VECTOR_GAIN, VECTORSCOPE},
    Row{"Attack", histogram, CINE_SET_TRACE_ATTACK, NOT_DRAWN},
    Row{"Persistence", histogram, CINE_SET_TRACE_PERSISTENCE, NOT_DRAWN},
    Row{"WaveformLines", histogram, CINE_SET_WAVEFORM_LINES, WAVEFORM},
    Row{"VectorscopeLines", histogram, CINE_SET_VECTOR_LINES, VECTORSCOPE}), CaseName{});
INSTANTIATE_TEST_SUITE_P(WithCieDiagram, GrayRow, Values(
    Row{"WaveformGain", cie, CINE_SET_WAVEFORM_GAIN, WAVEFORM},
    Row{"YPosition", cie, CINE_SET_WAVEFORM_LEVEL, WAVEFORM},
    Row{"SelectLine", cie, CINE_NUMBER, WAVEFORM}, Row{"VectorscopeGain", cie, CINE_SET_VECTOR_GAIN, VECTORSCOPE},
    Row{"Attack", cie, CINE_SET_TRACE_ATTACK, NOT_DRAWN},
    Row{"Persistence", cie, CINE_SET_TRACE_PERSISTENCE, NOT_DRAWN}), CaseName{});

INSTANTIATE_TEST_SUITE_P(Diagram, GrayRow, Values(
    Row{"SelectLineWithAnotherType", {}, CINE_NUMBER, "Set Type to Select Line to use this function."},
    Row{"YPositionWithoutGain", {}, CINE_SET_WAVEFORM_LEVEL, "Set Gain to 2x or 4x to use this function."},
    Row{"SideOfWaveformAtFullscreen", {{CINE_SET_WAVEFORM_SIZE, CINE_FULLSCREEN}}, CINE_SET_WAVEFORM_SIDE,
        "Set Size to Normal or 2x to use this function."},
    Row{"SideOfVectorscopeAtFullscreen", {{CINE_SET_VECTOR_SIZE, CINE_FULLSCREEN}}, CINE_SET_VECTOR_SIDE,
        "Set Size to Normal or 2x to use this function."},
    Row{"SizeOfVectorscopeWithGain4x", {{CINE_SET_VECTOR_GAIN, CINE_GAIN_FOUR}}, CINE_SET_VECTOR_SIZE,
        "Set Gain to 1x or 2x to use this function."},
    Row{"WaveformLinesWithVectorscope", vectorscope, CINE_SET_WAVEFORM_LINES, WAVEFORM},
    Row{"VectorscopeLinesWithWaveform", {}, CINE_SET_VECTOR_LINES, VECTORSCOPE}), CaseName{});
INSTANTIATE_TEST_SUITE_P(Tools, GrayRow, Values(
    Row{"LevelsWithoutFalseColor", {}, CINE_SET_COLOUR_LEVELS, "Set Show on to LCD or VF to use this function."},
    Row{"ColorKeyWithoutFalseColor", {}, CINE_SET_COLOUR_KEY, "Set Show on to LCD or VF to use this function."},
    Row{"SwitchesWithoutAButton", {}, CINE_SET_BUTTON_SWITCHES,
        "Set Button to one of the buttons to use this function."},
    Row{"HintWithoutAButton", {{CINE_SET_BUTTON_SWITCHES, CINE_SWITCHES_BAR}}, CINE_SET_QUICK_HINT,
        "Set Button to one of the buttons to use this function."},
    Row{"HintWithAnotherSwitch", {{CINE_SET_QUICK_BUTTON, CINE_BUTTON_DOF}}, CINE_SET_QUICK_HINT,
        "Set Button Switches to Quick Bar to use this function."}), CaseName{});

constexpr char NO_CENTER[] = "Set Center Marker to a color to use this function.";
constexpr char NO_ASPECT[] = "Set Aspect Marker to use this function.";
constexpr char NO_SAFE_AREA[] = "Set Safe Area Marker to use this function.";
constexpr char NOT_CUSTOM[] = "Set Marker Aspect Ratio to Custom to use this function.";
static const std::map<uint32_t, int> aspect_239 = {
    {CINE_SET_MARKER_ASPECT, MARKER_RED}, {CINE_SET_MARKER_RATIO, MARKER_239}};

INSTANTIATE_TEST_SUITE_P(Marker, GrayRow, Values(
    Row{"CenterTypeWithoutCenter", {}, CINE_SET_MARKER_CENTER_TYPE, NO_CENTER},
    Row{"RatioWithoutAspectMarker", {}, CINE_LONG + CINE_SET_MARKER_RATIO, NO_ASPECT},
    Row{"CustomRatioWithoutAspectMarker", {{CINE_SET_MARKER_RATIO, MARKER_CUSTOM}}, CINE_TYPED + CINE_MARKER_WIDE,
        NO_ASPECT},
    Row{"CustomRatioWithAnotherRatio", aspect_239, CINE_TYPED + CINE_MARKER_HIGH, NOT_CUSTOM},
    Row{"BasisWithoutSafeArea", aspect_239, CINE_SET_MARKER_SAFE_BASIS, NO_SAFE_AREA},
    Row{"PercentWithoutSafeArea", {}, CINE_LONG + CINE_SET_MARKER_SAFE_PERCENT, NO_SAFE_AREA},
    Row{"BasisWithoutAspectMarker", {{CINE_SET_MARKER_SAFE, MARKER_RED}}, CINE_SET_MARKER_SAFE_BASIS, NO_ASPECT}),
    CaseName{});

constexpr char NOT_PIXEL[] = "Set Spec. Method to Pixel to use this function.";
constexpr char NOT_MAGNIFIED[] = "Set Spec. Method to Ref. Area & Magn. Ratio to use this function.";
constexpr char NOT_BY_RATIO[] = "Set Spec. Method to Ref. Area & Aspect Ratio to use this function.";
constexpr char NO_AREA[] = "Set Spec. Method to a Ref. Area to use this function.";
constexpr char NO_CUSTOM_RATIO[] = "Set Aspect Ratio to Custom to use this function.";
constexpr char NO_COORDINATES[] = "Set Spec. Method to Coordinates to use this function.";
static const std::map<uint32_t, int> by_ratio = {{CINE_SET_USER_SIZE, MARKER_AREA_RATIO}};

INSTANTIATE_TEST_SUITE_P(UserMarker, GrayRow, Values(
    Row{"WidthByRatio", by_ratio, CINE_TYPED + CINE_MARKER_WIDTH, NOT_PIXEL},
    Row{"HeightByRatio", by_ratio, CINE_TYPED + CINE_MARKER_HEIGHT, NOT_PIXEL},
    Row{"MagnificationInPixels", {}, CINE_TYPED + CINE_MARKER_MAGNIFICATION, NOT_MAGNIFIED},
    Row{"CustomRatioInPixels", {}, CINE_TYPED + CINE_MARKER_USER_WIDE, NOT_BY_RATIO},
    Row{"CustomRatioWithAnotherRatio", by_ratio, CINE_TYPED + CINE_MARKER_USER_HIGH, NO_CUSTOM_RATIO},
    Row{"AreaInPixels", {}, CINE_SET_USER_AREA, NO_AREA},
    Row{"RatioInPixels", {}, CINE_LONG + CINE_SET_USER_RATIO, NOT_BY_RATIO}), CaseName{});
// The first marker is set so that its own rows are not gray: each one looks at its own settings.
INSTANTIATE_TEST_SUITE_P(LaterUserMarker, GrayRow, Values(
    Row{"RatioOfSecond", by_ratio, CINE_LONG + CINE_SET_USER_RATIO + LIST, NOT_BY_RATIO},
    Row{"AreaOfThird", by_ratio, CINE_SET_USER_AREA + 2 * LIST, NO_AREA},
    Row{"WidthOfThird", {{CINE_SET_USER_SIZE + 2 * LIST, MARKER_AREA_RATIO}},
        CINE_TYPED + CINE_MARKER_WIDTH + 2 * NUMBER, NOT_PIXEL},
    Row{"SecondInTheMiddleOfFirst", {{CINE_SET_USER_PLACE + LIST, MARKER_ON_1}}, CINE_TYPED + CINE_MARKER_X + NUMBER,
        NO_COORDINATES},
    Row{"ThirdInTheMiddleOfSecond", {{CINE_SET_USER_PLACE + 2 * LIST, MARKER_ON_2}},
        CINE_TYPED + CINE_MARKER_Y + 2 * NUMBER, NO_COORDINATES}), CaseName{});

TEST_P(GrayRow, SaysWhatToChange)
{
    EXPECT_STREQ(cine_row_why_disabled(GetParam().row), GetParam().why);
}

static const std::map<uint32_t, int> one_line_with_gain = {
    {CINE_SET_WAVEFORM_TYPE, CINE_TYPE_ONE_LINE}, {CINE_SET_WAVEFORM_GAIN, CINE_GAIN_FOUR}};

INSTANTIATE_TEST_SUITE_P(Waveform, UsableRow, Values(
    Row{"Gain", {}, CINE_SET_WAVEFORM_GAIN, nullptr},
    Row{"YPosition", one_line_with_gain, CINE_SET_WAVEFORM_LEVEL, nullptr},
    Row{"SelectLine", one_line_with_gain, CINE_NUMBER, nullptr}, Row{"Lines", {}, CINE_SET_WAVEFORM_LINES, nullptr},
    Row{"Attack", {}, CINE_SET_TRACE_ATTACK, nullptr}, Row{"Scale", {}, CINE_SET_WAVEFORM_SCALE, nullptr},
    Row{"SizeWithGain4x", one_line_with_gain, CINE_SET_WAVEFORM_SIZE, nullptr},
    Row{"Side", {}, CINE_SET_WAVEFORM_SIDE, nullptr}),
    CaseName{});
INSTANTIATE_TEST_SUITE_P(Vectorscope, UsableRow, Values(
    Row{"Gain", vectorscope, CINE_SET_VECTOR_GAIN, nullptr}, Row{"Attack", vectorscope, CINE_SET_TRACE_ATTACK, nullptr},
    Row{"Lines", vectorscope, CINE_SET_VECTOR_LINES, nullptr},
    Row{"Scale", vectorscope, CINE_SET_VECTOR_SCALE, nullptr},
    Row{"Size", vectorscope, CINE_SET_VECTOR_SIZE, nullptr}, Row{"Side", vectorscope, CINE_SET_VECTOR_SIDE, nullptr},
    Row{"SideAtTwice", {{CINE_SET_VECTOR_SIZE, CINE_TWICE}}, CINE_SET_VECTOR_SIDE, nullptr},
    Row{"Function", vectorscope, CINE_SET_SCOPE_KIND, nullptr}), CaseName{});
INSTANTIATE_TEST_SUITE_P(Histogram, UsableRow, Values(
    Row{"Function", histogram, CINE_SET_SCOPE_KIND, nullptr}, Row{"Size", histogram, CINE_SET_WAVEFORM_SIZE, nullptr},
    Row{"WaveformScale", histogram, CINE_SET_WAVEFORM_SCALE, nullptr},
    Row{"VectorscopeScale", histogram, CINE_SET_VECTOR_SCALE, nullptr}), CaseName{});
INSTANTIATE_TEST_SUITE_P(CieDiagram, UsableRow, Values(
    Row{"Function", cie, CINE_SET_SCOPE_KIND, nullptr}, Row{"WaveformSize", cie, CINE_SET_WAVEFORM_SIZE, nullptr},
    Row{"SizeWithGain4x", {{CINE_SET_SCOPE_KIND, CINE_KIND_CIE}, {CINE_SET_VECTOR_GAIN, CINE_GAIN_FOUR}},
        CINE_SET_VECTOR_SIZE, nullptr},
    Row{"WaveformScale", cie, CINE_SET_WAVEFORM_SCALE, nullptr},
    Row{"VectorscopeScale", cie, CINE_SET_VECTOR_SCALE, nullptr}),
    CaseName{});
INSTANTIATE_TEST_SUITE_P(Tools, UsableRow, Values(
    Row{"LevelsOfFalseColor", {{CINE_SET_FALSE_COLOR, 1}}, CINE_SET_COLOUR_LEVELS, nullptr},
    Row{"KeyOfFalseColor", {{CINE_SET_FALSE_COLOR, 1}}, CINE_SET_COLOUR_KEY, nullptr},
    Row{"SwitchesOfAButton", {{CINE_SET_QUICK_BUTTON, CINE_BUTTON_DOF}}, CINE_SET_BUTTON_SWITCHES, nullptr},
    Row{"HintOfTheQuickBar", {{CINE_SET_QUICK_BUTTON, CINE_BUTTON_DOF}, {CINE_SET_BUTTON_SWITCHES, CINE_SWITCHES_BAR}},
        CINE_SET_QUICK_HINT, nullptr}), CaseName{});

static const std::map<uint32_t, int> frames = {
    {CINE_SET_MARKER_ASPECT, MARKER_RED}, {CINE_SET_MARKER_RATIO, MARKER_CUSTOM}, {CINE_SET_MARKER_SAFE, MARKER_RED}};
static const std::map<uint32_t, int> by_custom_ratio = {
    {CINE_SET_USER_SIZE, MARKER_AREA_RATIO}, {CINE_SET_USER_RATIO, MARKER_CUSTOM}};

INSTANTIATE_TEST_SUITE_P(Marker, UsableRow, Values(
    Row{"Grid", {}, CINE_SET_MARKER_GRID, nullptr},
    Row{"CenterType", {{CINE_SET_MARKER_CENTER, MARKER_RED}}, CINE_SET_MARKER_CENTER_TYPE, nullptr},
    Row{"Ratio", frames, CINE_LONG + CINE_SET_MARKER_RATIO, nullptr},
    Row{"CustomRatio", frames, CINE_TYPED + CINE_MARKER_WIDE, nullptr},
    Row{"SafeAreaBasis", frames, CINE_SET_MARKER_SAFE_BASIS, nullptr},
    Row{"SafeAreaPercent", {{CINE_SET_MARKER_SAFE, MARKER_RED}}, CINE_LONG + CINE_SET_MARKER_SAFE_PERCENT, nullptr}),
    CaseName{});
INSTANTIATE_TEST_SUITE_P(UserMarker, UsableRow, Values(
    Row{"Color", {}, CINE_SET_USER_COLOUR, nullptr}, Row{"WidthInPixels", {}, CINE_TYPED + CINE_MARKER_WIDTH, nullptr},
    Row{"Magnification", {{CINE_SET_USER_SIZE, MARKER_AREA_MAGNIFIED}}, CINE_TYPED + CINE_MARKER_MAGNIFICATION,
        nullptr},
    Row{"Area", by_ratio, CINE_SET_USER_AREA, nullptr},
    Row{"Ratio", by_ratio, CINE_LONG + CINE_SET_USER_RATIO, nullptr},
    Row{"CustomRatio", by_custom_ratio, CINE_TYPED + CINE_MARKER_USER_WIDE, nullptr},
    Row{"PlaceFromCenter", {}, CINE_TYPED + CINE_MARKER_X, nullptr},
    Row{"PlaceFromCorner", {{CINE_SET_USER_PLACE, MARKER_UPPER_LEFT}}, CINE_TYPED + CINE_MARKER_LEFT, nullptr},
    Row{"RatioOfSecond", {{CINE_SET_USER_SIZE + LIST, MARKER_AREA_RATIO}}, CINE_LONG + CINE_SET_USER_RATIO + LIST,
        nullptr}),
    CaseName{});

TEST_P(UsableRow, HasNothingToSay)
{
    EXPECT_STREQ(cine_row_why_disabled(GetParam().row), nullptr);
}

TEST(RowOfAToolThatCannotWork, SaysTheReasonOfThePageCine)
{
    refused[CINE_SET_FALSE_COLOR] = "Not while a clip is recorded.";

    EXPECT_STREQ(cine_row_why_disabled(CINE_SET_FALSE_COLOR), "Not while a clip is recorded.");
    EXPECT_STREQ(cine_row_why_disabled(CINE_SET_SCOPE_KIND), nullptr);
}
