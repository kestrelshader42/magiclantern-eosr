// What the settings of the page Cine ask for at each tick: which diagram and where, Magic Lantern's own diagrams in photo mode,
// the Canon-style menu and the quick row.
// How to run it: README.md
// FROM: cine_page.c cine_page_rows.c fake_cine_page.c fake_magic_lantern.c cine_menu_settings.c cine_memory.c cine_testkit_log.c cine_crc.c
// FROM: cine_waveform.c cine_waveform_driver.c cine_waveform_layer_driver.c cine_waveform_program.c cine_waveform_open_driver.c cine_waveform_plan.c cine_scale.c cine_trace.c
// FROM: cine_drawn.c cine_cie.c cine_false_color.c cine_level_ranges_driver.c cine_markers.c cine_markers_plan.c
#include "fake_cine_page.h"

using testing::Values;
using testing::WithParamInterface;

// ---- on which display ----

class DiagramOnADisplay : public CinePage {
protected:
    DiagramOnADisplay() { choose({{"Quick Bar", 0}, {"Button", CINE_BUTTON_OFF}}); }
};

TEST_F(DiagramOnADisplay, IsNotWantedWhileItIsOffOnBoth)
{
    tick();

    EXPECT_EQ(ml_wants.times, 1u);
    EXPECT_EQ(ml_wants.level, CINE_WANT_OFF);
}

TEST_F(DiagramOnADisplay, IsShownOnTheRearScreenOnly)
{
    row("WFM: LCD") = 1;

    tick();

    EXPECT_EQ(ml_wants.level, CINE_WANT_SHOW);
    EXPECT_EQ(ml_wants.choice, CINE_LINE | CINE_SCALE | CINE_NOT_FINDER);
}

TEST_F(DiagramOnADisplay, IsShownInTheViewfinderOnly)
{
    row("WFM: VF") = 1;

    tick();

    EXPECT_EQ(ml_wants.level, CINE_WANT_SHOW);
    EXPECT_EQ(ml_wants.choice, CINE_LINE | CINE_SCALE | CINE_NOT_REAR);
}

// With the quick bar or the button a diagram can be switched on in a clip. The unit cannot be opened then.
TEST_F(DiagramOnADisplay, QuickBarKeepsTheUnitReadyForAClip)
{
    row("Quick Bar") = 1;

    tick();

    EXPECT_EQ(ml_wants.level, CINE_WANT_OFF | CINE_READY_FOR_CLIP);
}

TEST_F(DiagramOnADisplay, ButtonKeepsTheUnitReadyForAClip)
{
    row("Button") = CINE_BUTTON_DOF;

    tick();

    EXPECT_EQ(ml_wants.level, CINE_WANT_OFF | CINE_READY_FOR_CLIP);
}

// ---- which diagram ----

// On both displays and without a scale: so the choice has only what the case names.
class ChosenDiagram : public CinePage {
protected:
    ChosenDiagram() { choose({{"WFM: LCD", 1}, {"WFM: VF", 1}, {"Waveform Scale", 0}, {"Vectorscope Scale", 0}}); }
};

struct Diagram {
    const char *name;
    std::map<std::string, int> chosen;
    uint32_t choice;
};

class DiagramFromSettings : public ChosenDiagram, public WithParamInterface<Diagram> {};

constexpr int NORMAL = CINE_SIZE_NORMAL, TWICE = CINE_SIZE_TWICE, FULL = CINE_SIZE_FULL;
constexpr int RIGHT = 0, LEFT = 1;

constexpr uint32_t waveform(int size, int gain, int side) { return CINE_CHOICE_MAKE(CINE_LINE, size, gain, side); }
constexpr uint32_t vectorscope(int size, int gain, int side) { return CINE_CHOICE_MAKE(CINE_VECTOR, size, gain, side); }

INSTANTIATE_TEST_SUITE_P(WaveformType, DiagramFromSettings, Values(
    Diagram{"Line", {{"Waveform Type", CINE_TYPE_LINE}}, CINE_LINE},
    Diagram{"Spot", {{"Waveform Type", CINE_TYPE_SPOT}}, CINE_LINE | CINE_SPOT},
    Diagram{"SelectLine", {{"Waveform Type", CINE_TYPE_ONE_LINE}}, CINE_SELECT},
    Diagram{"Rgb", {{"Waveform Type", CINE_TYPE_RGB}}, CINE_RGB},
    Diagram{"YPbPr", {{"Waveform Type", CINE_TYPE_YPBPR}}, CINE_YPBPR}), CaseName{});
