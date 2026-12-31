// The quick row on the rear screen: when it is there, what its buttons say, and what a finger on each of them changes. The settings are those of
// the page Cine, and the pages of the menu are the real ones too.
// How to run it: README.md
// FROM: cine_page.c cine_page_rows.c cine_waveform.c cine_waveform_driver.c cine_waveform_layer_driver.c cine_waveform_program.c cine_waveform_open_driver.c
// FROM: cine_waveform_plan.c cine_crc.c cine_scale.c cine_trace.c cine_drawn.c cine_cie.c cine_false_color.c cine_level_ranges_driver.c cine_markers.c
// FROM: cine_markers_plan.c cine_menu_settings.c cine_memory.c cine_testkit_log.c cine_menu.c cine_menu_form.c cine_menu_rows.c cine_menu_digits.c
// FROM: cine_menu_number.c cine_menu_number_form.c cine_dialog.c cine_dialog_table.c cine_dialog_items.c cine_quick_drag.c cine_quick_hint.c
// FROM: cine_quick_hold.c cine_quick_items.c cine_quick_keys.c cine_quick_line.c cine_quick_menu.c cine_quick_row.c cine_quick_tap.c cine_quick_touch.c
// FROM: cine_panel.c cine_panel_go.c cine_panel_lines.c fake_magic_lantern.c fake_canon_dialog.c fake_canon_menu.c
#include "case_name.h"
#include "fake_quick_screen.h"

using testing::ElementsAre;
using testing::IsEmpty;
using testing::SizeIs;
using testing::Values;
using testing::WithParamInterface;

constexpr uint32_t OURS = 1, CANONS = 0;

// ---- the symbol ----

TEST_F(QuickRowOnRearScreen, OnlyTheSymbolIsThereWhileTheRowIsClosed)
{
    EXPECT_THAT(items(), SizeIs(2));  // a button and the picture on it
    EXPECT_THAT(buttons(), IsEmpty());
}

TEST_F(QuickRowOnRearScreen, FingerBesideTheSymbolIsCanons)
{
    EXPECT_EQ(tap({40, 40}), CANONS);
}

TEST_F(QuickRowOnRearScreen, TapOnTheSymbolOpensTheRow)
{
    EXPECT_EQ(tap(SYMBOL), OURS);

    EXPECT_THAT(buttons(), ElementsAre("WFM Off", "Wave- form", "Vector- scope", "Histo- gram", "CIE", "Marks", "Menu"));
}

TEST_F(QuickRowOnRearScreen, SecondTapOnTheSymbolClosesTheRow)
{
    open();

    tap(SYMBOL);

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_CLOSED);
    EXPECT_THAT(items(), SizeIs(2));
}

TEST_F(QuickRowOnRearScreen, QuickBarOffTakesTheSymbolAway)
{
    setting(CINE_SET_QUICK_BAR) = 0;
    wait(12);

    EXPECT_FALSE(row_is_on_screen());
    EXPECT_EQ(tap(SYMBOL), CANONS);
}

TEST_F(QuickRowOnRearScreen, DepthOfFieldButtonOpensTheRowWithoutTheSymbolToo)
{
    setting(CINE_SET_QUICK_BAR) = 0;

    hold_dof_button(LONG);

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_FIRST);
    EXPECT_TRUE(row_is_on_screen());
}

// ---- the buttons of each row ----

struct Row {
    const char *name;
    uint32_t row;
    std::map<uint32_t, int> settings;
    std::vector<std::string> buttons;
};

class ButtonsOfTheRow : public QuickRowOnRearScreen, public WithParamInterface<Row> {};

INSTANTIATE_TEST_SUITE_P(With, ButtonsOfTheRow, Values(
    Row{"Waveform", QUICK_FIRST, {{CINE_SET_SCOPE_REAR, 1}},
        {"WFM Off", "Wave- form", "Vector- scope", "Histo- gram", "CIE", "Marks", "Place Locked", "< Left", "Size Normal", "Menu"}},
    // It fills the screen, so there is no other place for it.
    Row{"WaveformInFullscreen", QUICK_FIRST, {{CINE_SET_SCOPE_REAR, 1}, {CINE_SET_WAVEFORM_SIZE, CINE_FULLSCREEN}},
        {"WFM Off", "Wave- form", "Vector- scope", "Histo- gram", "CIE", "Marks", "Full- screen", "Menu"}},
    Row{"TypesOfTheWaveform", QUICK_WAVEFORM, {{CINE_SET_SCOPE_REAR, 1}, {CINE_SET_WAVEFORM_GAIN, CINE_GAIN_FOUR}},
        {"Back", "Line", "Line +Spot", "Select Line", "RGB", "YPbPr", "Gain 4x", "Menu"}},
    Row{"TypesOfTheVectorscope", QUICK_VECTOR, {{CINE_SET_SCOPE_REAR, 1}, {CINE_SET_SCOPE_KIND, CINE_KIND_VECTOR}},
        {"Back", "Normal", "Spot", "Lines", "Gain 1x", "Menu"}},
    Row{"SelectLine", QUICK_LINE_NUMBER, {{CINE_SET_SCOPE_REAR, 1}, {CINE_SET_WAVEFORM_TYPE, CINE_TYPE_ONE_LINE}},
        {"Back", "Up 10", "Up 1", "Line 540", "Down 1", "Down 10"}}), CaseName{});

