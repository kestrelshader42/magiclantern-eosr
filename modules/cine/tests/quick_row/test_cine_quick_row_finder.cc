// The quick row in the viewfinder, where nobody can touch it: the button opens it, the dials and the joystick go from button to button, and SET presses.
// The button Place gives the same dials to the diagram.
// How to run it: README.md
// FROM: cine_page.c cine_page_rows.c cine_waveform.c cine_waveform_driver.c cine_waveform_layer_driver.c cine_waveform_program.c cine_waveform_open_driver.c
// FROM: cine_waveform_plan.c cine_crc.c cine_scale.c cine_trace.c cine_drawn.c cine_cie.c cine_false_color.c cine_level_ranges_driver.c cine_markers.c
// FROM: cine_markers_plan.c cine_menu_settings.c cine_memory.c cine_testkit_log.c cine_menu.c cine_menu_form.c cine_menu_rows.c cine_menu_digits.c
// FROM: cine_menu_number.c cine_menu_number_form.c cine_dialog.c cine_dialog_table.c cine_dialog_items.c cine_quick_drag.c cine_quick_hint.c
// FROM: cine_quick_hold.c cine_quick_items.c cine_quick_keys.c cine_quick_line.c cine_quick_menu.c cine_quick_row.c cine_quick_tap.c cine_quick_touch.c
// FROM: cine_panel.c cine_panel_go.c cine_panel_lines.c fake_magic_lantern.c fake_canon_dialog.c fake_canon_menu.c
#include <utility>
#include "case_name.h"
#include "fake_quick_screen.h"

using testing::Each;
using testing::ElementsAre;
using testing::Field;
using testing::Ge;
using testing::IsEmpty;
using testing::Lt;
using testing::Values;
using testing::WithParamInterface;

constexpr uint32_t OURS = 1, CANONS = 0;
constexpr uint32_t ON = CINE_SET_SCOPE_FINDER, KIND = CINE_SET_SCOPE_KIND, TYPE = CINE_SET_WAVEFORM_TYPE;

// ---- the hint, while the row is closed ----

TEST_F(QuickRowInViewfinder, HintNamesTheButton)
{
    ASSERT_THAT(items(), testing::SizeIs(2));

    EXPECT_STREQ(canon_word(&items()[1]), "Hold the DOF button: scopes");
}

TEST_F(QuickRowInViewfinder, HintGoesWhenAClipBegins)
{
    ram(CINE_CLIP) = CINE_CLIP_RECORDS;
    wait(12);

    EXPECT_FALSE(row_is_on_screen());
}

// ---- opening and closing ----

TEST_F(QuickRowInViewfinder, ShortPressOfTheButtonDoesNothing)
{
    hold_dof_button(30);

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_CLOSED);
}

TEST_F(QuickRowInViewfinder, LongPressOfTheButtonOpensTheRow)
{
    hold_dof_button(LONG);

    EXPECT_THAT(buttons(), ElementsAre("WFM Off", "Wave- form", "Vector- scope", "Marks", "Menu"));
}

TEST_F(QuickRowInViewfinder, SecondLongPressClosesTheRowAndChoosesNothing)
{
    open();
    const Settings before = all_settings();

    hold_dof_button(LONG);

    EXPECT_FALSE(row_is_on_screen());
    EXPECT_EQ(changes_since(before), Settings{});
}

// Who has found the button needs no hint any more.
TEST_F(QuickRowInViewfinder, HintGoesOffWhenTheRowOpens)
{
    open();

    EXPECT_EQ(setting(CINE_SET_QUICK_HINT), 0);
}

TEST_F(QuickRowInViewfinder, RowStandsBetweenCanonsColumnsOfSigns)
{
    setting(ON) = 1;

    open();

    EXPECT_THAT(items(), Each(testing::Truly([](const CanonItem &item) { return item.x >= 45 && item.x + item.w <= 676; })));
}

TEST_F(QuickRowInViewfinder, RowClosesByItselfAfterEightSeconds)
{
    open();

    wait(420);

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_CLOSED);
    EXPECT_EQ(key(SET), CANONS);
}

TEST_F(QuickRowInViewfinder, EachStepOfADialKeepsTheRowOpen)
{
    open();

    wait(300);
    turn_dial(LIVE_DIAL_MAIN);
    wait(300);

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_FIRST);
}

