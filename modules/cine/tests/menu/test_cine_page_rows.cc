// The rows of the page Cine in Magic Lantern's menu: each has a name, words for its values and a help text, and says why it has no
// effect now. The rows of the markers are in test_cine_page_markers.cc.
// How to run it: README.md
// FROM: cine_page.c cine_page_rows.c fake_cine_page.c fake_magic_lantern.c cine_menu_settings.c cine_memory.c cine_testkit_log.c cine_crc.c
// FROM: cine_waveform.c cine_waveform_driver.c cine_waveform_layer_driver.c cine_waveform_program.c cine_waveform_open_driver.c cine_waveform_plan.c cine_scale.c cine_trace.c
// FROM: cine_drawn.c cine_cie.c cine_false_color.c cine_level_ranges_driver.c cine_markers.c cine_markers_plan.c
#include "fake_cine_page.h"
#include <set>

using testing::Combine;
using testing::EndsWith;
using testing::Gt;
using testing::IsEmpty;
using testing::SizeIs;
using testing::Values;
using testing::WithParamInterface;

extern "C" void cine_memory_check_task(void);

// ---- all rows ----

using Names = std::vector<std::string>;

TEST_F(CinePage, IsAddedToTheMenuOnce)
{
    ASSERT_EQ(ml_pages_many, 1u);
    EXPECT_STREQ(ml_pages[0].name, "Cine");
    EXPECT_THAT(rows_of_the_page(), SizeIs(Gt(20u)));
}

static Names rows_where(bool (*is_wrong)(const page_row &))
{
    Names found;
    for (const page_row &row : rows_of_the_page())
        if (is_wrong(row))
            found.push_back(full_name(row));
    return found;
}

TEST_F(CinePage, EachNameFitsIntoTheMenu)
{
    EXPECT_THAT(rows_where([](const page_row &row) { return !*row.name || strlen(row.name) >= ROOM_FOR_NAME; }),
        IsEmpty());
}

TEST_F(CinePage, EachRowHasAHelpText)
{
    EXPECT_THAT(rows_where([](const page_row &row) { return !row.help || !*row.help; }), IsEmpty());
}

TEST_F(CinePage, EachActionDoesSomething)
{
    EXPECT_THAT(rows_where([](const page_row &row) { return row.kind == ROW_ACTION && !row.does_something; }),
        IsEmpty());
}

TEST_F(CinePage, EachSettingHasAChoice)
{
    EXPECT_THAT(rows_where([](const page_row &row) { return row.value && row.max <= row.min && !row.has_words; }),
        IsEmpty());
}

TEST_F(CinePage, EachSettingBeginsInsideItsRange)
{
    EXPECT_THAT(rows_where([](const page_row &row) { return row.value && (*row.value < row.min || *row.value > row.max); }),
        IsEmpty());
}

static Names names_twice_on_a_page()
{
    std::set<std::string> seen;
    Names twice;
    for (const page_row &row : rows_of_the_page())
        if (!seen.insert(full_name(row)).second)
            twice.push_back(full_name(row));
    return twice;
}

TEST_F(CinePage, NoNameStandsTwiceOnAPage)
{
    EXPECT_THAT(names_twice_on_a_page(), IsEmpty());
}

// Each value of each row, one after the other, as the menu would show it. Of a number only the first and the last.
class ShownRows : public CinePage, public WithParamInterface<int> {
protected:
    ShownRows() { ml.movie = GetParam(); }

    struct Shown {
        std::string name;
        ml_look look;
    };
    static std::vector<Shown> all()
    {
        std::vector<Shown> shown;
        for (const page_row &row : rows_of_the_page())
            for (const int value : values_of(row))
                shown.push_back({full_name(row) + " = " + std::to_string(value), look_at(row, value)});
        return shown;
    }
    static Names where(bool (*is_wrong)(const ml_look &))
    {
        Names found;
        for (const Shown &one : all())
            if (is_wrong(one.look))
                found.push_back(one.name);
        return found;
    }

private:
    static std::vector<int> values_of(const page_row &row)
    {
        if (row.kind != ROW_SETTING)
            return {0};
        if (!row.has_words)
            return {row.min, row.max};
        std::vector<int> values;
        for (int value = row.min; value <= row.max; value++)
            values.push_back(value);
        return values;
    }
    static ml_look look_at(const page_row &row, int value)
    {
        int nowhere = 0, &place = row.value ? *row.value : nowhere;
        const int before = place;
        place = value;
        const ml_look seen = look(row.name, *row.below ? row.below : nullptr);
        place = before;
        return seen;
    }
};