INSTANTIATE_TEST_SUITE_P(Waveform, DiagramFromSettings, Values(
    Diagram{"Fullscreen", {{"Waveform Size", FULL}}, waveform(FULL, CINE_GAIN_NONE, RIGHT)},
    Diagram{"AtTheLeft", {{"Waveform Position", LEFT}}, waveform(NORMAL, CINE_GAIN_NONE, LEFT)},
    Diagram{"Gain4x", {{"Waveform Gain", CINE_GAIN_FOUR}}, waveform(NORMAL, CINE_GAIN_FOUR, RIGHT)},
    Diagram{"HighPartOfTheLevels", {{"Waveform Gain", CINE_GAIN_FOUR}, {"Y Position", 6}},
        waveform(NORMAL, CINE_GAIN_FOUR, RIGHT) | CINE_Y(6u)},
    Diagram{"LightInsteadOfPercent", {{"Vertical Scale for HDR", 1}}, CINE_LINE | CINE_LIGHT},
    Diagram{"Scale", {{"Waveform Scale", 1}}, CINE_LINE | CINE_SCALE},
    Diagram{"Zebra", {{"Waveform Lines", 1}}, CINE_LINE | CINE_ZEBRA},
    Diagram{"Clipping", {{"Waveform Lines", 2}}, CINE_LINE | CINE_CLIPPING},
    Diagram{"ClippingAndZebra", {{"Waveform Lines", 3}}, CINE_LINE | CINE_CLIPPING | CINE_ZEBRA}), CaseName{});
INSTANTIATE_TEST_SUITE_P(Trace, DiagramFromSettings, Values(
    Diagram{"Opacity", {{"WFM Opacity Level", 5}}, CINE_LINE | CINE_OPACITY(5u)},
    Diagram{"Attack", {{"Trace: Attack", 2}}, CINE_LINE | CINE_ATTACK(2u)},
    Diagram{"Persistence", {{"Trace: Persistence", 1}}, CINE_LINE | CINE_FADE(1u)}), CaseName{});
INSTANTIATE_TEST_SUITE_P(Vectorscope, DiagramFromSettings, Values(
    Diagram{"AtTheLeft", {{"WFM Function", CINE_KIND_VECTOR}, {"Vectorscope Position", LEFT}},
        vectorscope(NORMAL, CINE_GAIN_NONE, LEFT)},
    Diagram{"FullscreenWithGain2x", {{"WFM Function", CINE_KIND_VECTOR}, {"Vectorscope Size", FULL},
        {"Vectorscope Gain", CINE_GAIN_TWO}}, vectorscope(FULL, CINE_GAIN_TWO, RIGHT)},
    Diagram{"Spot", {{"WFM Function", CINE_KIND_VECTOR}, {"Vectorscope Type", 1}}, CINE_VECTOR | CINE_SPOT},
    Diagram{"Lines", {{"WFM Function", CINE_KIND_VECTOR}, {"Vectorscope Lines", 1}}, CINE_VECTOR | CINE_CIRCLE},
    Diagram{"Scale", {{"WFM Function", CINE_KIND_VECTOR}, {"Vectorscope Scale", 1}}, CINE_VECTOR | CINE_SCALE}),
    CaseName{});
// The CIE diagram stands where the vectorscope does.
INSTANTIATE_TEST_SUITE_P(CieDiagram, DiagramFromSettings, Values(
    Diagram{"Normal", {{"WFM Function", CINE_KIND_CIE}}, CINE_CIE},
    Diagram{"TwiceAtTheLeft", {{"WFM Function", CINE_KIND_CIE}, {"Vectorscope Size", TWICE},
        {"Vectorscope Position", LEFT}}, CINE_CHOICE_MAKE(CINE_CIE, TWICE, 0, LEFT)},
    Diagram{"FullscreenAtTheLeft", {{"WFM Function", CINE_KIND_CIE}, {"Vectorscope Size", FULL},
        {"Vectorscope Position", LEFT}}, CINE_CHOICE_MAKE(CINE_CIE, FULL, 0, LEFT)},
    Diagram{"ScaleOfTheVectorscope", {{"WFM Function", CINE_KIND_CIE}, {"Vectorscope Scale", 1}},
        CINE_CIE | CINE_SCALE},
    Diagram{"NoScaleOfTheWaveform", {{"WFM Function", CINE_KIND_CIE}, {"Waveform Scale", 1}}, CINE_CIE}),
    CaseName{});
