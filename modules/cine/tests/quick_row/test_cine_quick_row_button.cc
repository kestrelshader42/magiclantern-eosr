// The button that is chosen on the page Cine, held for a second: it opens the quick row, or switches the diagram, false color or the markers off and on.
// How to run it: README.md
// FROM: cine_page.c cine_page_rows.c cine_waveform.c cine_waveform_driver.c cine_waveform_layer_driver.c cine_waveform_program.c cine_waveform_open_driver.c
// FROM: cine_waveform_plan.c cine_crc.c cine_scale.c cine_trace.c cine_drawn.c cine_cie.c cine_false_color.c cine_level_ranges_driver.c cine_markers.c
// FROM: cine_markers_plan.c cine_menu_settings.c cine_memory.c cine_testkit_log.c cine_menu.c cine_menu_form.c cine_menu_rows.c cine_menu_digits.c
// FROM: cine_menu_number.c cine_menu_number_form.c cine_dialog.c cine_dialog_table.c cine_dialog_items.c cine_quick_drag.c cine_quick_hint.c
// FROM: cine_quick_hold.c cine_quick_items.c cine_quick_keys.c cine_quick_line.c cine_quick_menu.c cine_quick_row.c cine_quick_tap.c cine_quick_touch.c
// FROM: cine_panel.c cine_panel_go.c cine_panel_lines.c fake_magic_lantern.c fake_canon_dialog.c fake_canon_menu.c
#include "case_name.h"
#include "fake_quick_screen.h"

using testing::Values;
using testing::WithParamInterface;

constexpr uint32_t OURS = 1, CANONS = 0;
constexpr uint32_t ON_REAR = CINE_SET_SCOPE_REAR, ON_FINDER = CINE_SET_SCOPE_FINDER, COLOUR = CINE_SET_FALSE_COLOR, MARKERS = CINE_SET_MARKERS;

struct Switch {
    const char *name;
    uint32_t display;
    int switches;
    std::map<uint32_t, int> before, changes;  // nothing else may change
};

class QuickButton : public QuickScreen, public WithParamInterface<Switch> {
protected:
    QuickButton() : QuickScreen(GetParam().display) {}

    // False color was in the viewfinder and the markers on the rear screen when they went off last.
    void SetUp() override
    {
        QuickScreen::SetUp();
        other(CINE_OTHER_COLOUR_BEFORE) = 2;
        other(CINE_OTHER_MARKERS_BEFORE) = 1;
        setting(CINE_SET_BUTTON_SWITCHES) = GetParam().switches;
        change(GetParam().before);
        before = all_settings();
    }
    Settings before;
};

// ---- in a movie ----

class ButtonInAMovie : public QuickButton {};

INSTANTIATE_TEST_SUITE_P(Switches, ButtonInAMovie, Values(
    Switch{"RearScreenOn", REAR, CINE_SWITCHES_REAR, {}, {{ON_REAR, 1}}},
    Switch{"RearScreenOff", REAR, CINE_SWITCHES_REAR, {{ON_REAR, 1}}, {{ON_REAR, 0}}},
    Switch{"ViewfinderOn", FINDER, CINE_SWITCHES_FINDER, {}, {{ON_FINDER, 1}}},
    Switch{"ViewfinderOff", FINDER, CINE_SWITCHES_FINDER, {{ON_FINDER, 1}}, {{ON_FINDER, 0}}},
    Switch{"BothOn", FINDER, CINE_SWITCHES_ALL, {}, {{ON_REAR, 1}, {ON_FINDER, 1}}},
    Switch{"OneOfBothOff", FINDER, CINE_SWITCHES_ALL, {{ON_REAR, 1}}, {{ON_REAR, 0}}},
    Switch{"BothOff", REAR, CINE_SWITCHES_ALL, {{ON_REAR, 1}, {ON_FINDER, 1}}, {{ON_REAR, 0}, {ON_FINDER, 0}}}), CaseName{});