INSTANTIATE_TEST_SUITE_P(In, ShownRows, Values(1, 0),
    [](const auto &info) { return info.param ? "AMovie" : "PhotoMode"; });

TEST_P(ShownRows, HaveAWordForEachValueThatFits)
{
    EXPECT_THAT(where([](const ml_look &look) { return !*look.value || strlen(look.value) >= ROOM_FOR_VALUE; }),
        IsEmpty());
}

TEST_P(ShownRows, HaveAHelpTextForEachValue)
{
    EXPECT_THAT(where([](const ml_look &look) { return !*look.help; }), IsEmpty());
}

TEST_P(ShownRows, SayWhyWhenTheyAreGray)
{
    EXPECT_THAT(where([](const ml_look &look) { return look.level && !*look.warning; }), IsEmpty());
}

TEST_P(ShownRows, HaveOnlyReasonsThatFit)
{
    EXPECT_THAT(where([](const ml_look &look) { return strlen(look.warning) >= ROOM_FOR_WARNING - 1; }), IsEmpty());
}

// The menu asks a row also when it is not the selected one, and when something else weighs more.
TEST_P(ShownRows, SayTheSameWhetherSelectedOrNot)
{
    all();

    EXPECT_EQ(ml_row_faults, 0u);
}

// ---- the diagram on a display ----

class RowOfADisplay : public CinePage {
protected:
    RowOfADisplay() { choose({{"WFM: LCD", 1}, {"WFM: VF", 1}}); }
};

TEST_F(RowOfADisplay, SaysNothingWhenTheDiagramIsThere)
{
    EXPECT_EQ(says("WFM: LCD"), "");
    EXPECT_EQ(says("WFM: VF"), "");
}

TEST_F(RowOfADisplay, SaysNothingWhenItIsOff)
{
    ml_wants.status = CINE_HOT;
    row("WFM: LCD") = 0;

    EXPECT_EQ(says("WFM: LCD"), "");
}

TEST_F(RowOfADisplay, SaysWhyNoDiagramComes)
{
    ml_wants.status = CINE_HOT;

    EXPECT_EQ(says("WFM: LCD"), cine_reason_text(CINE_HOT));
    EXPECT_EQ(look("WFM: LCD").level, SAYS_NO_EFFECT);
}

TEST_F(RowOfADisplay, SaysItOnlyForTheDisplayInUse)
{
    ml_wants.status = CINE_HOT;
    pc_display = 1;

    EXPECT_EQ(says("WFM: VF"), cine_reason_text(CINE_HOT));
    EXPECT_EQ(says("WFM: LCD"), "");
}

TEST_F(RowOfADisplay, SaysWhenTheDiagramComes)
{
    ml_wants.status = CINE_NEXT_LIVE_VIEW;

    EXPECT_EQ(says("WFM: LCD"), cine_reason_text(CINE_NEXT_LIVE_VIEW));
    EXPECT_EQ(look("WFM: LCD").level, SAYS_WHEN);
}

// The task has not seen the new value yet.
TEST_F(RowOfADisplay, SaysTheSameRightAfterItWasSwitchedOn)
{
    ml_wants.status = CINE_NOT_WANTED;

    EXPECT_EQ(says("WFM: LCD"), cine_reason_text(CINE_NEXT_LIVE_VIEW));
}

TEST_F(RowOfADisplay, SaysThatPhotoModeHasMagicLanternsOwnDiagram)
{
    ml.movie = 0;

    EXPECT_EQ(says("WFM: LCD"), "Photo mode: Magic Lantern's own, only on the empty INFO page.");
}

TEST_F(RowOfADisplay, SaysThatPhotoModeNeedsGlobalDraw)
{
    ml.movie = 0;
    ml.global_draw = 0;

    EXPECT_EQ(says("WFM: LCD"), "Photo mode: Magic Lantern's own diagram, needs Global Draw.");
}