constexpr uint32_t FADING = CINE_OPACITY(5u) | CINE_ATTACK(2u) | CINE_FADE(1u);
INSTANTIATE_TEST_SUITE_P(AllAtOnce, DiagramFromSettings, Values(
    Diagram{"Waveform", {{"Waveform Size", FULL}, {"Waveform Position", LEFT}, {"Waveform Gain", CINE_GAIN_FOUR},
        {"Y Position", 6}, {"Vertical Scale for HDR", 1}, {"Waveform Lines", 3}, {"WFM Opacity Level", 5},
        {"Trace: Attack", 2}, {"Trace: Persistence", 1}},
        waveform(FULL, CINE_GAIN_FOUR, LEFT) | CINE_Y(6u) | CINE_LIGHT | CINE_ZEBRA | CINE_CLIPPING | FADING},
    Diagram{"Vectorscope", {{"WFM Function", CINE_KIND_VECTOR}, {"Vectorscope Size", FULL},
        {"Vectorscope Position", LEFT}, {"Vectorscope Gain", CINE_GAIN_TWO}, {"Vectorscope Type", 1},
        {"Vectorscope Lines", 1}, {"WFM Opacity Level", 5}, {"Trace: Attack", 2}, {"Trace: Persistence", 1}},
        vectorscope(FULL, CINE_GAIN_TWO, LEFT) | CINE_SPOT | CINE_CIRCLE | FADING}), CaseName{});
// The settings file can hold anything.
INSTANTIATE_TEST_SUITE_P(DamagedFile, DiagramFromSettings, Values(
    Diagram{"NoSuchDiagram", {{"WFM Function", CINE_KINDS}}, CINE_LINE},
    Diagram{"NoSuchType", {{"Waveform Type", -4}}, CINE_LINE},
    Diagram{"NoSuchSize", {{"Waveform Size", 9}}, CINE_LINE},
    Diagram{"NoSuchGain", {{"Waveform Gain", 9}}, CINE_LINE},
    Diagram{"NoSuchOpacity", {{"WFM Opacity Level", 9}}, CINE_LINE}), CaseName{});

TEST_P(DiagramFromSettings, IsAskedFor)
{
    choose(GetParam().chosen);

    tick();

    EXPECT_EQ(ml_wants.choice, GetParam().choice);
}

// Above it Canon's function stops the camera.
TEST_F(ChosenDiagram, WaveformWithGain2xBeginsAtHalfOfTheLevelsAtMost)
{
    choose({{"Waveform Gain", CINE_GAIN_TWO}, {"Y Position", 6}});

    tick();

    EXPECT_EQ(ml_wants.choice, waveform(NORMAL, CINE_GAIN_TWO, RIGHT) | CINE_Y(CINE_Y_TWICE_MOST));
}

TEST_F(ChosenDiagram, VectorscopeWithGain4xIsAlwaysNormal)
{
    choose({{"WFM Function", CINE_KIND_VECTOR}, {"Vectorscope Size", FULL}, {"Vectorscope Gain", CINE_GAIN_FOUR}});

    tick();

    EXPECT_EQ(ml_wants.choice, vectorscope(NORMAL, CINE_GAIN_FOUR, RIGHT));
}

TEST_F(ChosenDiagram, HistogramHasTheSizeAndSideOfTheWaveformButNotItsGain)
{
    choose({{"WFM Function", CINE_KIND_HISTOGRAM}, {"Waveform Size", FULL}, {"Waveform Position", LEFT},
        {"Waveform Gain", CINE_GAIN_FOUR}});

    tick();

    EXPECT_EQ(ml_wants.choice, uint32_t(CINE_CHOICE_MAKE(CINE_HISTOGRAM, FULL, 0, LEFT)));
}

TEST_F(CinePage, CanonsHistogramMakesRoomForTheDiagram)
{
    tick();

    EXPECT_EQ(ml_wants.no_histogram, 1u);
}