TEST_P(ButtonsOfTheRow, SayWhatIsChosen)
{
    change(GetParam().settings);

    open(GetParam().row);

    EXPECT_EQ(buttons(), GetParam().buttons);
}

// ---- what a tap on a button changes ----

struct Press {
    const char *name;
    uint32_t row;
    std::map<uint32_t, int> before;
    const char *button;
    std::map<uint32_t, int> changes;  // nothing else may change
};
constexpr uint32_t ON = CINE_SET_SCOPE_REAR, KIND = CINE_SET_SCOPE_KIND, TYPE = CINE_SET_WAVEFORM_TYPE, GAIN = CINE_SET_WAVEFORM_GAIN,
                   SIDE = CINE_SET_WAVEFORM_SIDE, SIZE = CINE_SET_WAVEFORM_SIZE;

class PressedButton : public QuickRowOnRearScreen, public WithParamInterface<Press> {};

INSTANTIATE_TEST_SUITE_P(For, PressedButton, Values(
    Press{"Waveform", QUICK_FIRST, {}, "Wave- form", {{ON, 1}}},
    Press{"WaveformInPlaceOfTheHistogram", QUICK_FIRST, {{ON, 1}, {KIND, CINE_KIND_HISTOGRAM}}, "Wave- form", {{KIND, CINE_KIND_WAVEFORM}}},
    Press{"Vectorscope", QUICK_FIRST, {}, "Vector- scope", {{ON, 1}, {KIND, CINE_KIND_VECTOR}}},
    Press{"VectorscopeInPlaceOfTheWaveform", QUICK_FIRST, {{ON, 1}}, "Vector- scope", {{KIND, CINE_KIND_VECTOR}}},
    Press{"Histogram", QUICK_FIRST, {}, "Histo- gram", {{ON, 1}, {KIND, CINE_KIND_HISTOGRAM}}},
    Press{"CieDiagram", QUICK_FIRST, {}, "CIE", {{ON, 1}, {KIND, CINE_KIND_CIE}}},
    Press{"NoDiagram", QUICK_FIRST, {{ON, 1}, {KIND, CINE_KIND_VECTOR}}, "WFM Off", {{ON, 0}}},
    Press{"Markers", QUICK_FIRST, {}, "Marks", {{CINE_SET_MARKERS, 1}}},
    Press{"NoMarkers", QUICK_FIRST, {{CINE_SET_MARKERS, 1}}, "Marks", {{CINE_SET_MARKERS, 0}}},
    Press{"TheLeftSide", QUICK_FIRST, {{ON, 1}}, "< Left", {{SIDE, 1}}},
    Press{"TheRightSide", QUICK_FIRST, {{ON, 1}, {SIDE, 1}}, "Right >", {{SIDE, 0}}},
    Press{"TheLeftSideOfTheVectorscope", QUICK_FIRST, {{ON, 1}, {KIND, CINE_KIND_VECTOR}}, "< Left", {{CINE_SET_VECTOR_SIDE, 1}}},
    Press{"SizeTwice", QUICK_FIRST, {{ON, 1}}, "Size Normal", {{SIZE, CINE_TWICE}}},
    Press{"Fullscreen", QUICK_FIRST, {{ON, 1}, {SIZE, CINE_TWICE}}, "Size 2x", {{SIZE, CINE_FULLSCREEN}}},
    Press{"SizeNormal", QUICK_FIRST, {{ON, 1}, {SIZE, CINE_FULLSCREEN}}, "Full- screen", {{SIZE, CINE_NORMAL}}},
    Press{"SizeOfTheVectorscope", QUICK_FIRST, {{ON, 1}, {KIND, CINE_KIND_VECTOR}}, "Size Normal", {{CINE_SET_VECTOR_SIZE, CINE_TWICE}}},
    Press{"FullscreenOfTheVectorscope", QUICK_FIRST, {{ON, 1}, {KIND, CINE_KIND_VECTOR}, {CINE_SET_VECTOR_SIZE, CINE_TWICE}}, "Size 2x",
          {{CINE_SET_VECTOR_SIZE, CINE_FULLSCREEN}}}),
    CaseName{});