TEST_F(RowOfADisplay, SaysThatPhotoModeHasNoCieDiagram)
{
    ml.movie = 0;
    row("WFM Function") = CINE_KIND_CIE;

    EXPECT_EQ(says("WFM: LCD"), "Histogram and CIE Diagram: movie mode only.");
}

// ---- rows that need something else ----

struct Case {
    const char *name;
    std::map<std::string, int> chosen;  // all other settings are as on a new camera
    const char *row;
    const char *says;
};

class GrayRow : public CinePage, public WithParamInterface<Case> {
protected:
    GrayRow() { choose(GetParam().chosen); }
};
class UsableRow : public GrayRow {};
class RowInPhotoMode : public GrayRow {
protected:
    RowInPhotoMode() { ml.movie = 0; }
};

constexpr int FULL = CINE_SIZE_FULL, TWICE = CINE_SIZE_TWICE;
constexpr char IN_THE_MIDDLE[] = "Fullscreen stands in the middle.";
constexpr char NO_BUTTON[] = "Needs Button: DOF, Magnify or SET.";
constexpr char NO_QUICK_BAR[] = "Needs a Button, and Button Switches: Quick Bar.";
constexpr char NOT_SHOWN[] = "Set Show on to LCD or VF first.";

INSTANTIATE_TEST_SUITE_P(Diagram, GrayRow, Values(
    Case{"SideOfTheWaveformAtFullscreen", {{"Waveform Size", FULL}}, "Waveform Position", IN_THE_MIDDLE},
    Case{"SideOfTheVectorscopeAtFullscreen", {{"Vectorscope Size", FULL}}, "Vectorscope Position", IN_THE_MIDDLE},
    Case{"SizeOfTheVectorscopeWithGain4x", {{"Vectorscope Size", TWICE}, {"Vectorscope Gain", CINE_GAIN_FOUR}},
        "Vectorscope Size", "Vectorscope Gain 4x has only Normal."},
    Case{"YPositionWithoutGain", {}, "Y Position", "Gain 1x shows all levels."},
    Case{"YPositionAboveHalfWithGain2x", {{"Waveform Gain", CINE_GAIN_TWO}, {"Y Position", 5}}, "Y Position",
        "Only with Gain 4x. 2x begins at 50% at most."},
    Case{"SelectLineWithAnotherType", {}, "Select Line", "Needs Waveform Type: Select Line."},
    Case{"ResetWithoutAMovedDiagram", {}, "Reset Position", "No diagram has been moved."}), CaseName{});
INSTANTIATE_TEST_SUITE_P(Touch, GrayRow, Values(
    Case{"MenuColorWithoutTheMenu", {{"Canon-Style Menu", 0}}, "Menu Color", "Needs Canon-Style Menu: ON."},
    Case{"OpenMenuWithoutTheMenu", {{"Canon-Style Menu", 0}}, "Open Canon-Style Menu", "Needs Canon-Style Menu: ON."},
    Case{"SwitchesWithoutAButton", {{"Button", CINE_BUTTON_OFF}}, "Button Switches", NO_BUTTON},
    Case{"HintWithoutAButton", {{"Button", CINE_BUTTON_OFF}}, "Viewfinder Hint", NO_QUICK_BAR},
    Case{"HintWithAnotherSwitch", {{"Button Switches", CINE_SWITCHES_REAR}}, "Viewfinder Hint", NO_QUICK_BAR}),
    CaseName{});
INSTANTIATE_TEST_SUITE_P(FalseColor, GrayRow, Values(
    Case{"PhotoModeWhileItIsOff", {}, "Photo mode", NOT_SHOWN}, Case{"LevelsWhileItIsOff", {}, "Levels", NOT_SHOWN},
    Case{"ColorKeyWhileItIsOff", {}, "Color Key", NOT_SHOWN}), CaseName{});

TEST_P(GrayRow, SaysWhatItNeeds)
{
    EXPECT_EQ(says(GetParam().row), GetParam().says);
}