TEST_F(CinePage, CanonsHistogramStaysWhenTheUserWantsIt)
{
    row("Canon Histogram") = 1;

    tick();

    EXPECT_EQ(ml_wants.no_histogram, 0u);
}

// The place in the height of the picture, 0 to 65535: the line stays where it is in a movie with more lines.
struct Line {
    const char *name;
    int kept;
    uint32_t place;
};

class SelectedLine : public CinePage, public WithParamInterface<Line> {};

INSTANTIATE_TEST_SUITE_P(Is, SelectedLine, Values(
    Line{"First", 0, 0}, Line{"Last", 1079, 65475}, Line{"MiddleWhenThereIsNoSuchLine", 1080, 0x8000}), CaseName{});

TEST_P(SelectedLine, IsPassedOnAsAPlaceInTheHeight)
{
    row("Select Line") = GetParam().kept;

    tick();

    EXPECT_EQ(cine_selected_line, GetParam().place);
}

// ---- Magic Lantern's own diagrams ----

// The chip has no power for its unit in photo mode.
class OwnDiagram : public CinePage {
protected:
    OwnDiagram()
    {
        ml.movie = 0;
        row("WFM: LCD") = 1;
    }
};

TEST_F(OwnDiagram, RestsInAMovie)
{
    ml.movie = 1;

    tick();

    EXPECT_EQ(own_tools().waveform, 0);
    EXPECT_EQ(own_tools().vectorscope, 0);
}

TEST_F(OwnDiagram, IsTheWaveformInPhotoMode)
{
    tick();

    EXPECT_EQ(own_tools().waveform, 1);
    EXPECT_EQ(own_tools().waveform_size, 0);
    EXPECT_EQ(own_tools().vectorscope, 0);
}

TEST_F(OwnDiagram, HasItsLargerSizeForFullscreen)
{
    row("Waveform Size") = FULL;

    tick();

    EXPECT_EQ(own_tools().waveform, 1);
    EXPECT_EQ(own_tools().waveform_size, 1);
}

TEST_F(OwnDiagram, IsNotInTheViewfinderWhenOnlyTheRearScreenIsOn)
{
    pc_display = 1;

    tick();

    EXPECT_EQ(own_tools().waveform, 0);
}

TEST_F(OwnDiagram, IsInTheViewfinderWhenItIsOnThere)
{
    pc_display = 1;
    row("WFM: VF") = 1;

    tick();

    EXPECT_EQ(own_tools().waveform, 1);
}

TEST_F(OwnDiagram, IsTheVectorscopeWithItsGain)
{
    choose({{"WFM Function", CINE_KIND_VECTOR}, {"Vectorscope Gain", CINE_GAIN_FOUR}});

    tick();

    EXPECT_EQ(own_tools().waveform, 0);
    EXPECT_EQ(own_tools().vectorscope, 1);
    EXPECT_EQ(own_tools().vectorscope_gain, 2);
}

// Magic Lantern's vectorscope has only one size.
TEST_F(OwnDiagram, IsTheVectorscopeAlsoWithFullscreen)
{
    choose({{"WFM Function", CINE_KIND_VECTOR}, {"Vectorscope Gain", CINE_GAIN_TWO}, {"Vectorscope Size", FULL}});

    tick();

    EXPECT_EQ(own_tools().vectorscope, 1);
    EXPECT_EQ(own_tools().vectorscope_gain, 1);
}

TEST_F(OwnDiagram, IsNoneForTheHistogram)
{
    row("WFM Function") = CINE_KIND_HISTOGRAM;

    tick();

    EXPECT_EQ(own_tools().waveform, 0);
    EXPECT_EQ(own_tools().vectorscope, 0);
}

TEST_F(OwnDiagram, IsNoneForTheCieDiagram)
{
    row("WFM Function") = CINE_KIND_CIE;

    tick();

    EXPECT_EQ(own_tools().waveform, 0);
    EXPECT_EQ(own_tools().vectorscope, 0);
}

// Two rows for one thing would disagree.
struct OldRow {
    const char *name;
    const char *row;
    int movie, hidden;
};

class RowOnThePageOverlay : public CinePage, public WithParamInterface<OldRow> {};