INSTANTIATE_TEST_SUITE_P(ForType, PressedButton, Values(
    Press{"LineAndSpot", QUICK_WAVEFORM, {{ON, 1}}, "Line +Spot", {{TYPE, CINE_TYPE_SPOT}}},
    Press{"SelectLine", QUICK_WAVEFORM, {{ON, 1}}, "Select Line", {{TYPE, CINE_TYPE_ONE_LINE}}},
    Press{"Rgb", QUICK_WAVEFORM, {{ON, 1}}, "RGB", {{TYPE, CINE_TYPE_RGB}}},
    Press{"Ypbpr", QUICK_WAVEFORM, {{ON, 1}}, "YPbPr", {{TYPE, CINE_TYPE_YPBPR}}},
    Press{"Line", QUICK_WAVEFORM, {{ON, 1}, {TYPE, CINE_TYPE_RGB}}, "Line", {{TYPE, CINE_TYPE_LINE}}},
    Press{"SpotOfTheVectorscope", QUICK_VECTOR, {{ON, 1}, {KIND, CINE_KIND_VECTOR}}, "Spot", {{CINE_SET_VECTOR_TYPE, 1}}},
    Press{"NormalVectorscope", QUICK_VECTOR, {{ON, 1}, {KIND, CINE_KIND_VECTOR}, {CINE_SET_VECTOR_TYPE, 1}}, "Normal", {{CINE_SET_VECTOR_TYPE, 0}}},
    Press{"LinesOfTheVectorscope", QUICK_VECTOR, {{ON, 1}, {KIND, CINE_KIND_VECTOR}}, "Lines", {{CINE_SET_VECTOR_LINES, 1}}},
    Press{"NoLinesOfTheVectorscope", QUICK_VECTOR, {{ON, 1}, {KIND, CINE_KIND_VECTOR}, {CINE_SET_VECTOR_LINES, 1}}, "Lines",
          {{CINE_SET_VECTOR_LINES, 0}}}), CaseName{});
INSTANTIATE_TEST_SUITE_P(ForGain, PressedButton, Values(
    Press{"Two", QUICK_WAVEFORM, {{ON, 1}}, "Gain 1x", {{GAIN, CINE_GAIN_TWO}}},
    Press{"Four", QUICK_WAVEFORM, {{ON, 1}, {GAIN, CINE_GAIN_TWO}}, "Gain 2x", {{GAIN, CINE_GAIN_FOUR}}},
    Press{"None", QUICK_WAVEFORM, {{ON, 1}, {GAIN, CINE_GAIN_FOUR}}, "Gain 4x", {{GAIN, CINE_GAIN_NONE}}},
    Press{"TwoOfTheVectorscope", QUICK_VECTOR, {{ON, 1}, {KIND, CINE_KIND_VECTOR}}, "Gain 1x", {{CINE_SET_VECTOR_GAIN, CINE_GAIN_TWO}}},
    // A vectorscope of twice the size has no gain 4x.
    Press{"NoneOfALargeVectorscope", QUICK_VECTOR,
          {{ON, 1}, {KIND, CINE_KIND_VECTOR}, {CINE_SET_VECTOR_SIZE, CINE_TWICE}, {CINE_SET_VECTOR_GAIN, CINE_GAIN_TWO}}, "Gain 2x",
          {{CINE_SET_VECTOR_GAIN, CINE_GAIN_NONE}}}), CaseName{});

TEST_P(PressedButton, ChangesOnlyThisSetting)
{
    change(GetParam().before);
    open(GetParam().row);
    const Settings before = all_settings();

    EXPECT_EQ(press(GetParam().button), OURS);

    EXPECT_EQ(changes_since(before), GetParam().changes);
}

// A page of the menu that is about to open wins: Canon's task writes the settings then.
class ButtonWhileAPageOpens : public QuickRowOnRearScreen, public WithParamInterface<Press> {};

INSTANTIATE_TEST_SUITE_P(Is, ButtonWhileAPageOpens, Values(
    Press{"Waveform", QUICK_FIRST, {}, "Wave- form", {}}, Press{"Off", QUICK_FIRST, {{ON, 1}}, "WFM Off", {}},
    Press{"Markers", QUICK_FIRST, {}, "Marks", {}}, Press{"Size", QUICK_FIRST, {{ON, 1}}, "Size Normal", {}},
    Press{"TypeOfTheWaveform", QUICK_WAVEFORM, {{ON, 1}}, "RGB", {}}), CaseName{});