INSTANTIATE_TEST_SUITE_P(SwitchesOnRearScreen, ButtonInAMovie, Values(
    Switch{"FalseColorOn", REAR, CINE_SWITCHES_COLOUR, {}, {{COLOUR, 2}}},
    Switch{"FalseColorOff", REAR, CINE_SWITCHES_COLOUR, {{COLOUR, 2}}, {{COLOUR, 0}}},
    Switch{"MarkersOn", REAR, CINE_SWITCHES_MARKERS, {}, {{MARKERS, 1}}},
    Switch{"MarkersOff", REAR, CINE_SWITCHES_MARKERS, {{MARKERS, 1}}, {{MARKERS, 0}}}), CaseName{});
INSTANTIATE_TEST_SUITE_P(SwitchesInViewfinder, ButtonInAMovie, Values(
    Switch{"FalseColorOn", FINDER, CINE_SWITCHES_COLOUR, {}, {{COLOUR, 2}}},
    Switch{"FalseColorOff", FINDER, CINE_SWITCHES_COLOUR, {{COLOUR, 2}}, {{COLOUR, 0}}},
    Switch{"MarkersOn", FINDER, CINE_SWITCHES_MARKERS, {}, {{MARKERS, 1}}},
    Switch{"MarkersOff", FINDER, CINE_SWITCHES_MARKERS, {{MARKERS, 1}}, {{MARKERS, 0}}}), CaseName{});

TEST_P(ButtonInAMovie, ChangesOnlyThis)
{
    hold_dof_button(LONG);

    EXPECT_EQ(changes_since(before), GetParam().changes);
    EXPECT_EQ(cine_quick_row_state.row, +QUICK_CLOSED);
}

TEST_P(ButtonInAMovie, ShortPressChangesNothing)
{
    hold_dof_button(30);

    EXPECT_EQ(changes_since(before), Settings{});
}

// Canon's task writes the settings then.
TEST_P(ButtonInAMovie, ChangesNothingWhileAPageOfTheMenuOpens)
{
    cine_menu_state.entering = 1;

    hold_dof_button(LONG);

    EXPECT_EQ(changes_since(before), Settings{});
    cine_menu_state.entering = 0;
}

TEST_P(ButtonInAMovie, ChangesNothingWithoutTheLivePicture)
{
    ram(CANON_LIVE_VIEW_DIALOG) = 0;

    hold_dof_button(LONG);

    EXPECT_EQ(changes_since(before), Settings{});
}

TEST_P(ButtonInAMovie, ChangesNothingWithADisplayOnACable)
{
    ram(CANON_GUI_DISPLAY) = 2;

    hold_dof_button(LONG);

    EXPECT_EQ(changes_since(before), Settings{});
}

TEST_P(ButtonInAMovie, ChangesNothingWhenNoButtonIsChosen)
{
    setting(CINE_SET_QUICK_BUTTON) = CINE_BUTTON_OFF;
    before = all_settings();

    hold_dof_button(LONG);

    EXPECT_EQ(changes_since(before), Settings{});
}

TEST_F(QuickRowOnRearScreen, ButtonOpensNoRowWithoutTheLivePicture)
{
    ram(CANON_LIVE_VIEW_DIALOG) = 0;

    hold_dof_button(LONG);

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_CLOSED);
}

TEST_F(QuickRowOnRearScreen, ButtonOpensTheRowWhenTheLivePictureIsBack)
{
    const uint32_t live_picture = ram(CANON_LIVE_VIEW_DIALOG);
    ram(CANON_LIVE_VIEW_DIALOG) = 0;
    hold_dof_button(LONG);
    ram(CANON_LIVE_VIEW_DIALOG) = live_picture;
    wait(12);

    hold_dof_button(LONG);

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_FIRST);
}

// ---- over the live view for photos: the markers always, false color when it is on for photos, a diagram and the row never ----

class ButtonInPhotoMode : public QuickButton {
protected:
    void SetUp() override
    {
        QuickButton::SetUp();
        canon.movie = 0;
        canon.photo = 1;
        wait(3);
        ml.movie = 0;
        before = all_settings();
    }
    static void false_color_for_photos(int on) { *ml_value("False Color", "Photo mode") = on; }
};