INSTANTIATE_TEST_SUITE_P(Waveform, UsableRow, Values(
    Case{"Opacity", {}, "WFM Opacity Level", ""}, Case{"Type", {}, "Waveform Type", ""},
    Case{"Side", {}, "Waveform Position", ""}, Case{"Gain", {}, "Waveform Gain", ""},
    Case{"YPositionWithGain2x", {{"Waveform Gain", CINE_GAIN_TWO}}, "Y Position", ""},
    Case{"YPositionAboveHalfWithGain4x", {{"Waveform Gain", CINE_GAIN_FOUR}, {"Y Position", 5}}, "Y Position", ""},
    Case{"SelectLine", {{"Waveform Type", CINE_TYPE_ONE_LINE}}, "Select Line", ""},
    Case{"Lines", {}, "Waveform Lines", ""}, Case{"Attack", {}, "Trace: Attack", ""},
    Case{"Persistence", {}, "Trace: Persistence", ""}), CaseName{});
static const std::map<std::string, int> vectorscope = {{"WFM Function", CINE_KIND_VECTOR}};
INSTANTIATE_TEST_SUITE_P(Vectorscope, UsableRow, Values(
    Case{"Side", vectorscope, "Vectorscope Position", ""}, Case{"Gain", vectorscope, "Vectorscope Gain", ""},
    Case{"SideAtTwice", {{"Vectorscope Size", TWICE}}, "Vectorscope Position", ""},
    Case{"SideWithGain4xThatHasNoFullscreen", {{"Vectorscope Size", FULL}, {"Vectorscope Gain", CINE_GAIN_FOUR}},
        "Vectorscope Position", ""},
    Case{"FullscreenWithGain2x", {{"Vectorscope Size", FULL}, {"Vectorscope Gain", CINE_GAIN_TWO}},
        "Vectorscope Size", ""},
    Case{"Attack", vectorscope, "Trace: Attack", ""}, Case{"Persistence", vectorscope, "Trace: Persistence", ""}),
    CaseName{});
INSTANTIATE_TEST_SUITE_P(Touch, UsableRow, Values(
    Case{"CanonStyleMenu", {}, "Canon-Style Menu", ""}, Case{"MenuColor", {}, "Menu Color", ""},
    Case{"OpenMenu", {}, "Open Canon-Style Menu", ""}, Case{"QuickBar", {}, "Quick Bar", ""},
    Case{"ButtonForFalseColor", {{"Button", CINE_BUTTON_SET}, {"Button Switches", CINE_SWITCHES_COLOUR}}, "Button", ""},
    Case{"SwitchesOfTheButton", {}, "Button Switches", ""}, Case{"Hint", {}, "Viewfinder Hint", ""}), CaseName{});
INSTANTIATE_TEST_SUITE_P(FalseColor, UsableRow, Values(
    Case{"WhileItIsOff", {}, "Show on", ""}, Case{"PhotoMode", {{"Show on", 1}}, "Photo mode", ""},
    Case{"Levels", {{"Show on", 1}}, "Levels", ""}, Case{"ColorKey", {{"Show on", 1}}, "Color Key", ""}), CaseName{});

TEST_P(UsableRow, HasNothingToSay)
{
    EXPECT_EQ(says(GetParam().row), "");
}

constexpr char MOVIE_ONLY[] = "Movie mode only: Magic Lantern's own diagram has no such choice.";
constexpr char NEEDS_PHOTOS[] = "Photo mode: needs False Color, Photo mode: ON.";
static const std::map<std::string, int> button_for_colors = {
    {"Button", CINE_BUTTON_SET}, {"Button Switches", CINE_SWITCHES_COLOUR}};
static const std::map<std::string, int> button_for_colors_and_photos = {
    {"Button", CINE_BUTTON_SET}, {"Button Switches", CINE_SWITCHES_COLOUR}, {"Photo mode", 1}};
static const std::map<std::string, int> button_for_markers = {
    {"Button", CINE_BUTTON_SET}, {"Button Switches", CINE_SWITCHES_MARKERS}};