TEST_F(QuickRowInViewfinder, HangingButtonOpensTheRowOnce)
{
    ram(BUTTON_WORD) = 1u << 24;
    wait(LONG);
    ASSERT_EQ(cine_quick_row_state.row, +QUICK_FIRST);

    wait(1500);

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_CLOSED);
}

TEST_F(QuickRowInViewfinder, ButtonWorksAgainAfterItHasHung)
{
    hold_dof_button(1500);

    hold_dof_button(LONG);

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_FIRST);
}

// ---- the focus ----

TEST_F(QuickRowInViewfinder, FocusBeginsAtTheWaveform)
{
    open();

    EXPECT_EQ(focus(), +QUICK_WAVE);
}

struct Move {
    const char *name;
    uint32_t event, focus;
};

class DialInTheRow : public QuickRowInViewfinder, public WithParamInterface<Move> {};

INSTANTIATE_TEST_SUITE_P(Turned, DialInTheRow, Values(
    Move{"ToTheRight", LIVE_DIAL_FIRST, QUICK_VECT}, Move{"ToTheLeft", LIVE_DIAL_FIRST + 1, QUICK_OFF},
    Move{"MainDialToTheRight", LIVE_DIAL_MAIN + 1, QUICK_VECT}, Move{"MainDialToTheLeft", LIVE_DIAL_MAIN, QUICK_OFF},
    Move{"TopDialToTheRight", LIVE_DIAL_TOP, QUICK_VECT}, Move{"TopDialToTheLeft", LIVE_DIAL_TOP + 1, QUICK_OFF}), CaseName{});

TEST_P(DialInTheRow, MovesTheFocus)
{
    open();

    turn_dial(GetParam().event);

    EXPECT_EQ(focus(), GetParam().focus);
}

TEST_F(QuickRowInViewfinder, OtherEventOfTheDialogMovesNoFocus)
{
    open();

    turn_dial(0x800);

    EXPECT_EQ(focus(), +QUICK_WAVE);
}

TEST_F(QuickRowInViewfinder, StepForAnotherDialogMovesNoFocus)
{
    open();
    const auto handler = canon_dialog_at(cine_quick_row_state.live.dialog)->event;

    handler(0, 0, LIVE_DIAL_FIRST, 0, 0);
    wait(3);

    EXPECT_EQ(focus(), +QUICK_WAVE);
}

TEST_F(QuickRowInViewfinder, FocusGoesAroundOverPlacesThatAreEmpty)
{
    open();

    std::vector<uint32_t> way;
    for (uint32_t step = 0; step < 6; step++) {
        turn_dial(LIVE_DIAL_FIRST + 1);
        way.push_back(focus());
    }

    EXPECT_THAT(way, ElementsAre(QUICK_OFF, QUICK_MENU, QUICK_MARKS, QUICK_VECT, QUICK_WAVE, QUICK_OFF));
}

class JoystickInTheRow : public QuickRowInViewfinder, public WithParamInterface<Move> {};

INSTANTIATE_TEST_SUITE_P(Pushed, JoystickInTheRow, Values(
    Move{"ToTheRight", RIGHT, QUICK_VECT}, Move{"ToTheLeft", LEFT, QUICK_OFF}, Move{"Up", UP, QUICK_WAVE}, Move{"Down", DOWN, QUICK_WAVE}),
    CaseName{});

TEST_P(JoystickInTheRow, MovesTheFocusOnce)
{
    open();

    EXPECT_EQ(key(GetParam().event), OURS);
    wait(2);
    key(GetParam().event, REPEAT);
    wait(2);

    EXPECT_EQ(focus(), GetParam().focus);
}

TEST_F(QuickRowInViewfinder, JoystickPressesTheButtonAtItsRelease)
{
    open();

    key(STICK_PRESSED);
    wait(3);
    EXPECT_EQ(setting(ON), 0);
    key(STICK_FREE);
    wait(3);

    EXPECT_EQ(setting(ON), 1);
}

// ---- what is not ours ----

TEST_F(QuickRowInViewfinder, OtherKeysAreCanons)
{
    open();

    EXPECT_EQ(key(MENU), CANONS);
}

TEST_F(QuickRowInViewfinder, SetFromBeforeTheRowPressesNothing)
{
    EXPECT_EQ(key(SET), CANONS);
    open();

    EXPECT_EQ(key(SET_FREE), CANONS);
    wait(3);

    EXPECT_EQ(setting(ON), 0);
}

TEST_F(QuickRowInViewfinder, KeysAreCanonsUnderAScreenOfCanons)
{
    open();

    ram(CINE_OVER) = 3;

    EXPECT_EQ(key(RIGHT), CANONS);
}