TEST_P(ButtonWhileAPageOpens, ChangesNothing)
{
    change(GetParam().before);
    open(GetParam().row);
    const Settings before = all_settings();
    cine_menu_state.entering = 1;

    press(GetParam().button);

    EXPECT_EQ(changes_since(before), Settings{});
    cine_menu_state.entering = 0;
}

// Without a diagram there is nothing to place, and its button leaves a gap.
TEST_F(QuickRowOnRearScreen, EmptyPlaceDoesNothing)
{
    open();
    const Settings before = all_settings();
    const Spot beside_menu = {place_of("Menu").x - QUICK_WIDTH, place_of("Menu").y};

    EXPECT_EQ(tap(beside_menu), OURS);

    EXPECT_EQ(changes_since(before), Settings{});
    EXPECT_EQ(cine_quick_row_state.row, +QUICK_FIRST);
}

TEST_F(QuickRowOnRearScreen, ButtonWorksAgainAfterThePage)
{
    open();
    cine_menu_state.entering = 1;
    press("Marks");
    cine_menu_state.entering = 0;

    press("Marks");

    EXPECT_EQ(setting(CINE_SET_MARKERS), 1);
}

// ---- from one row to another ----

struct Next {
    const char *name;
    uint32_t row;
    std::map<uint32_t, int> settings;
    const char *button;
    uint32_t next;
};

class NextRow : public QuickRowOnRearScreen, public WithParamInterface<Next> {};

INSTANTIATE_TEST_SUITE_P(After, NextRow, Values(
    Next{"WaveformThatIsOn", QUICK_FIRST, {{ON, 1}}, "Wave- form", QUICK_WAVEFORM},
    Next{"WaveformThatIsOff", QUICK_FIRST, {}, "Wave- form", QUICK_FIRST},
    Next{"WaveformInPlaceOfTheHistogram", QUICK_FIRST, {{ON, 1}, {KIND, CINE_KIND_HISTOGRAM}}, "Wave- form", QUICK_FIRST},
    Next{"VectorscopeThatIsOn", QUICK_FIRST, {{ON, 1}, {KIND, CINE_KIND_VECTOR}}, "Vector- scope", QUICK_VECTOR},
    Next{"VectorscopeInPlaceOfTheCieDiagram", QUICK_FIRST, {{ON, 1}, {KIND, CINE_KIND_CIE}}, "Vector- scope", QUICK_FIRST},
    Next{"SelectLineThatIsChosen", QUICK_WAVEFORM, {{ON, 1}, {TYPE, CINE_TYPE_ONE_LINE}}, "Select Line", QUICK_LINE_NUMBER},
    Next{"SelectLineThatIsNotChosen", QUICK_WAVEFORM, {{ON, 1}}, "Select Line", QUICK_WAVEFORM},
    Next{"BackFromTheWaveform", QUICK_WAVEFORM, {{ON, 1}}, "Back", QUICK_FIRST},
    Next{"BackFromTheVectorscope", QUICK_VECTOR, {{ON, 1}, {KIND, CINE_KIND_VECTOR}}, "Back", QUICK_FIRST},
    Next{"BackFromTheNumberOfTheLine", QUICK_LINE_NUMBER, {{ON, 1}, {TYPE, CINE_TYPE_ONE_LINE}}, "Back", QUICK_WAVEFORM},
    Next{"Menu", QUICK_FIRST, {}, "Menu", QUICK_CLOSED}), CaseName{});

TEST_P(NextRow, IsTheOneOfTheButton)
{
    change(GetParam().settings);
    open(GetParam().row);

    press(GetParam().button);

    EXPECT_EQ(cine_quick_row_state.row, GetParam().next);
}

// ---- the button Menu ----

TEST_F(QuickRowOnRearScreen, MenuPressesCanonsMenuKey)
{
    open();

    press("Menu");

    EXPECT_EQ(canon.posts, 2u);
    EXPECT_EQ(canon.posted[0].code, MENU);
    EXPECT_EQ(canon.posted[1].code, MENU_FREE);
}

TEST_F(QuickRowOnRearScreen, MenuOpensOurPageInCanonsMenu)
{
    open();
    press("Menu");

    canon_menu_opens();
    wait(60);

    EXPECT_EQ(canon.pages, 1u);
    EXPECT_FALSE(row_is_on_screen());
}

// Canon opens no menu then.
TEST_F(QuickRowOnRearScreen, MenuOpensThePanelInAClip)
{
    ram(CINE_CLIP) = CINE_CLIP_RECORDS;
    open();

    press("Menu");

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_PANEL);
    EXPECT_EQ(canon.posts, 0u);
}