INSTANTIATE_TEST_SUITE_P(Diagram, RowInPhotoMode, Values(
    Case{"Type", {}, "Waveform Type", MOVIE_ONLY}, Case{"Attack", {}, "Trace: Attack", MOVIE_ONLY},
    Case{"YPosition", {}, "Y Position", MOVIE_ONLY}, Case{"SelectLine", {}, "Select Line", MOVIE_ONLY},
    Case{"SideOfTheWaveform", {}, "Waveform Position", MOVIE_ONLY},
    Case{"SideOfTheVectorscope", {}, "Vectorscope Position", MOVIE_ONLY},
    Case{"SizeOfTheCieDiagram", {{"WFM Function", CINE_KIND_CIE}}, "Vectorscope Size", MOVIE_ONLY},
    Case{"GainOfTheWaveform", {}, "Waveform Gain", MOVIE_ONLY},
    Case{"GainOfTheVectorscope", {{"WFM Function", CINE_KIND_VECTOR}}, "Vectorscope Gain", ""}), CaseName{});
INSTANTIATE_TEST_SUITE_P(Touch, RowInPhotoMode, Values(
    Case{"QuickBar", {}, "Quick Bar", MOVIE_ONLY},
    Case{"ButtonForTheQuickBar", {}, "Button", MOVIE_ONLY},
    Case{"ButtonForFalseColor", button_for_colors, "Button", NEEDS_PHOTOS},
    Case{"SwitchesForFalseColor", button_for_colors, "Button Switches", NEEDS_PHOTOS},
    Case{"ButtonForFalseColorOverPhotos", button_for_colors_and_photos, "Button", ""},
    Case{"ButtonForMarkers", button_for_markers, "Button", ""}), CaseName{});

TEST_P(RowInPhotoMode, SaysWhetherItCounts)
{
    EXPECT_EQ(says(GetParam().row), GetParam().says);
}

// ---- rows of one diagram while another one is chosen ----

constexpr char WAVEFORM_ONLY[] = "Needs WFM Function: Waveform Monitor.";
constexpr char VECTORSCOPE_ONLY[] = "Needs WFM Function: Vectorscope.";
constexpr char ALL_LEVELS[] = "Gain 1x shows all levels.", NO_LINE[] = "Needs Waveform Type: Select Line.";
constexpr char OWN_LOOK[] = "Not available for Histogram and CIE Diagram.";

struct RowAndText {
    const char *name;
    const char *row;
    const char *says;
};

static void PrintTo(const RowAndText &row, std::ostream *out) { *out << row.name; }

static const char *const KINDS[CINE_KINDS] = {"WithWaveform", "WithVectorscope", "WithHistogram", "WithCieDiagram"};
static std::string row_and_kind(const testing::TestParamInfo<std::tuple<RowAndText, int>> &info)
{
    return std::string(std::get<RowAndText>(info.param).name) + KINDS[std::get<int>(info.param)];
}

class RowWithDiagram : public CinePage, public WithParamInterface<std::tuple<RowAndText, int>> {
protected:
    RowWithDiagram() { row("WFM Function") = std::get<int>(GetParam()); }
    static std::string says_the_row() { return says(std::get<RowAndText>(GetParam()).row); }
};

// Histogram and CIE diagram have a size and a side, nothing more.
INSTANTIATE_TEST_SUITE_P(Gray, RowWithDiagram, Combine(Values(
    RowAndText{"WaveformGain", "Waveform Gain", WAVEFORM_ONLY},
    RowAndText{"VectorscopeGain", "Vectorscope Gain", VECTORSCOPE_ONLY},
    RowAndText{"YPosition", "Y Position", WAVEFORM_ONLY}, RowAndText{"SelectLine", "Select Line", WAVEFORM_ONLY},
    RowAndText{"Lines", "Waveform Lines", OWN_LOOK}, RowAndText{"Attack", "Trace: Attack", OWN_LOOK},
    RowAndText{"Persistence", "Trace: Persistence", OWN_LOOK}),
    Values(CINE_KIND_HISTOGRAM, CINE_KIND_CIE)), row_and_kind);
// Waveform and vectorscope can be prepared while the other one is shown.
INSTANTIATE_TEST_SUITE_P(Prepared, RowWithDiagram, Combine(Values(
    RowAndText{"WaveformGain", "Waveform Gain", ""}, RowAndText{"VectorscopeGain", "Vectorscope Gain", ""},
    RowAndText{"YPosition", "Y Position", ALL_LEVELS}, RowAndText{"SelectLine", "Select Line", NO_LINE},
    RowAndText{"Attack", "Trace: Attack", ""}, RowAndText{"Persistence", "Trace: Persistence", ""}),
    Values(CINE_KIND_WAVEFORM, CINE_KIND_VECTOR)), row_and_kind);