INSTANTIATE_TEST_SUITE_P(Of, RowOnThePageOverlay, Values(
    OldRow{"WaveformInAMovie", "Waveform", 1, 1}, OldRow{"WaveformInPhotoMode", "Waveform", 0, 1},
    OldRow{"VectorscopeInAMovie", "Vectorscope", 1, 1}, OldRow{"VectorscopeInPhotoMode", "Vectorscope", 0, 1},
    OldRow{"HistogramInAMovie", "Histogram", 1, 1}, OldRow{"HistogramInPhotoMode", "Histogram", 0, 0},
    OldRow{"ZebrasInAMovie", "Zebras", 1, 0}), CaseName{});

TEST_P(RowOnThePageOverlay, IsHiddenWhereThePageCineHasTheSame)
{
    ml.movie = GetParam().movie;

    tick();

    EXPECT_EQ(ml_row_hidden(GetParam().row), GetParam().hidden);
}

// ---- the Canon-style menu and the quick row ----

TEST_F(CinePage, NewCameraGetsTheEntryInCanonsMenuAndTheQuickRow)
{
    tick();

    EXPECT_EQ(ml_wants.entry, 1u);
    EXPECT_EQ(ml_wants.row, 1u);
}

class QuickRow : public CinePage {
protected:
    QuickRow()
    {
        other(CINE_OTHER_ENTRY) = 0;
        setting(CINE_SET_QUICK_BAR) = 0;
        setting(CINE_SET_QUICK_BUTTON) = CINE_BUTTON_OFF;
        setting(CINE_SET_SCOPE_TAP) = CINE_TAP_OFF;
    }
};

TEST_F(QuickRow, IsNotWantedWhenNothingUsesIt)
{
    tick();

    EXPECT_EQ(ml_wants.entry, 0u);
    EXPECT_EQ(ml_wants.row, 0u);
}

struct Reason {
    const char *name;
    uint32_t setting;
    int value;
};

class QuickRowFor : public QuickRow, public WithParamInterface<Reason> {};

INSTANTIATE_TEST_SUITE_P(One, QuickRowFor, Values(
    Reason{"QuickBar", CINE_SET_QUICK_BAR, 1}, Reason{"Button", CINE_SET_QUICK_BUTTON, CINE_BUTTON_SET},
    Reason{"TapOnTheDiagram", CINE_SET_SCOPE_TAP, CINE_TAP_TWICE}), CaseName{});

TEST_P(QuickRowFor, IsWantedWithoutTheEntryInCanonsMenu)
{
    setting(GetParam().setting) = GetParam().value;

    tick();

    EXPECT_EQ(ml_wants.entry, 0u);
    EXPECT_EQ(ml_wants.row, 1u);
}

// A finger can take hold of it again.
TEST_F(QuickRow, IsWantedForADiagramThatWasMoved)
{
    other(CINE_OTHER_PLACE_VECTOR) = CINE_PLACE(400u, 200u);

    tick();

    EXPECT_EQ(ml_wants.row, 1u);
}

// ---- the row "Open Canon-Style Menu" ----

// Magic Lantern's menu closes first. Canon takes its button MENU only when the live picture is back.
class OpenCanonStyleMenu : public CinePage {
protected:
    static void press()
    {
        ml.menu_open = 1;
        page_row_press(nullptr, "Open Canon-Style Menu", 1);
    }
};

TEST_F(OpenCanonStyleMenu, ClosesMagicLanternsMenuFirst)
{
    press();

    EXPECT_EQ(ml.menus_closed, 1u);
    EXPECT_EQ(ml.menu_open, 0);
    EXPECT_EQ(ml.menu_presses, 0u);
}

TEST_F(OpenCanonStyleMenu, DoesNothingWithoutTheEntryInCanonsMenu)
{
    other(CINE_OTHER_ENTRY) = 0;

    press();
    ml.menu_open = 0;
    pass_time(3000);

    EXPECT_EQ(ml.menus_closed, 0u);
    EXPECT_EQ(ml.menu_presses, 0u);
}

TEST_F(OpenCanonStyleMenu, DoesNothingBeforeCanonsMenuIsReadyForIt)
{
    ml_wants.hooks = 0;

    press();

    EXPECT_EQ(ml.menus_closed, 0u);
}

TEST_F(OpenCanonStyleMenu, WaitsUntilTheLivePictureWasThereForHalfASecond)
{
    press();

    pass_time(400);

    EXPECT_EQ(ml.menu_presses, 0u);
}