TEST_F(QuickRowOnRearScreen, OtherButtonsWorkInAClip)
{
    ram(CINE_CLIP) = CINE_CLIP_RECORDS;
    open();

    press("Vector- scope");

    EXPECT_EQ(setting(CINE_SET_SCOPE_REAR), 1);
}

// ---- the line of Select Line ----

class RowOfSelectLine : public QuickRowOnRearScreen {
protected:
    void SetUp() override
    {
        QuickRowOnRearScreen::SetUp();
        change({{CINE_SET_SCOPE_REAR, 1}, {CINE_SET_WAVEFORM_TYPE, CINE_TYPE_ONE_LINE}});
        open(QUICK_LINE_NUMBER);
    }
    static int line() { return other(CINE_OTHER_LINE); }
    static void set_line(int to)
    {
        other(CINE_OTHER_LINE) = to;
        wait(12);
    }
    static constexpr int MIDDLE = CINE_LINE_MIDDLE;
};

struct Step {
    const char *name, *button;
    int from, to;
};

class ButtonForTheLine : public RowOfSelectLine, public WithParamInterface<Step> {};

INSTANTIATE_TEST_SUITE_P(Goes, ButtonForTheLine, Values(
    Step{"TenUp", "Up 10", 540, 530}, Step{"OneUp", "Up 1", 540, 539}, Step{"TenDown", "Down 10", 540, 550},
    Step{"OneDown", "Down 1", 540, 541}, Step{"ToTheMiddle", "Line 550", 550, 540}, Step{"ToTheFirstLine", "Up 10", 4, 0},
    Step{"NotAboveTheFirstLine", "Up 1", 0, 0}, Step{"ToTheLastLine", "Down 10", CINE_LINES - 4, CINE_LINES - 1},
    Step{"NotBelowTheLastLine", "Down 1", CINE_LINES - 1, CINE_LINES - 1}), CaseName{});

TEST_P(ButtonForTheLine, WithEachPress)
{
    set_line(GetParam().from);

    press(GetParam().button);

    EXPECT_EQ(line(), GetParam().to);
}

TEST_F(RowOfSelectLine, HeldButtonGoesOnByItself)
{
    touch(FINGER_DOWN, place_of("Up 1"));
    wait(80);

    EXPECT_THAT(MIDDLE - line(), testing::AllOf(testing::Ge(5), testing::Le(12)));
}

TEST_F(RowOfSelectLine, HeldButtonWaitsAtTheBeginning)
{
    touch(FINGER_DOWN, place_of("Up 1"));
    wait(20);

    EXPECT_EQ(line(), MIDDLE);
}

TEST_F(RowOfSelectLine, ReleaseAfterThatIsNoPress)
{
    const Spot button = place_of("Up 1");
    touch(FINGER_DOWN, button);
    wait(80);
    const int held = line();
    touch(FINGER_UP, button);
    wait(12);

    EXPECT_EQ(line(), held);
}

TEST_F(RowOfSelectLine, NextPressCountsAfterAHeldOne)
{
    const Spot button = place_of("Up 1");
    touch(FINGER_DOWN, button);
    wait(80);
    touch(FINGER_UP, button);
    wait(12);
    const int held = line();

    tap(button);

    EXPECT_EQ(line(), held - 1);
}

struct Beside {
    const char *name;
    uint32_t right, below;
};

class FingerBesideTheButton : public RowOfSelectLine, public WithParamInterface<Beside> {
protected:
    void SetUp() override
    {
        RowOfSelectLine::SetUp();
        button = place_of("Up 1");
        touch(FINGER_DOWN, button);
        wait(40);
        touch(FINGER_MOVED, {button.x + GetParam().right, button.y + GetParam().below});
        wait(3);
        line_there = line();
    }
    Spot button = {};
    int line_there = 0;
};

INSTANTIATE_TEST_SUITE_P(Is, FingerBesideTheButton, Values(Beside{"OnTheNextButton", 80, 0}, Beside{"BelowTheRow", 0, 60}), CaseName{});

TEST_P(FingerBesideTheButton, MovesTheLineNoMore)
{
    wait(60);

    EXPECT_EQ(line(), line_there);
}

TEST_P(FingerBesideTheButton, WaitsAgainWhenItComesBack)
{
    touch(FINGER_MOVED, button);
    wait(10);
    EXPECT_EQ(line(), line_there);
    wait(40);
    EXPECT_LT(line(), line_there);
}