INSTANTIATE_TEST_SUITE_P(Usable, RowWithDiagram, Combine(Values(
    RowAndText{"VectorscopeSize", "Vectorscope Size", ""}, RowAndText{"WaveformScale", "Waveform Scale", ""},
    RowAndText{"VectorscopeScale", "Vectorscope Scale", ""}, RowAndText{"CanonHistogram", "Canon Histogram", ""}),
    Values(CINE_KIND_WAVEFORM, CINE_KIND_VECTOR, CINE_KIND_HISTOGRAM, CINE_KIND_CIE)), row_and_kind);

TEST_P(RowWithDiagram, SaysWhetherItCounts)
{
    EXPECT_EQ(says_the_row(), std::get<RowAndText>(GetParam()).says);
}

// With gain 4x the vectorscope has only one size. The CIE diagram has no gain, so there the size counts.
struct Fullscreen {
    const char *name;
    int kind, gain;
    const char *size_says, *position_says;
};

class VectorscopeAtFullscreen : public CinePage, public WithParamInterface<Fullscreen> {
protected:
    VectorscopeAtFullscreen()
    {
        choose({{"WFM Function", GetParam().kind}, {"Vectorscope Size", FULL}, {"Vectorscope Gain", GetParam().gain}});
    }
};

constexpr char ONE_SIZE[] = "Vectorscope Gain 4x has only Normal.";
constexpr int GAIN_4X = CINE_GAIN_FOUR;

INSTANTIATE_TEST_SUITE_P(With, VectorscopeAtFullscreen, Values(
    Fullscreen{"Waveform", CINE_KIND_WAVEFORM, 0, "", IN_THE_MIDDLE},
    Fullscreen{"Vectorscope", CINE_KIND_VECTOR, 0, "", IN_THE_MIDDLE},
    Fullscreen{"Histogram", CINE_KIND_HISTOGRAM, 0, "", IN_THE_MIDDLE},
    Fullscreen{"CieDiagram", CINE_KIND_CIE, 0, "", IN_THE_MIDDLE},
    Fullscreen{"WaveformAndGain4x", CINE_KIND_WAVEFORM, GAIN_4X, ONE_SIZE, ""},
    Fullscreen{"VectorscopeAndGain4x", CINE_KIND_VECTOR, GAIN_4X, ONE_SIZE, ""},
    Fullscreen{"HistogramAndGain4x", CINE_KIND_HISTOGRAM, GAIN_4X, ONE_SIZE, ""},
    Fullscreen{"CieDiagramAndGain4x", CINE_KIND_CIE, GAIN_4X, "", IN_THE_MIDDLE}), CaseName{});

TEST_P(VectorscopeAtFullscreen, SaysWhetherSizeAndPositionCount)
{
    EXPECT_EQ(says("Vectorscope Size"), GetParam().size_says);
    EXPECT_EQ(says("Vectorscope Position"), GetParam().position_says);
}

// ---- Select Line and Reset Position ----

TEST_F(CinePage, SelectLineCountsTheLinesOfFullHdBeforeTheFirstPicture)
{
    EXPECT_THAT(look("Select Line").value, EndsWith(" of 1080"));
}

TEST_F(CinePage, SelectLineCountsTheLinesOfTheMovie)
{
    cine_waveform_state.height = 2160;

    EXPECT_THAT(look("Select Line").value, EndsWith(" of 2160"));
}

TEST_F(CinePage, ResetPositionIsUsableWhenADiagramWasMoved)
{
    cine_position_choose(CINE_MOVES_VECTOR, CINE_PLACE(500u, 300u));

    EXPECT_EQ(says("Reset Position"), "");
}

// ---- what Canon's program allows ----

constexpr char IN_A_MOMENT[] = "Comes a moment after this menu was opened.";

TEST_F(CinePage, MenuRowsSayWhenCanonsMenuIsReady)
{
    ml_wants.menu_status = CINE_NEXT_LIVE_VIEW;

    EXPECT_EQ(says("Canon-Style Menu"), IN_A_MOMENT);
    EXPECT_EQ(says("Open Canon-Style Menu"), IN_A_MOMENT);
    EXPECT_EQ(says("Quick Bar"), "");
}