TEST_F(OpenCanonStyleMenu, OpensAfterHalfASecondOnce)
{
    press();

    pass_time(6600);

    EXPECT_EQ(ml.menu_presses, 1u);
}

TEST_F(OpenCanonStyleMenu, BeginsTheWaitAnewAfterAnInterruption)
{
    press();
    pass_time(400);
    ml.idle = 0;
    pass_time(200);
    ml.idle = 1;

    pass_time(400);

    EXPECT_EQ(ml.menu_presses, 0u);
}

TEST_F(OpenCanonStyleMenu, OpensAfterAnInterruption)
{
    press();
    pass_time(400);
    ml.idle = 0;
    pass_time(200);
    ml.idle = 1;

    pass_time(600);

    EXPECT_EQ(ml.menu_presses, 1u);
}

TEST_F(OpenCanonStyleMenu, OpensWhenTheLiveViewComesLate)
{
    press();
    lv = 0;
    pass_time(2000);
    lv = 1;

    pass_time(1000);

    EXPECT_EQ(ml.menu_presses, 1u);
}

TEST_F(OpenCanonStyleMenu, GivesUpWhenNoLiveViewComes)
{
    press();
    lv = 0;
    pass_time(6000);
    lv = 1;

    pass_time(3000);

    EXPECT_EQ(ml.menu_presses, 0u);
}

TEST_F(OpenCanonStyleMenu, GivesUpWhileMagicLanternsMenuIsOpenAgain)
{
    press();
    ml.menu_open = 1;
    pass_time(6000);
    ml.menu_open = 0;

    pass_time(3000);

    EXPECT_EQ(ml.menu_presses, 0u);
}

TEST_F(OpenCanonStyleMenu, OpensAgainForTheNextPress)
{
    press();
    pass_time(1000);
    press();

    pass_time(1000);

    EXPECT_EQ(ml.menu_presses, 2u);
}

TEST_F(OpenCanonStyleMenu, WaitsForTheNextPressToo)
{
    press();
    pass_time(1000);
    press();

    pass_time(400);

    EXPECT_EQ(ml.menu_presses, 1u);
}

TEST_F(OpenCanonStyleMenu, WaitsForAPressAfterItGaveUp)
{
    press();
    ml.menu_open = 1;
    pass_time(4800);
    ml.menu_open = 0;
    pass_time(400);
    press();

    pass_time(400);

    EXPECT_EQ(ml.menu_presses, 0u);
}

TEST_F(OpenCanonStyleMenu, OpensForAPressAfterItGaveUp)
{
    press();
    lv = 0;
    pass_time(6000);
    lv = 1;
    press();

    pass_time(1000);

    EXPECT_EQ(ml.menu_presses, 1u);
}

// ---- diagrams that a finger has moved ----

constexpr uint32_t WAVEFORM_PLACE = CINE_PLACE(400u, 200u), VECTOR_PLACE = CINE_PLACE(500u, 300u);

class MovedDiagrams : public CinePage {
protected:
    MovedDiagrams()
    {
        cine_position_choose(CINE_MOVES_WAVEFORM, WAVEFORM_PLACE);
        cine_position_choose(CINE_MOVES_VECTOR, VECTOR_PLACE);
        tick();
    }
};

TEST_F(CinePage, DiagramsStandAtTheirSidesAtFirst)
{
    tick();

    EXPECT_EQ(cine_position[CINE_MOVES_WAVEFORM], 0u);
    EXPECT_EQ(cine_position[CINE_MOVES_VECTOR], 0u);
}

TEST_F(MovedDiagrams, StandWhereTheFingerHasPutThem)
{
    EXPECT_EQ(cine_position[CINE_MOVES_WAVEFORM], WAVEFORM_PLACE);
    EXPECT_EQ(cine_position[CINE_MOVES_VECTOR], VECTOR_PLACE);
}

TEST_F(MovedDiagrams, AnotherSideBringsOnlyTheWaveformBack)
{
    row("Waveform Position") = 1;

    tick();

    EXPECT_EQ(cine_position[CINE_MOVES_WAVEFORM], 0u);
    EXPECT_EQ(cine_position[CINE_MOVES_VECTOR], VECTOR_PLACE);
}