TEST_F(RowOfSelectLine, HeldBackButtonDoesNothingByItself)
{
    touch(FINGER_DOWN, place_of("Back"));
    wait(45);

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_LINE_NUMBER);
}

TEST_F(RowOfSelectLine, HeldNumberDoesNothingByItself)
{
    set_line(550);

    touch(FINGER_DOWN, place_of("Line 550"));
    wait(80);

    EXPECT_EQ(line(), 550);
}

TEST_F(RowOfSelectLine, LineStaysWhileAPageOfTheMenuOpens)
{
    cine_menu_state.entering = 1;

    press("Up 10");

    EXPECT_EQ(line(), MIDDLE);
    cine_menu_state.entering = 0;
}

// ---- Place: a finger moves the diagram ----

class DiagramOnRearScreen : public QuickRowOnRearScreen {
protected:
    void SetUp() override
    {
        QuickRowOnRearScreen::SetUp();
        setting(CINE_SET_SCOPE_REAR) = 1;
        show_diagram(CINE_LINE);
        uint32_t size[2];
        cine_plan_size(&cine_waveform_state.plan, size);
        middle = {(cine_waveform_state.plan.home[0] + size[0] / 2) * CANON_STEPS_WIDE / CINE_REAR_WIDTH,
                  (cine_waveform_state.plan.home[1] + size[1] / 2) * CANON_STEPS_HIGH / CINE_REAR_HEIGHT};
    }
    void drag_to_the_left() const
    {
        touch(FINGER_DOWN, middle);
        wait(2);
        touch(FINGER_MOVED, {middle.x - 100, middle.y});
        wait(2);
        touch(FINGER_UP, {middle.x - 100, middle.y});
        wait(5);
    }
    Spot middle = {};
};

TEST_F(DiagramOnRearScreen, TapOnItChangesItsSize)
{
    EXPECT_EQ(tap(middle), OURS);

    EXPECT_EQ(setting(CINE_SET_WAVEFORM_SIZE), CINE_TWICE);
}

TEST_F(DiagramOnRearScreen, LockedOneStays)
{
    open();

    drag_to_the_left();

    EXPECT_EQ(cine_position_read(0), 0u);
}

TEST_F(DiagramOnRearScreen, FreeOneFollowsTheFinger)
{
    open();
    press("Place Locked");

    drag_to_the_left();

    EXPECT_NE(cine_position_read(0), 0u);
    EXPECT_EQ(setting(CINE_SET_WAVEFORM_SIZE), CINE_NORMAL);
}

TEST_F(DiagramOnRearScreen, SecondPressLocksItAgain)
{
    open();

    press("Place Locked");
    press("Place Free");

    EXPECT_FALSE(cine_quick_row_state.free);
}

TEST_F(DiagramOnRearScreen, FullscreenLocksIt)
{
    open();
    press("Place Locked");

    setting(CINE_SET_WAVEFORM_SIZE) = CINE_FULLSCREEN;
    wait(12);

    EXPECT_FALSE(cine_quick_row_state.free);
}

TEST_F(DiagramOnRearScreen, ClosedRowLocksItAndKeepsItsPlace)
{
    open();
    press("Place Locked");
    drag_to_the_left();
    const uint32_t place = cine_position_read(0);

    tap(SYMBOL);

    EXPECT_FALSE(cine_quick_row_state.free);
    EXPECT_EQ(cine_position_read(0), place);
}

struct Under {
    const char *name;
    int on, size;
    bool ground;
};

class GroundOfTheRow : public QuickRowOnRearScreen, public WithParamInterface<Under> {};

INSTANTIATE_TEST_SUITE_P(With, GroundOfTheRow, Values(
    Under{"NormalDiagram", 1, CINE_NORMAL, false}, Under{"LargeDiagram", 1, CINE_TWICE, true},
    Under{"LargeDiagramThatIsOff", 0, CINE_TWICE, false}), CaseName{});

TEST_P(GroundOfTheRow, IsThereWhenADiagramCanLieUnderIt)
{
    change({{CINE_SET_SCOPE_REAR, GetParam().on}, {CINE_SET_WAVEFORM_SIZE, GetParam().size}});

    open();

    EXPECT_EQ(has_ground(), GetParam().ground);
}

TEST_F(QuickRowOnRearScreen, MovedDiagramCanLieUnderTheRow)
{
    setting(CINE_SET_SCOPE_REAR) = 1;
    other(CINE_OTHER_PLACE_WAVEFORM) = CINE_PLACE(400, 400);

    open();

    EXPECT_TRUE(has_ground());
}

// ---- when the row is there: something is in its way for a while ----

struct Reason {
    const char *name;
    uint32_t address, value;
};