TEST_F(QuickRowInViewfinder, SetPressesNothingWhenAScreenOfCanonsComesRightAfterIt)
{
    open();
    key(SET);
    key(SET_FREE);

    ram(CINE_OVER) = 3;
    wait(5);

    EXPECT_EQ(setting(ON), 0);
}

TEST_F(QuickRowInViewfinder, KeysAreCanonsWhileTheRowCloses)
{
    open();

    cine_quick_row_state.closing = 1;

    EXPECT_EQ(key(SET), CANONS);
}

// ---- what SET presses ----

struct Press {
    const char *name;
    uint32_t row;
    std::map<uint32_t, int> before;
    uint32_t button;
    std::map<uint32_t, int> changes;  // nothing else may change
};
const std::map<uint32_t, int> VECTORSCOPE = {{ON, 1}, {KIND, CINE_KIND_VECTOR}};

class PressedWithSet : public QuickRowInViewfinder, public WithParamInterface<Press> {};

INSTANTIATE_TEST_SUITE_P(Button, PressedWithSet, Values(
    Press{"Waveform", QUICK_FIRST, {}, QUICK_WAVE, {{ON, 1}}},
    Press{"Vectorscope", QUICK_FIRST, {}, QUICK_VECT, {{ON, 1}, {KIND, CINE_KIND_VECTOR}}},
    Press{"Off", QUICK_FIRST, {{ON, 1}}, QUICK_OFF, {{ON, 0}}},
    Press{"Markers", QUICK_FIRST, {}, QUICK_MARKS, {{CINE_SET_MARKERS, 2}}},  // 2: in the viewfinder
    Press{"SelectLine", QUICK_WAVEFORM, {{ON, 1}}, QUICK_ONE_LINE, {{TYPE, CINE_TYPE_ONE_LINE}}},
    Press{"SizeOfTheVectorscope", QUICK_FIRST, VECTORSCOPE, QUICK_SIZE, {{CINE_SET_VECTOR_SIZE, 1}}},
    Press{"Histogram", QUICK_VECTOR, VECTORSCOPE, QUICK_HISTOGRAM, {{KIND, CINE_KIND_HISTOGRAM}}},
    Press{"CieDiagram", QUICK_VECTOR, VECTORSCOPE, QUICK_CIE, {{KIND, CINE_KIND_CIE}}},
    Press{"SpotAfterTheCieDiagram", QUICK_VECTOR, {{ON, 1}, {KIND, CINE_KIND_CIE}}, QUICK_SPOT,
          {{KIND, CINE_KIND_VECTOR}, {CINE_SET_VECTOR_TYPE, 1}}}), CaseName{});

TEST_P(PressedWithSet, ChangesOnlyThisSetting)
{
    change(GetParam().before);
    open(GetParam().row);
    const Settings before = all_settings();

    choose(GetParam().button);

    EXPECT_EQ(changes_since(before), GetParam().changes);
}

struct Next {
    const char *name;
    uint32_t row;
    std::map<uint32_t, int> settings;
    uint32_t button, next, focus;
};

class RowAfterSet : public QuickRowInViewfinder, public WithParamInterface<Next> {};

INSTANTIATE_TEST_SUITE_P(On, RowAfterSet, Values(
    Next{"Waveform", QUICK_FIRST, {{ON, 1}}, QUICK_WAVE, QUICK_WAVEFORM, QUICK_LINE},
    Next{"SelectLine", QUICK_WAVEFORM, {{ON, 1}, {TYPE, CINE_TYPE_ONE_LINE}}, QUICK_ONE_LINE, QUICK_LINE_NUMBER, QUICK_UP_1},
    Next{"Vectorscope", QUICK_FIRST, VECTORSCOPE, QUICK_VECT, QUICK_VECTOR, QUICK_NORMAL},
    Next{"VectorscopeWithSpot", QUICK_FIRST, {{ON, 1}, {KIND, CINE_KIND_VECTOR}, {CINE_SET_VECTOR_TYPE, 1}}, QUICK_VECT, QUICK_VECTOR,
         QUICK_SPOT},
    // In the viewfinder these two stand in the row of the vectorscope.
    Next{"VectorscopeWithTheCieDiagram", QUICK_FIRST, {{ON, 1}, {KIND, CINE_KIND_CIE}}, QUICK_VECT, QUICK_VECTOR, QUICK_CIE},
    Next{"VectorscopeWithTheHistogram", QUICK_FIRST, {{ON, 1}, {KIND, CINE_KIND_HISTOGRAM}}, QUICK_VECT, QUICK_VECTOR, QUICK_HISTOGRAM},
    Next{"BackFromTheCieDiagram", QUICK_VECTOR, {{ON, 1}, {KIND, CINE_KIND_CIE}}, QUICK_BACK, QUICK_FIRST, QUICK_VECT},
    Next{"BackFromTheWaveform", QUICK_WAVEFORM, {{ON, 1}}, QUICK_BACK, QUICK_FIRST, QUICK_WAVE}), CaseName{});