class OtherProgramInTheCamera : public CinePage {
protected:
    OtherProgramInTheCamera() { ml_wants.menu_status = CINE_OTHER_PROGRAM; }
    const std::string reason = cine_reason_text(CINE_OTHER_PROGRAM);
};

TEST_F(OtherProgramInTheCamera, IsTheReasonOfTheRowsForMenuAndTouch)
{
    EXPECT_EQ(says("Canon-Style Menu"), reason);
    EXPECT_EQ(says("Open Canon-Style Menu"), reason);
    EXPECT_EQ(says("Quick Bar"), reason);
    EXPECT_EQ(says("Button"), reason);
}

TEST_F(OtherProgramInTheCamera, DoesNotMatterForAMenuThatIsOff)
{
    row("Canon-Style Menu") = 0;

    EXPECT_EQ(says("Canon-Style Menu"), "");
    EXPECT_EQ(says("Menu Color"), "Needs Canon-Style Menu: ON.");
}

TEST_F(OtherProgramInTheCamera, IsTheReasonOfTheButtonInPhotoModeToo)
{
    choose(button_for_markers);
    ml.movie = 0;

    EXPECT_EQ(says("Button"), reason);
}

// ---- false color ----

class ShownFalseColor : public CinePage {
protected:
    ShownFalseColor() { row("Show on", "False Color") = 1; }
    static ml_look row_with(uint32_t status)
    {
        ml_wants.colours_status = status;
        return look("Show on", "False Color");
    }
};

TEST_F(ShownFalseColor, SaysWhenItComes)
{
    const ml_look row = row_with(CINE_NEXT_LIVE_VIEW);

    EXPECT_STREQ(row.warning, cine_reason_text(CINE_NEXT_LIVE_VIEW));
    EXPECT_EQ(row.level, SAYS_WHEN);
}

TEST_F(ShownFalseColor, SaysWhyItCannotCome)
{
    const ml_look row = row_with(CINE_PHOTO);

    EXPECT_STREQ(row.warning, cine_reason_text(CINE_PHOTO));
    EXPECT_EQ(row.level, SAYS_NO_EFFECT);
}

TEST_F(ShownFalseColor, SaysNothingWhenItIsThere)
{
    EXPECT_EQ(row_with(CINE_FINE).level, SAYS_NOTHING);
}

TEST_F(ShownFalseColor, SaysNothingWhenItIsOnTheOtherDisplay)
{
    EXPECT_EQ(row_with(CINE_NOT_WANTED).level, SAYS_NOTHING);
}

// ---- Memory Check ----

TEST_F(CinePage, MemoryCheckRunsInATaskOfItsOwn)
{
    page_row_press(nullptr, "Memory Check", 1);

    EXPECT_EQ(ml.starts, 1u);
    EXPECT_EQ(ml.started, reinterpret_cast<void *>(cine_memory_check_task));
}

#ifdef CINE_MEMORY_PROVEN
constexpr char BEFORE_THE_CHECK[] = "not needed";
#else
constexpr char BEFORE_THE_CHECK[] = "not done yet";
#endif

TEST_F(CinePage, MemoryCheckSaysHowItStands)
{
    EXPECT_STREQ(look("Memory Check").value, BEFORE_THE_CHECK);
}

// Its log waits for the end of a clip, for which Magic Lantern has two words: Canon's clip, and one of a module.
struct Clip {
    const char *name;
    int canons, of_a_module;
};

class LogOfMemoryCheck : public CinePage, public WithParamInterface<Clip> {};

INSTANTIATE_TEST_SUITE_P(WaitsFor, LogOfMemoryCheck, Values(Clip{"CanonsClip", 1, 0}, Clip{"AClipOfAModule", 0, 1}),
    CaseName{});

TEST_F(CinePage, LogThatWaitsWithoutAClipIsRefusedByTheCard)
{
    EXPECT_STREQ(cine_testkit_why_log_waits(), "The card does not take it.");
}

TEST_P(LogOfMemoryCheck, AndSaysSo)
{
    __recording = GetParam().canons;
    __recording_custom = GetParam().of_a_module;

    EXPECT_STREQ(cine_testkit_why_log_waits(), "The camera says that a clip is running.");
}