class InTheWay : public QuickRowOnRearScreen, public WithParamInterface<Reason> {
protected:
    void SetUp() override
    {
        QuickRowOnRearScreen::SetUp();
        before = ram(GetParam().address);
    }
    static void begins(uint32_t ticks)
    {
        ram(GetParam().address) = GetParam().value;
        wait(ticks);
    }
    void ends() const
    {
        ram(GetParam().address) = before;
        wait(12);
    }
    uint32_t before = 0;
};

constexpr uint32_t SHORT_TIME = 12, LONG_TIME = 200;
INSTANTIATE_TEST_SUITE_P(Is, InTheWay, Values(
    Reason{"NoLivePicture", CANON_LIVE_VIEW_DIALOG, 0}, Reason{"QuickControl", CINE_OVER, 3}, Reason{"AMessage", CINE_OVER, 61},
    Reason{"ADisplayOnACable", CANON_GUI_DISPLAY, 2}, Reason{"CanonsMenu", CINE_GUI_MODE, CANON_GUI_MODE_IS_MENU}), CaseName{});

TEST_P(InTheWay, TakesTheSymbolAway)
{
    begins(SHORT_TIME);

    EXPECT_FALSE(row_is_on_screen());
}

TEST_P(InTheWay, SymbolComesBackAfterwards)
{
    begins(SHORT_TIME);
    ends();

    EXPECT_TRUE(row_is_on_screen());
    EXPECT_EQ(cine_quick_row_state.row, +QUICK_CLOSED);
}

TEST_P(InTheWay, TakesTheOpenRowAway)
{
    open();

    begins(SHORT_TIME);

    EXPECT_FALSE(row_is_on_screen());
}

TEST_P(InTheWay, RowIsAsItWasAfterAShortTime)
{
    open();

    begins(SHORT_TIME);
    ends();

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_FIRST);
    EXPECT_TRUE(row_is_on_screen());
}

TEST_P(InTheWay, RowClosesAfterALongTime)
{
    open();

    begins(LONG_TIME);
    ends();

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_CLOSED);
    EXPECT_TRUE(row_is_on_screen());
}

TEST_P(InTheWay, RowOpensAgainAfterwards)
{
    open();
    begins(LONG_TIME);
    ends();

    tap(SYMBOL);

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_FIRST);
}

TEST_F(QuickRowOnRearScreen, OpenRowDoesNotMoveIntoTheViewfinder)
{
    open();

    ram(CANON_GUI_DISPLAY) = FINDER;
    wait(12);

    EXPECT_FALSE(row_is_on_screen());
}

TEST_F(QuickRowOnRearScreen, NoSymbolInPhotoMode)
{
    canon.movie = 0;
    wait(12);

    EXPECT_FALSE(row_is_on_screen());
}

// The empty INFO page belongs to Magic Lantern's own displays. A word that makes no sense is no such page.
struct InfoPage {
    const char *name;
    uint32_t page, in_use, displays, mode, always_basic;
    bool symbol;
};

class SymbolOnAnInfoPage : public QuickRowOnRearScreen, public WithParamInterface<InfoPage> {};

constexpr uint32_t SOME_MODE = 0x14;
INSTANTIATE_TEST_SUITE_P(That, SymbolOnAnInfoPage, Values(
    InfoPage{"IsEmpty", 0, 1, 0, SOME_MODE, 0, false}, InfoPage{"HasTheBasicDisplays", 0, 1, 0, SOME_MODE, 1, true},
    InfoPage{"IsNotInUse", 0, 0, 0, SOME_MODE, 0, true}, InfoPage{"HasDisplays", 0, 1, 7, SOME_MODE, 0, true},
    InfoPage{"HasAnUnknownNumber", 1000, 1, 0, SOME_MODE, 0, true}, InfoPage{"IsInABasicMode", 0, 1, 0, CANON_MODE_BASIC, 0, true}), CaseName{});

TEST_P(SymbolOnAnInfoPage, IsLeftOutOnlyOnTheEmptyOne)
{
    ram(CANON_INFO_PAGE) = GetParam().page;
    ram(CANON_INFO_PAGES) = GetParam().in_use;
    ram(CANON_INFO_PAGES + 4) = GetParam().displays;
    ram(ram(CINE_CANON_SETTINGS) + CANON_SETTING_MODE) = GetParam().mode;
    ram(ram(CINE_CANON_SETTINGS) + CANON_SETTING_ALWAYS_BASIC) = GetParam().always_basic;
    wait(12);

    EXPECT_EQ(row_is_on_screen(), GetParam().symbol);
}