INSTANTIATE_TEST_SUITE_P(On, ButtonInPhotoMode, Values(
    Switch{"RearScreenSwitchesMarkers", REAR, CINE_SWITCHES_MARKERS, {}, {{MARKERS, 1}}},
    Switch{"RearScreenSwitchesMarkersOff", REAR, CINE_SWITCHES_MARKERS, {{MARKERS, 1}}, {{MARKERS, 0}}},
    Switch{"RearScreenHasNoFalseColor", REAR, CINE_SWITCHES_COLOUR, {}, {}},
    Switch{"RearScreenHasNoDiagram", REAR, CINE_SWITCHES_ALL, {}, {}},
    Switch{"RearScreenHasNoRow", REAR, CINE_SWITCHES_BAR, {}, {}},
    Switch{"ViewfinderSwitchesMarkers", FINDER, CINE_SWITCHES_MARKERS, {}, {{MARKERS, 1}}},
    Switch{"ViewfinderSwitchesMarkersOff", FINDER, CINE_SWITCHES_MARKERS, {{MARKERS, 1}}, {{MARKERS, 0}}},
    Switch{"ViewfinderHasNoFalseColor", FINDER, CINE_SWITCHES_COLOUR, {}, {}},
    Switch{"ViewfinderHasNoDiagram", FINDER, CINE_SWITCHES_ALL, {}, {}},
    Switch{"ViewfinderHasNoRow", FINDER, CINE_SWITCHES_BAR, {}, {}}), CaseName{});

TEST_P(ButtonInPhotoMode, ChangesOnlyWhatIsThere)
{
    hold_dof_button(LONG);

    EXPECT_EQ(changes_since(before), GetParam().changes);
    EXPECT_EQ(cine_quick_row_state.row, +QUICK_CLOSED);
}

class FalseColorInPhotoMode : public ButtonInPhotoMode {};

INSTANTIATE_TEST_SUITE_P(Switched, FalseColorInPhotoMode, Values(
    Switch{"OnWithTheRearScreen", REAR, CINE_SWITCHES_COLOUR, {}, {{COLOUR, 2}}},
    Switch{"OffWithTheRearScreen", REAR, CINE_SWITCHES_COLOUR, {{COLOUR, 2}}, {{COLOUR, 0}}},
    Switch{"OnWithTheViewfinder", FINDER, CINE_SWITCHES_COLOUR, {}, {{COLOUR, 2}}},
    Switch{"OffWithTheViewfinder", FINDER, CINE_SWITCHES_COLOUR, {{COLOUR, 2}}, {{COLOUR, 0}}}), CaseName{});

TEST_P(FalseColorInPhotoMode, WorksWhenItIsOnForPhotos)
{
    false_color_for_photos(1);
    before = all_settings();

    hold_dof_button(LONG);

    EXPECT_EQ(changes_since(before), GetParam().changes);
}

class MarkersInPhotoMode : public ButtonInPhotoMode {};

INSTANTIATE_TEST_SUITE_P(On, MarkersInPhotoMode, Values(
    Switch{"RearScreen", REAR, CINE_SWITCHES_MARKERS, {}, {{MARKERS, 1}}},
    Switch{"Viewfinder", FINDER, CINE_SWITCHES_MARKERS, {}, {{MARKERS, 1}}}), CaseName{});

TEST_P(MarkersInPhotoMode, StayOffWhenThereIsNeitherAMovieNorAPhoto)
{
    canon.photo = 0;

    hold_dof_button(LONG);

    EXPECT_EQ(changes_since(before), Settings{});
}

TEST_P(MarkersInPhotoMode, StayOffWithoutTheLivePicture)
{
    ram(CANON_LIVE_VIEW_DIALOG) = 0;

    hold_dof_button(LONG);

    EXPECT_EQ(changes_since(before), Settings{});
}

TEST_P(MarkersInPhotoMode, StayOffWithADisplayOnACable)
{
    ram(CANON_GUI_DISPLAY) = 2;

    hold_dof_button(LONG);

    EXPECT_EQ(changes_since(before), Settings{});
}