TEST_F(MovedDiagrams, AnotherSideBringsOnlyTheVectorscopeBack)
{
    row("Vectorscope Position") = 1;

    tick();

    EXPECT_EQ(cine_position[CINE_MOVES_WAVEFORM], WAVEFORM_PLACE);
    EXPECT_EQ(cine_position[CINE_MOVES_VECTOR], 0u);
}

TEST_F(MovedDiagrams, ResetPositionBringsBothBackAndSavesThat)
{
    config_dirty = 0;

    page_row_press(nullptr, "Reset Position", 1);

    EXPECT_EQ(cine_position_read(CINE_MOVES_WAVEFORM), 0u);
    EXPECT_EQ(cine_position_read(CINE_MOVES_VECTOR), 0u);
    EXPECT_EQ(config_dirty, 1);
}

// ---- while the Cine self-test runs ----

// The test says itself what it wants, and changes settings for a moment.
class DuringTheSelfTest : public CinePage {
protected:
    DuringTheSelfTest()
    {
        cine_testkit_running = 1;
        cine_setting_choose(CINE_SET_SCOPE_KIND, CINE_KIND_CIE);
        pass_time(8000);
    }
};

TEST_F(DuringTheSelfTest, ThePageAsksForNothing)
{
    EXPECT_EQ(ml_wants.times, 0u);
}

TEST_F(DuringTheSelfTest, NoSettingIsSaved)
{
    EXPECT_EQ(config_dirty, 0);
}

TEST_F(DuringTheSelfTest, ThePageAsksAgainAfterIt)
{
    cine_testkit_running = 0;

    tick();

    EXPECT_EQ(ml_wants.times, 1u);
}

// ---- tools that cannot work now ----

// The Canon-style menu and the quick row ask this.
class RefusedTool : public CinePage {
protected:
    RefusedTool() { cine_memory.state = CINE_MEMORY_NO_CHANGE; }
    static const char *why(uint32_t which) { return cine_page_why_refused(which); }
};

TEST_F(RefusedTool, IsNoneWhenNothingIsInTheWay)
{
    EXPECT_STREQ(why(CINE_SET_SCOPE_REAR), nullptr);
    EXPECT_STREQ(why(CINE_SET_SCOPE_FINDER), nullptr);
    EXPECT_STREQ(why(CINE_SET_FALSE_COLOR), nullptr);
}

TEST_F(RefusedTool, IsTheDiagramWhileCanonUsesItsMemory)
{
    cine_memory.state = CINE_MEMORY_USED;

    EXPECT_STREQ(why(CINE_SET_SCOPE_REAR), cine_reason_text(CINE_MEMORY_TAKEN));
    EXPECT_STREQ(why(CINE_SET_SCOPE_FINDER), cine_reason_text(CINE_MEMORY_TAKEN));
}

TEST_F(RefusedTool, IsTheDiagramNoMoreWhenItsMemoryIsFreeAgain)
{
    cine_memory.state = CINE_MEMORY_USED;
    ASSERT_STREQ(why(CINE_SET_SCOPE_REAR), cine_reason_text(CINE_MEMORY_TAKEN));

    cine_memory.state = CINE_MEMORY_NO_CHANGE;

    EXPECT_STREQ(why(CINE_SET_SCOPE_REAR), nullptr);
}

TEST_F(RefusedTool, IsNotTheSizeOfTheDiagram)
{
    cine_memory.state = CINE_MEMORY_USED;

    EXPECT_STREQ(why(CINE_SET_WAVEFORM_SIZE), nullptr);
}

// Magic Lantern's own diagram does not need this memory.
TEST_F(RefusedTool, IsNotTheDiagramInPhotoMode)
{
    cine_memory.state = CINE_MEMORY_USED;
    ml.movie = 0;

    EXPECT_STREQ(why(CINE_SET_SCOPE_REAR), nullptr);
}

TEST_F(RefusedTool, IsFalseColorInPhotoMode)
{
    ml.movie = 0;

    EXPECT_STREQ(why(CINE_SET_FALSE_COLOR), cine_reason_text(CINE_PHOTO));
}

TEST_F(RefusedTool, IsNotFalseColorWhenItIsOnForPhotos)
{
    ml.movie = 0;
    row("Photo mode", "False Color") = 1;

    EXPECT_STREQ(why(CINE_SET_FALSE_COLOR), nullptr);
}