class WrongAddressOfTheSettings : public QuickRowOnRearScreen, public WithParamInterface<uint32_t> {};

INSTANTIATE_TEST_SUITE_P(Is, WrongAddressOfTheSettings, Values(0u, 2u, 16u, 0x7FFFFFF0u));

TEST_P(WrongAddressOfTheSettings, KeepsTheSymbol)
{
    ram(CANON_INFO_PAGES + 4) = 0;
    ram(CINE_CANON_SETTINGS) = GetParam();
    wait(12);

    EXPECT_TRUE(row_is_on_screen());
}

// ---- what Canon can refuse ----

struct Refusal {
    const char *name;
    struct refusal canon::*what;
    uint32_t answer;
};

class RefusedRow : public QuickRowOnRearScreen, public WithParamInterface<Refusal> {
protected:
    void SetUp() override
    {
        QuickRowOnRearScreen::SetUp();
        const uint32_t live_picture = ram(CANON_LIVE_VIEW_DIALOG);
        ram(CANON_LIVE_VIEW_DIALOG) = 0;
        wait(12);
        ram(CANON_LIVE_VIEW_DIALOG) = live_picture;
        canon.*GetParam().what = {-1, GetParam().answer};
        wait(30);
    }
    static void canon_agrees_again()
    {
        canon.*GetParam().what = {0, 0};
        wait(300);
    }
};

INSTANTIATE_TEST_SUITE_P(By, RefusedRow, Values(
    Refusal{"NoTimer", &canon::timer, 0}, Refusal{"OddTimer", &canon::timer, 0x11}, Refusal{"NoDialog", &canon::create, 0},
    Refusal{"OddDialog", &canon::create, 0x11}), CaseName{});

TEST_P(RefusedRow, LeavesTheFingerToCanon)
{
    EXPECT_FALSE(row_is_on_screen());
    EXPECT_EQ(tap(SYMBOL), CANONS);
}

TEST_P(RefusedRow, StaysAwayAsLongAsCanonRefuses)
{
    wait(1500);

    EXPECT_FALSE(row_is_on_screen());
}

TEST_P(RefusedRow, ComesWhenCanonAgreesAgain)
{
    wait(1500);
    canon_agrees_again();

    EXPECT_EQ(tap(SYMBOL), OURS);
    EXPECT_EQ(cine_quick_row_state.row, +QUICK_FIRST);
}

TEST_F(QuickRowOnRearScreen, CancelledRequestIsMadeOnceMore)
{
    setting(CINE_SET_QUICK_BAR) = 0;
    wait(12);
    setting(CINE_SET_QUICK_BAR) = 1;
    const uint32_t made = cine_quick_row_state.live.made;
    for (uint32_t tick = 0; tick < 12 && !canon_timers_wait(); tick++)
        cine_quick_row_tick();

    canon_timers_cancel();
    EXPECT_EQ(cine_quick_row_state.live.made, made);
    wait(300);

    EXPECT_EQ(cine_quick_row_state.live.made, made + 1);
}

TEST_F(QuickRowOnRearScreen, DialogThatCanonHasDeletedIsMadeAgain)
{
    canon_delete(cine_quick_row_state.live.dialog);
    wait(300);

    EXPECT_NE(canon_dialog_at(cine_quick_row_state.live.dialog), nullptr);
}

TEST_F(QuickRowOnRearScreen, NothingHappensInAnUnknownProgramOfCanons)
{
    const uint32_t ticks = cine_quick_touch_state.ticks;
    canon.known = 0;

    cine_quick_row_tick();

    EXPECT_EQ(cine_quick_touch_state.ticks, ticks);
    canon.known = 1;
}

// ---- a finger that came down before the buttons changed meant none of them ----

TEST_F(QuickRowOnRearScreen, FingerFromTheRowBeforePressesNothing)
{
    open();
    const Settings before = all_settings();
    const Spot marks = place_of("Marks");
    touch(FINGER_DOWN, marks);
    cine_quick_row_state.row = QUICK_WAVEFORM;
    wait(6);
    touch(FINGER_UP, marks);
    wait(12);

    EXPECT_EQ(changes_since(before), Settings{});
}

TEST_F(QuickRowOnRearScreen, NextFingerOnTheNewButtonsCounts)
{
    open();
    const Spot marks = place_of("Marks");
    touch(FINGER_DOWN, marks);
    cine_quick_row_state.row = QUICK_WAVEFORM;
    wait(6);
    touch(FINGER_UP, marks);
    cine_quick_row_state.row = QUICK_FIRST;
    wait(12);

    press("Marks");

    EXPECT_EQ(setting(CINE_SET_MARKERS), 1);
}