TEST_P(RowAfterSet, IsTheOneOfTheButtonWithItsFocus)
{
    change(GetParam().settings);
    open(GetParam().row);

    choose(GetParam().button);

    EXPECT_EQ(cine_quick_row_state.row, GetParam().next);
    EXPECT_EQ(focus(), GetParam().focus);
}

TEST_F(QuickRowInViewfinder, SetOnMenuPressesCanonsMenuKey)
{
    open();

    choose(QUICK_MENU);

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_CLOSED);
    EXPECT_EQ(canon.posted[0].code, MENU);
}

TEST_F(QuickRowInViewfinder, StepWhileSetIsDownPressesTheNextButton)
{
    open();

    key(SET);
    wait(3);
    turn_dial(LIVE_DIAL_FIRST);
    key(SET_FREE);
    wait(12);

    EXPECT_EQ(setting(KIND), CINE_KIND_VECTOR);
}

TEST_F(QuickRowInViewfinder, StepAfterSetComesTooLateForIt)
{
    change(VECTORSCOPE);
    open();

    key(SET);
    key(SET_FREE);
    turn_dial(LIVE_DIAL_FIRST + 1);
    wait(12);

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_VECTOR);
}

struct Ground {
    const char *name;
    int size;
    bool there;
};

class GroundInViewfinder : public QuickRowInViewfinder, public WithParamInterface<Ground> {};

INSTANTIATE_TEST_SUITE_P(With, GroundInViewfinder, Values(Ground{"Normal", CINE_NORMAL, false}, Ground{"Fullscreen", CINE_FULLSCREEN, true}),
    CaseName{});

TEST_P(GroundInViewfinder, IsThereWhenTheDiagramLiesUnderTheRow)
{
    change({{ON, 1}, {CINE_SET_WAVEFORM_SIZE, GetParam().size}});

    open();

    EXPECT_EQ(has_ground(), GetParam().there);
}

// ---- the line of Select Line ----

class LineInViewfinder : public QuickRowInViewfinder {
protected:
    void SetUp() override
    {
        QuickRowInViewfinder::SetUp();
        change({{ON, 1}, {TYPE, CINE_TYPE_ONE_LINE}});
        open(QUICK_LINE_NUMBER);
        choose_nothing_until(QUICK_UP_1);
    }
    static void choose_nothing_until(uint32_t button)
    {
        for (uint32_t place = 0; place < QUICK_PLACES && focus() != button; place++)
            turn_dial(LIVE_DIAL_FIRST);
        ASSERT_EQ(focus(), button);
    }
    static int line() { return other(CINE_OTHER_LINE); }
    static constexpr int MIDDLE = CINE_LINE_MIDDLE;
};

TEST_F(LineInViewfinder, SetGoesOneLineUp)
{
    press_set();

    EXPECT_EQ(line(), MIDDLE - 1);
}

TEST_F(LineInViewfinder, HeldSetGoesOnByItself)
{
    key(SET);
    wait(70);

    EXPECT_THAT(line(), Lt(MIDDLE - 4));
}

TEST_F(LineInViewfinder, ReleaseOfAHeldSetIsNoPress)
{
    key(SET);
    wait(70);
    const int held = line();
    key(SET_FREE);
    wait(12);

    EXPECT_EQ(line(), held);
}

// Its release was lost: at the first line nothing moves any more, so the row closes.
TEST_F(LineInViewfinder, SetThatIsHeldForEverLetsTheRowClose)
{
    other(CINE_OTHER_LINE) = 3;
    wait(12);

    key(SET);
    wait(480);

    EXPECT_EQ(line(), 0);
    EXPECT_EQ(cine_quick_row_state.row, +QUICK_CLOSED);
}