TEST_P(MarkersInPhotoMode, WorkWhenTheLivePictureIsBack)
{
    const uint32_t live_picture = ram(CANON_LIVE_VIEW_DIALOG);
    ram(CANON_LIVE_VIEW_DIALOG) = 0;
    hold_dof_button(LONG);
    ram(CANON_LIVE_VIEW_DIALOG) = live_picture;

    hold_dof_button(LONG);

    EXPECT_EQ(changes_since(before), GetParam().changes);
}

// ---- another key in its place ----

struct Key {
    const char *name;
    int button;
    uint32_t code, other_code;
};

class OtherButton : public QuickRowOnRearScreen, public WithParamInterface<Key> {
protected:
    void SetUp() override
    {
        QuickRowOnRearScreen::SetUp();
        setting(CINE_SET_QUICK_BUTTON) = GetParam().button;
        wait(3);
    }
    // 1: its release was ours
    static uint32_t hold_key(uint32_t ticks)
    {
        key(GetParam().code);
        wait(ticks);
        return key(GetParam().code + 1);
    }
};

INSTANTIATE_TEST_SUITE_P(Is, OtherButton, Values(
    Key{"Set", CINE_BUTTON_SET, SET, MAGNIFY}, Key{"Magnify", CINE_BUTTON_MAGNIFY, MAGNIFY, SET}), CaseName{});

TEST_P(OtherButton, ShortPressReachesCanonAtItsEnd)
{
    EXPECT_EQ(hold_key(5), CANONS);

    EXPECT_EQ(canon.handles, 1u);
    EXPECT_EQ(canon.handled[1], GetParam().code);
}

TEST_P(OtherButton, ShortPressDoesNothingOfOurs)
{
    setting(CINE_SET_BUTTON_SWITCHES) = CINE_SWITCHES_ALL;
    const Settings before = all_settings();

    hold_key(5);
    wait(5);

    EXPECT_EQ(changes_since(before), Settings{});
    EXPECT_EQ(cine_quick_row_state.row, +QUICK_CLOSED);
}

TEST_P(OtherButton, LongPressSwitchesTheDiagramsOff)
{
    change({{CINE_SET_BUTTON_SWITCHES, CINE_SWITCHES_ALL}, {ON_REAR, 1}, {ON_FINDER, 1}});
    const Settings before = all_settings();

    hold_key(LONG);

    EXPECT_EQ(changes_since(before), Settings({{ON_REAR, 0}, {ON_FINDER, 0}}));
}

TEST_P(OtherButton, LongPressOpensTheRow)
{
    EXPECT_EQ(hold_key(LONG), OURS);

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_FIRST);
    EXPECT_EQ(canon.handles, 0u);
}

TEST_P(OtherButton, SecondLongPressClosesTheRow)
{
    hold_key(LONG);

    hold_key(LONG);

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_CLOSED);
}

// Only in the viewfinder a held SET moves the line.
TEST_P(OtherButton, LongPressClosesTheRowForTheLineToo)
{
    open(QUICK_LINE_NUMBER);

    hold_key(LONG);

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_CLOSED);
}

TEST_P(OtherButton, OtherKeyIsCanons)
{
    EXPECT_EQ(key(GetParam().other_code), CANONS);
}

TEST_P(OtherButton, ClipThatBeginsMeanwhileEndsThePress)
{
    key(GetParam().code);
    wait(3);

    ram(CINE_CLIP) = CINE_CLIP_RECORDS;
    wait(LONG);

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_CLOSED);
}

TEST_P(OtherButton, ItsKeyIsCanonsWithADisplayOnACable)
{
    ram(CANON_GUI_DISPLAY) = 2;
    wait(3);

    EXPECT_EQ(key(GetParam().code), CANONS);
}

TEST_P(OtherButton, ItsKeyIsCanonsInMagicLanternsMenu)
{
    ml.menu_open = 1;

    EXPECT_EQ(key(GetParam().code), CANONS);
    ml.menu_open = 0;
}