TEST_F(LineInViewfinder, RowOpensAgainAfterThat)
{
    other(CINE_OTHER_LINE) = 3;
    key(SET);
    wait(480);
    EXPECT_EQ(key(SET_FREE), OURS);
    wait(12);

    hold_dof_button(LONG);

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_FIRST);
}

TEST_F(LineInViewfinder, HeldSetIsNotTheButtonThatClosesTheRow)
{
    setting(CINE_SET_QUICK_BUTTON) = CINE_BUTTON_SET;
    wait(3);

    key(SET);
    wait(70);

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_LINE_NUMBER);
    EXPECT_THAT(line(), Lt(MIDDLE - 4));
}

// ---- Place: the dials move the diagram ----

class PlaceInViewfinder : public QuickRowInViewfinder {
protected:
    using Position = std::pair<int, int>;  // in steps of 8 points

    void SetUp() override
    {
        QuickRowInViewfinder::SetUp();
        setting(ON) = 1;
        open();
        show_diagram(CINE_LINE);
        choose(QUICK_LOCK);
        ASSERT_TRUE(cine_quick_row_state.free);
    }
    static uint32_t place() { return cine_position_read(CINE_MOVES_FINDER); }
    static Position position() { return {place() & 0xFF, place() >> 8}; }
    // From its usual place at the right edge to one with room at all sides
    static Position move_a_little()
    {
        for (uint32_t step = 0; step < 4; step++)
            turn_dial(LIVE_DIAL_MAIN);
        return position();
    }
};

TEST_F(PlaceInViewfinder, ButtonSaysThatThePlaceIsFree)
{
    EXPECT_THAT(buttons(), testing::Contains("Place Free"));
}

TEST_F(PlaceInViewfinder, DialMovesOnlyThisDiagram)
{
    turn_dial(LIVE_DIAL_MAIN);

    EXPECT_NE(place(), 0u);
    EXPECT_EQ(cine_position_read(CINE_MOVES_WAVEFORM), 0u);
    EXPECT_EQ(cine_position_read(CINE_MOVES_VECTOR), 0u);
    EXPECT_EQ(cine_position_read(CINE_MOVES_FINDER + CINE_MOVES_VECTOR), 0u);
}

TEST_F(PlaceInViewfinder, FocusStaysMeanwhile)
{
    turn_dial(LIVE_DIAL_MAIN);

    EXPECT_EQ(focus(), +QUICK_LOCK);
}

TEST_F(PlaceInViewfinder, EachStepKeepsTheRowOpen)
{
    wait(300);
    turn_dial(LIVE_DIAL_MAIN);
    wait(300);

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_FIRST);
}

TEST_F(PlaceInViewfinder, StepsBetweenTwoTicksAllCount)
{
    const Position before = move_a_little();

    cine_quick_keys_dial_claim(LIVE_DIAL_MAIN);
    cine_quick_keys_dial_claim(LIVE_DIAL_MAIN);
    cine_quick_keys_dial_claim(LIVE_DIAL_MAIN);
    wait(1);

    EXPECT_EQ(position(), Position(before.first - 6, before.second));
}

TEST_F(PlaceInViewfinder, MovedDiagramCanLieUnderTheRow)
{
    ASSERT_FALSE(has_ground());

    turn_dial(LIVE_DIAL_MAIN);
    wait(12);

    EXPECT_TRUE(has_ground());
}

struct Step {
    const char *name;
    uint32_t event;
    int right, down;
};

class DialForThePlace : public PlaceInViewfinder, public WithParamInterface<Step> {};

INSTANTIATE_TEST_SUITE_P(Moves, DialForThePlace, Values(
    Step{"Left", LIVE_DIAL_MAIN, -2, 0}, Step{"Right", LIVE_DIAL_MAIN + 1, 2, 0}, Step{"Down", LIVE_DIAL_FIRST, 0, 2},
    Step{"Up", LIVE_DIAL_TOP + 1, 0, -2}), CaseName{});

TEST_P(DialForThePlace, TheDiagramOneStep)
{
    const Position before = move_a_little();

    turn_dial(GetParam().event);

    EXPECT_EQ(position(), Position(before.first + GetParam().right, before.second + GetParam().down));
}

class JoystickForThePlace : public PlaceInViewfinder, public WithParamInterface<Step> {};

INSTANTIATE_TEST_SUITE_P(Moves, JoystickForThePlace, Values(
    Step{"Left", LEFT, -2, 0}, Step{"Right", RIGHT, 2, 0}, Step{"Down", DOWN, 0, 2}, Step{"Up", UP, 0, -2}), CaseName{});

TEST_P(JoystickForThePlace, TheDiagramAsLongAsItIsHeld)
{
    const Position before = move_a_little();

    key(GetParam().event);
    key(GetParam().event, REPEAT);
    key(GetParam().event, REPEAT);
    key(STICK_FREE);
    wait(1);

    EXPECT_EQ(position(), Position(before.first + 3 * GetParam().right, before.second + 3 * GetParam().down));
}

struct End {
    const char *name;
    uint32_t key;
};

class EndOfPlace : public PlaceInViewfinder, public WithParamInterface<End> {};

INSTANTIATE_TEST_SUITE_P(By, EndOfPlace, Values(End{"Set", SET}, End{"Menu", MENU}), CaseName{});

TEST_P(EndOfPlace, LocksTheDiagramAndKeepsTheRow)
{
    EXPECT_EQ(key(GetParam().key), OURS);
    EXPECT_EQ(key(GetParam().key + 1), OURS);
    wait(5);

    EXPECT_FALSE(cine_quick_row_state.free);
    EXPECT_EQ(cine_quick_row_state.row, +QUICK_FIRST);
}

TEST_P(EndOfPlace, GivesTheDialsBackToTheFocus)
{
    const Position before = move_a_little();
    key(GetParam().key);
    key(GetParam().key + 1);
    wait(5);

    turn_dial(LIVE_DIAL_FIRST);

    EXPECT_EQ(position(), before);
    EXPECT_EQ(focus(), +QUICK_SIDE);
}

TEST_F(PlaceInViewfinder, SecondMenuIsCanons)
{
    key(MENU);
    key(MENU_FREE);
    wait(5);

    EXPECT_EQ(key(MENU), CANONS);
}

TEST_F(PlaceInViewfinder, MenuRightAfterSetDoesNothingMore)
{
    key(SET);
    key(SET_FREE);
    EXPECT_EQ(key(MENU), OURS);
    EXPECT_EQ(key(MENU_FREE), OURS);
    wait(5);

    EXPECT_FALSE(cine_quick_row_state.free);
    EXPECT_EQ(cine_quick_row_state.row, +QUICK_FIRST);
}

TEST_F(PlaceInViewfinder, NothingMovesWhileTheDiagramIsAway)
{
    const Position before = move_a_little();

    cine_waveform_state.shown = 0;
    turn_dial(LIVE_DIAL_FIRST);

    EXPECT_EQ(position(), before);
}

TEST_F(PlaceInViewfinder, DiagramOfTheRearScreenDoesNotMove)
{
    const Position before = move_a_little();

    cine_waveform_state.plan.layer[CINE_LAYER_DISPLAY] = REAR;
    turn_dial(LIVE_DIAL_FIRST);

    EXPECT_EQ(position(), before);
}

TEST_F(PlaceInViewfinder, VectorscopeHasAPlaceOfItsOwn)
{
    const Position before = move_a_little();

    show_diagram(CINE_VECTOR);
    turn_dial(LIVE_DIAL_FIRST);

    EXPECT_EQ(position(), before);
    EXPECT_NE(cine_position_read(CINE_MOVES_FINDER + CINE_MOVES_VECTOR), 0u);
}

TEST_F(PlaceInViewfinder, ButtonForTheSideBringsTheDiagramBack)
{
    move_a_little();
    press_set();

    choose(QUICK_SIDE);

    EXPECT_EQ(place(), 0u);
}

TEST_F(PlaceInViewfinder, FullscreenLocksItAndTakesTheButtonAway)
{
    setting(CINE_SET_WAVEFORM_SIZE) = CINE_FULLSCREEN;
    wait(12);

    EXPECT_FALSE(cine_quick_row_state.free);
    EXPECT_THAT(buttons(), ElementsAre("WFM Off", "Wave- form", "Vector- scope", "Marks", "Full- screen", "Menu"));
}

TEST_F(PlaceInViewfinder, FullscreenVectorscopeIsLockedToo)
{
    change({{KIND, CINE_KIND_VECTOR}, {CINE_SET_VECTOR_SIZE, CINE_FULLSCREEN}});
    wait(12);

    EXPECT_FALSE(cine_quick_row_state.free);
}

TEST_F(PlaceInViewfinder, ClosedRowLocksIt)
{
    hold_dof_button(LONG);

    EXPECT_FALSE(cine_quick_row_state.free);
    EXPECT_EQ(key(MENU), CANONS);
}
