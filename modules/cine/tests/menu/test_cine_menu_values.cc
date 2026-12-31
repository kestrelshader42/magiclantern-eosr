// The rows of the Canon-style menu as the user sees them: their values, the lists that they open, the page for the
// values of a long list, and the screen that says why a row is gray.
// How to run it: README.md
// FROM: cine_menu.c cine_menu_form.c cine_menu_rows.c cine_menu_settings.c cine_menu_digits.c cine_menu_number.c
// FROM: cine_menu_number_form.c cine_dialog.c cine_dialog_table.c cine_dialog_items.c cine_markers_plan.c
// FROM: cine_waveform_plan.c fake_canon_dialog.c fake_canon_menu.c
#include <cstring>
#include "canon_menu_test.h"
#include "case_name.h"

using testing::ElementsAre;
using testing::ElementsAreArray;
using testing::IsEmpty;
using testing::Values;
using testing::WithParamInterface;

using Words = std::vector<std::string>;

constexpr uint32_t REASON = 4, TEXT = 0x0B;           // the item on Canon's screen, and its letters
constexpr uint32_t LIST_PLACE = 0x050C2300;           // of the open list of a row: x and y
constexpr uint32_t FIELD_MENU = 440;                  // Canon's field at the lower edge begins there

class MenuRowsOnScreen : public CanonMenuTest {
protected:
    // What stands on the page from the top to the bottom, without the tabs.
    static Words rows_on_screen()
    {
        Words rows;
        const canon_dialog &dialog = *canon_top()->dialog;
        for (uint32_t i = 0; i < dialog.items; i++) {
            const CanonItem &item = dialog.item[i];
            if (item.visible && item.number < CINE_TAB_ITEM)
                rows.push_back(std::string(canon_name(&item)) + ": " + canon_value(&item) +
                               (item.grey ? " (gray)" : ""));
        }
        return rows;
    }

    // The sentence on Canon's screen that says why a row is gray, "" on any other page.
    static std::string reason()
    {
        const char *sentence = canon_text(canon_top()->dialog, REASON, TEXT);
        return sentence ? sentence : "";
    }
};

// ---- each page ----

struct Look {
    const char *name;
    Way way;
    int kind;            // of diagram
    Words rows;
};

// All of them are 0, so a list that begins with "On" says "Off".
class UntouchedSettings : public MenuRowsOnScreen, public WithParamInterface<Look> {
protected:
    void SetUp() override
    {
        MenuRowsOnScreen::SetUp();
        settings[CINE_SET_SCOPE_KIND] = GetParam().kind;
        open_menu();
        open(GetParam().way);
    }

    // SET on each gray row, against what cine_menu_rows.c gives as the reason.
    static Words gray_rows_without_their_reason()
    {
        Words names;
        const cine_menu_rows &page = cine_pages[page_now()];
        for (const cine_row *row = page.rows; row < page.rows + page.count; row++) {
            if (!canon_row(row->name) || !canon_row(row->name)->grey)
                continue;
            press(row->name);
            if (reason() != cine_row_why_disabled(cine_row_setting_for_marker(row->setting, cine_menu_state.user)))
                names.push_back(row->name);
            canon_back();
        }
        return names;
    }
};

INSTANTIATE_TEST_SUITE_P(Page, UntouchedSettings, Values(
    Look{"First", {}, CINE_KIND_WAVEFORM,
        {"WFM: LCD: Off", "WFM: VF: Off", "WFM Opacity Level: Standard (60%)", "WFM Function: Waveform Monitor",
         "Waveform Settings: ", "Vectorscope Settings: "}},
    Look{"Waveform", {"Waveform Settings"}, CINE_KIND_WAVEFORM,
        {"Size: LCD/VF: Normal", "Position: Right", "Type: Line", "Gain: 1x", "Vertical Scale for HDR: IRE",
         "Y Position: 0% (gray)", "Select Line: --- (gray)", "Scale: Off"}},
    Look{"Vectorscope", {"Vectorscope Settings"}, CINE_KIND_VECTOR,
        {"Size: LCD/VF: Normal", "Position: Right", "Type: Normal", "Gain: 1x", "Scale: Off"}},
    Look{"Extended", {EXTENDED}, CINE_KIND_WAVEFORM,
        {"Waveform Lines: Off", "Trace and Lines: ", "Canon Histogram: Smart Hide", "Button and Touch: ",
         "False Color: ", "Markers: ", "Menu Color: Cine Orange"}},
    Look{"Trace", {EXTENDED, "Trace and Lines"}, CINE_KIND_WAVEFORM,
        {"Attack: Normal", "Persistence: Off", "Vectorscope Lines: Off (gray)"}},
    Look{"Touch", {EXTENDED, "Button and Touch"}, CINE_KIND_WAVEFORM,
        {"Button: Off", "Button Switches: WFM: All (gray)", "Tap on Scope: Normal / 2x", "Quick Bar: Off",
         "Viewfinder Hint: Off (gray)"}},
    Look{"FalseColor", {EXTENDED, "False Color"}, CINE_KIND_WAVEFORM,
        {"Show on: Off", "Levels: Auto (gray)", "Color Key: Off (gray)"}},
    Look{"Markers", {EXTENDED, "Markers"}, CINE_KIND_WAVEFORM,
        {"Show on: Off", "Center Marker: Off", "Horizontal Marker: Off", "Vertical Marker: Off", "Grid Marker: Off",
         "Frames and Masks: ", "User Markers: "}},
    Look{"Center", {EXTENDED, "Markers", "Center Marker"}, CINE_KIND_WAVEFORM,
        {"Center Marker: Off", "Center Marker Type: Cross 1 (gray)"}},
    Look{"Frames", {EXTENDED, "Markers", "Frames and Masks"}, CINE_KIND_WAVEFORM,
        {"Aspect Marker: Off", "Marker Aspect Ratio: --- (gray)", "Custom Ratio W: --- (gray)",
         "Custom Ratio H: --- (gray)", "Safe Area Marker: Off", "Basis for Marker Safe Area: Whole Picture (gray)",
         "Marker Safe Area %: --- (gray)"}},
    Look{"Users", {EXTENDED, "Markers", "User Markers"}, CINE_KIND_WAVEFORM,
        {"User Marker 1: Off", "User Marker 2: Off", "User Marker 3: Off"}},
    Look{"User", {EXTENDED, "Markers", "User Markers", "User Marker 2"}, CINE_KIND_WAVEFORM,
        {"Color: Off", "Size: ", "Position: ", "Reference Area: Whole Picture (gray)", "Aspect Ratio: --- (gray)",
         "Custom Ratio W: --- (gray)", "Custom Ratio H: --- (gray)"}},
    Look{"UserSize", {EXTENDED, "Markers", "User Markers", "User Marker 2", "Size"}, CINE_KIND_WAVEFORM,
        {"Spec. Method: Pixel", "Width: 100", "Height: 100", "Magnification: --- (gray)"}},
    Look{"UserPlace", {EXTENDED, "Markers", "User Markers", "User Marker 2", "Position"}, CINE_KIND_WAVEFORM,
        {"Spec. Method: Center Coordinates", "Horizontal: 0", "Vertical: 0"}},
    Look{"WaveformWithCieDiagram", {"Waveform Settings"}, CINE_KIND_CIE,
        {"Size: LCD/VF: Normal", "Position: Right", "Type: Line", "Gain: 1x (gray)", "Vertical Scale for HDR: IRE",
         "Y Position: 0% (gray)", "Select Line: --- (gray)", "Scale: Off"}},
    Look{"VectorscopeWithCieDiagram", {"Vectorscope Settings"}, CINE_KIND_CIE,
        {"Size: LCD/VF: Normal", "Position: Right", "Type: Normal", "Gain: 1x (gray)", "Scale: Off"}},
    Look{"TraceWithHistogram", {EXTENDED, "Trace and Lines"}, CINE_KIND_HISTOGRAM,
        {"Attack: Normal (gray)", "Persistence: Off (gray)", "Vectorscope Lines: Off (gray)"}}), CaseName{});

TEST_P(UntouchedSettings, AreShownInTheirRows)
{
    EXPECT_THAT(rows_on_screen(), ElementsAreArray(GetParam().rows));
}

TEST_P(UntouchedSettings, LeaveNoGrayRowWithoutAReason)
{
    EXPECT_THAT(gray_rows_without_their_reason(), IsEmpty());
}

struct Page {
    const char *name;
    Way way;
    int kind;            // of diagram
    Words rows;          // that can be changed
};

// Every row that can have an effect with this diagram has one, and the user markers are given by their ratio.
class UsableRows : public MenuRowsOnScreen, public WithParamInterface<Page> {
protected:
    void SetUp() override
    {
        MenuRowsOnScreen::SetUp();
        settings[CINE_SET_SCOPE_KIND] = GetParam().kind;
        settings[CINE_SET_WAVEFORM_GAIN] = CINE_GAIN_FOUR;
        settings[CINE_SET_WAVEFORM_TYPE] = CINE_TYPE_ONE_LINE;
        settings[CINE_SET_FALSE_COLOR] = 1;
        settings[CINE_SET_QUICK_BUTTON] = CINE_BUTTON_DOF;
        settings[CINE_SET_BUTTON_SWITCHES] = CINE_SWITCHES_BAR;
        for (uint32_t marker : {CINE_SET_MARKER_CENTER, CINE_SET_MARKER_ASPECT, CINE_SET_MARKER_SAFE})
            settings[marker] = MARKER_RED;
        for (uint32_t marker : {0, 1, 2})
            settings[marker * CINE_SET_OF_USER + CINE_SET_USER_SIZE] = MARKER_AREA_RATIO;
        open_menu();
        open(GetParam().way);
    }

    static uint32_t setting_of(const cine_row &row)
    {
        const uint32_t setting = cine_row_setting_for_marker(row.setting, cine_menu_state.user);
        return CINE_KIND(setting) == CINE_LONG ? setting - CINE_LONG : setting;
    }

    static Words rows_out_of_place()
    {
        Words names;
        int free_from = CINE_ROWS_TOP;
        for (uint32_t number = CINE_FIRST_ITEM; number < CINE_FIRST_ITEM + cine_pages[page_now()].count; number++) {
            const CanonItem &item = *canon_item(number);
            if (item.y < free_from || item.y + item.h > int(FIELD_MENU))
                names.push_back(canon_name(&item));
            free_from = item.y + item.h;
        }
        return names;
    }

    static Words rows_with_a_list_out_of_place()
    {
        Words names;
        const cine_menu_rows &page = cine_pages[page_now()];
        for (const cine_row *row = page.rows; row < page.rows + page.count; row++) {
            if (CINE_KIND(row->setting) || !canon_row(row->name))
                continue;
            uint32_t place[2];
            memcpy(place, canon_text(canon_top()->dialog, canon_row(row->name)->number, LIST_PLACE), sizeof(place));
            const uint32_t height = cine_setting_choices_count(setting_of(*row)) * cine_video_row_height(page_now());
            if (place[1] < CINE_ROWS_TOP || place[1] + height > FIELD_MENU)
                names.push_back(row->name);
        }
        return names;
    }

    // On the page of a long list: the value stands on one of its screens.
    static void take_from_long_list(const char *value)
    {
        for (uint32_t screens = 0; screens < 3 && !canon_row(value); screens++)
            press("More values");
        press(value);
    }

    static bool takes_each_value(const cine_row &row)
    {
        const uint32_t setting = setting_of(row), before = cine_setting_read(setting);
        for (uint32_t value = 0; value < cine_setting_allowed_count(setting); value++) {
            press(row.name);
            if (CINE_KIND(row.setting) == CINE_LONG)
                take_from_long_list(row.values[value]);
            else
                canon_take(value);
            if (cine_setting_read(setting) != value || value_of(row.name) != row.values[value])
                return false;
        }
        cine_setting_choose(setting, before);
        return true;
    }

    // The rows with values that take each of them and show it afterwards.
    static Words rows_that_take_each_value()
    {
        Words names;
        const cine_menu_rows &page = cine_pages[page_now()];
        for (const cine_row *row = page.rows; row < page.rows + page.count; row++) {
            const bool has_values = !CINE_KIND(row->setting) || CINE_KIND(row->setting) == CINE_LONG;
            canon_menu_closes();
            canon_menu_opens();
            canon_entry();
            open(GetParam().way);
            if (has_values && !canon_row(row->name)->grey && takes_each_value(*row))
                names.push_back(row->name);
        }
        return names;
    }
};

INSTANTIATE_TEST_SUITE_P(Of, UsableRows, Values(
    Page{"First", {}, CINE_KIND_WAVEFORM,
        {"WFM: LCD", "WFM: VF", "WFM Opacity Level", "WFM Function"}},
    Page{"Waveform", {"Waveform Settings"}, CINE_KIND_WAVEFORM,
        {"Size: LCD/VF", "Position", "Type", "Gain", "Vertical Scale for HDR", "Y Position", "Scale"}},
    Page{"Vectorscope", {"Vectorscope Settings"}, CINE_KIND_VECTOR,
        {"Size: LCD/VF", "Position", "Type", "Gain", "Scale"}},
    Page{"Extended", {EXTENDED}, CINE_KIND_WAVEFORM,
        {"Waveform Lines", "Canon Histogram", "Menu Color"}},
    Page{"Trace", {EXTENDED, "Trace and Lines"}, CINE_KIND_VECTOR,
        {"Attack", "Persistence", "Vectorscope Lines"}},
    Page{"Touch", {EXTENDED, "Button and Touch"}, CINE_KIND_WAVEFORM,
        {"Button", "Button Switches", "Tap on Scope", "Quick Bar", "Viewfinder Hint"}},
    Page{"FalseColor", {EXTENDED, "False Color"}, CINE_KIND_WAVEFORM,
        {"Show on", "Levels", "Color Key"}},
    Page{"Markers", {EXTENDED, "Markers"}, CINE_KIND_WAVEFORM,
        {"Show on", "Horizontal Marker", "Vertical Marker", "Grid Marker"}},
    Page{"Center", {EXTENDED, "Markers", "Center Marker"}, CINE_KIND_WAVEFORM,
        {"Center Marker", "Center Marker Type"}},
    Page{"Frames", {EXTENDED, "Markers", "Frames and Masks"}, CINE_KIND_WAVEFORM,
        {"Aspect Marker", "Marker Aspect Ratio", "Safe Area Marker", "Basis for Marker Safe Area",
         "Marker Safe Area %"}},
    Page{"User", {EXTENDED, "Markers", "User Markers", "User Marker 2"}, CINE_KIND_WAVEFORM,
        {"Color", "Reference Area", "Aspect Ratio"}},
    Page{"UserSize", {EXTENDED, "Markers", "User Markers", "User Marker 2", "Size"}, CINE_KIND_WAVEFORM,
        {"Spec. Method"}},
    Page{"UserPlace", {EXTENDED, "Markers", "User Markers", "User Marker 2", "Position"}, CINE_KIND_WAVEFORM,
        {"Spec. Method"}},
    Page{"User1", {EXTENDED, "Markers", "User Markers", "User Marker 1"}, CINE_KIND_WAVEFORM,
        {"Color", "Reference Area", "Aspect Ratio"}},
    Page{"User3", {EXTENDED, "Markers", "User Markers", "User Marker 3"}, CINE_KIND_WAVEFORM,
        {"Color", "Reference Area", "Aspect Ratio"}},
    Page{"User3Place", {EXTENDED, "Markers", "User Markers", "User Marker 3", "Position"}, CINE_KIND_WAVEFORM,
        {"Spec. Method"}}), CaseName{});

TEST_P(UsableRows, StandBelowEachOtherAndAboveTheFieldMenu)
{
    EXPECT_THAT(rows_out_of_place(), IsEmpty());
}

TEST_P(UsableRows, OpenListsThatEndAboveTheFieldMenu)
{
    EXPECT_THAT(rows_with_a_list_out_of_place(), IsEmpty());
}

TEST_P(UsableRows, TakeEachValueOfTheirList)
{
    EXPECT_THAT(rows_that_take_each_value(), ElementsAreArray(GetParam().rows));
}

// ---- the open list of a row ----

class OpenList : public MenuRowsOnScreen {
protected:
    void SetUp() override
    {
        MenuRowsOnScreen::SetUp();
        open_menu();
        press("WFM Function");
    }
};

TEST_F(OpenList, HidesTheFieldMenu)
{
    EXPECT_EQ(canon_top()->list, row("WFM Function").number);
    EXPECT_FALSE(canon_top()->menu_field);
}

TEST_F(OpenList, HasTheKeysForItself)
{
    EXPECT_EQ(canon_event(MAIN_DIAL_RIGHT, 0, 0), FOR_CANON);

    EXPECT_EQ(page_now(), CINE_PAGE_FIRST);
    EXPECT_NE(canon_top()->list, 0u);
}

// New values in the rows would change the list that the user is looking at.
TEST_F(OpenList, StaysAsItIsWhenCanonSaysThatThePageIsOnTop)
{
    constexpr uint32_t ON_TOP = 0x800, GOES_ON = 102;
    settings[CINE_SET_SCOPE_KIND] = CINE_KIND_CIE;

    EXPECT_EQ(canon_event(ON_TOP, 0, 0), GOES_ON);

    EXPECT_EQ(value_of("WFM Function"), "Waveform Monitor");
}

TEST_F(OpenList, KeyMenuLeavesTheOldValue)
{
    canon_back();

    EXPECT_EQ(value_of("WFM Function"), "Waveform Monitor");
    EXPECT_TRUE(canon_top()->menu_field);
    EXPECT_EQ(cine_settings_changes, 0u);
}

TEST_F(OpenList, TakenValueIsKeptAndShown)
{
    canon_take(CINE_KIND_CIE);

    EXPECT_EQ(settings[CINE_SET_SCOPE_KIND], CINE_KIND_CIE);
    EXPECT_EQ(value_of("WFM Function"), "CIE Diagram");
    EXPECT_TRUE(canon_top()->menu_field);
}

// Canon has no value for us, or one of another length.
class ListWithoutAnAnswer : public OpenList, public WithParamInterface<uint32_t> {};

INSTANTIATE_TEST_SUITE_P(Bytes, ListWithoutAnAnswer, Values(0u, 2u), testing::PrintToStringParamName());

TEST_P(ListWithoutAnAnswer, LeavesTheOldValue)
{
    canon.get = {1, GetParam()};

    canon_take(CINE_KIND_CIE);

    EXPECT_EQ(value_of("WFM Function"), "Waveform Monitor");
    EXPECT_EQ(cine_settings_changes, 0u);
}

TEST_P(ListWithoutAnAnswer, TakesAValueTheNextTime)
{
    canon.get = {1, GetParam()};
    canon_take(CINE_KIND_CIE);

    choose("WFM Function", CINE_KIND_CIE);

    EXPECT_EQ(value_of("WFM Function"), "CIE Diagram");
}

// ---- rows that depend on another one of the same page ----

class WaveformPage : public MenuRowsOnScreen {
protected:
    void SetUp() override
    {
        MenuRowsOnScreen::SetUp();
        open_menu();
        open({"Waveform Settings"});
    }
};

TEST_F(WaveformPage, FirstLevelIsGrayWithoutGain)
{
    choose("Gain", CINE_GAIN_FOUR);
    EXPECT_FALSE(row("Y Position").grey);

    choose("Gain", CINE_GAIN_NONE);
    EXPECT_TRUE(row("Y Position").grey);
    EXPECT_EQ(row("Y Position").values, 0u);
}

TEST_F(WaveformPage, FirstLevelComesDownToHalfWithGain2x)
{
    choose("Gain", CINE_GAIN_FOUR);
    choose("Y Position", 6);
    EXPECT_EQ(value_of("Y Position"), "75%");

    choose("Gain", CINE_GAIN_TWO);

    EXPECT_EQ(value_of("Y Position"), "50%");
    EXPECT_EQ(row("Y Position").values, 5u);
}

TEST_F(WaveformPage, PositionIsGrayInFullscreen)
{
    choose("Size: LCD/VF", CINE_FULLSCREEN);

    EXPECT_TRUE(row("Position").grey);
}

TEST_F(MenuRowsOnScreen, ValueThatWasChangedOnAPageAboveIsShownBelow)
{
    open_menu();
    open({EXTENDED, "Markers", "Center Marker"});
    choose("Center Marker", MARKER_GREEN);

    canon_back();

    EXPECT_EQ(value_of("Center Marker"), "Green");
}

// ---- a tool that cannot work now ----

TEST_F(MenuRowsOnScreen, RowOfAToolThatCannotWorkSaysTheReasonOfThePageCine)
{
    refused[CINE_SET_SCOPE_REAR] = "The memory is in use.";
    open_menu();
    EXPECT_TRUE(row("WFM: LCD").grey);

    press("WFM: LCD");

    EXPECT_EQ(reason(), "The memory is in use.");
}

TEST_F(MenuRowsOnScreen, RowOfAToolThatCanWorkAgainIsUsableWhenItsPageIsOnTop)
{
    refused[CINE_SET_SCOPE_REAR] = "The memory is in use.";
    open_menu();
    open({"Waveform Settings"});
    refused.clear();

    canon_back();

    EXPECT_FALSE(row("WFM: LCD").grey);
}

// ---- the screen that says why a row is gray ----

struct GrayRow {
    const char *name;
    Way way;
    const char *row, *why;
};

class Reason : public MenuRowsOnScreen, public WithParamInterface<GrayRow> {
protected:
    void SetUp() override
    {
        MenuRowsOnScreen::SetUp();
        open_menu();
        open(GetParam().way);
    }
};

INSTANTIATE_TEST_SUITE_P(Of, Reason, Values(
    GrayRow{"ARowWithAList", {EXTENDED, "Trace and Lines"}, "Vectorscope Lines",
        "Set WFM Function to Vectorscope to use this function."},
    GrayRow{"SelectLine", {"Waveform Settings"}, "Select Line", "Set Type to Select Line to use this function."},
    GrayRow{"ANumber", {EXTENDED, "Markers", "Frames and Masks"}, "Custom Ratio W",
        "Set Aspect Marker to use this function."},
    GrayRow{"ALongList", {EXTENDED, "Markers", "Frames and Masks"}, "Marker Safe Area %",
        "Set Safe Area Marker to use this function."}), CaseName{});

TEST_P(Reason, HasTheNameOfTheRowAndTheSentence)
{
    press(GetParam().row);

    EXPECT_STREQ(canon_title(), GetParam().row);
    EXPECT_EQ(reason(), GetParam().why);
}

TEST_P(Reason, StandsAloneOnTheScreen)
{
    press(GetParam().row);

    EXPECT_FALSE(canon_item(2)->visible);
    EXPECT_FALSE(canon_item(3)->visible);
    EXPECT_TRUE(canon_item(REASON)->visible);
    EXPECT_FALSE(canon_item(5)->visible);
    EXPECT_FALSE(canon_item(6)->visible);
}

TEST_P(Reason, LeavesTheRowAsItWas)
{
    const Words before = rows_on_screen();
    press(GetParam().row);

    canon_back();

    EXPECT_EQ(rows_on_screen(), before);
    EXPECT_EQ(cine_settings_changes, 0u);
}

// 0 and every odd number are errors.
class RefusedReason : public WaveformPage, public WithParamInterface<uint32_t> {};

INSTANTIATE_TEST_SUITE_P(With, RefusedReason, Values(0u, 0x17u), testing::PrintToStringParamName());

TEST_P(RefusedReason, LeavesThePageOpen)
{
    canon.reason = {1, GetParam()};

    press("Select Line");

    EXPECT_EQ(page_now(), CINE_PAGE_WAVEFORM);
}

TEST_P(RefusedReason, ComesWithTheNextPress)
{
    canon.reason = {1, GetParam()};
    press("Select Line");

    press("Select Line");

    EXPECT_EQ(reason(), "Set Type to Select Line to use this function.");
}

TEST_F(WaveformPage, ReasonIsThereWithoutItsTitleToo)
{
    canon.title_dialog = {1, 0};

    press("Select Line");

    EXPECT_EQ(reason(), "Set Type to Select Line to use this function.");
}

// ---- the page with the values of a long list ----

class LongList : public MenuRowsOnScreen {
protected:
    void SetUp() override
    {
        MenuRowsOnScreen::SetUp();
        settings[CINE_SET_MARKER_ASPECT] = MARKER_RED;
        open_menu();
        open({EXTENDED, "Markers", "Frames and Masks"});
    }
};

TEST_F(LongList, ShowsSixValuesAndTheOneInUse)
{
    settings[CINE_SET_MARKER_RATIO] = MARKER_14_9;

    press("Marker Aspect Ratio");

    EXPECT_THAT(rows_on_screen(), ElementsAre("4:3: ", "13:9: ", "14:9: Selected", "16:9: ", "1.375:1: ", "1.66:1: ",
                                              "More values: "));
}

TEST_F(LongList, OpensWhereTheValueInUseStands)
{
    settings[CINE_SET_MARKER_RATIO] = MARKER_185;

    press("Marker Aspect Ratio");

    EXPECT_THAT(rows_on_screen(), ElementsAre("1.75:1: ", "1.85:1: Selected", "1.90:1: ", "2.35:1: ", "2.39:1: ",
                                              "9:16: ", "More values: "));
}

// Four of the 16 values are left, so two of the screen before are there again.
TEST_F(LongList, LastValuesFillTheScreenToo)
{
    press("Marker Aspect Ratio");
    press("More values");

    press("More values");

    EXPECT_THAT(rows_on_screen(), ElementsAre("2.39:1: ", "9:16: ", "4:5: ", "2:1: ", "1:1: ", "Custom: ",
                                              "More values: "));
}

TEST_F(LongList, FirstValuesComeAfterTheLast)
{
    settings[CINE_SET_MARKER_RATIO] = MARKER_CUSTOM;
    press("Marker Aspect Ratio");

    press("More values");

    EXPECT_THAT(rows_on_screen(), testing::Contains("4:3: "));
}

TEST_F(LongList, TakenValueClosesThePage)
{
    press("Marker Aspect Ratio");

    press("16:9");

    EXPECT_EQ(page_now(), CINE_PAGE_FRAMES);
    EXPECT_EQ(value_of("Marker Aspect Ratio"), "16:9");
    EXPECT_EQ(settings[CINE_SET_MARKER_RATIO], MARKER_16_9);
}

TEST_F(LongList, KeyMenuLeavesTheOldValue)
{
    press("Marker Aspect Ratio");
    press("More values");

    canon_back();

    EXPECT_EQ(value_of("Marker Aspect Ratio"), "4:3");
    EXPECT_EQ(cine_settings_changes, 0u);
}

// ---- "Reset Position", the row that brings moved diagrams back ----

class ResetPosition : public MenuRowsOnScreen {
protected:
    static void open_touch_page()
    {
        open_menu();
        open({EXTENDED, "Button and Touch"});
    }
};

TEST_F(ResetPosition, IsAwayWhileNoDiagramHasMoved)
{
    open_touch_page();

    EXPECT_EQ(canon_row("Reset Position"), nullptr);
    EXPECT_EQ(canon_top()->rows, 5u);
}

TEST_F(ResetPosition, IsThereWhenADiagramHasMoved)
{
    cine_position_choose(1, CINE_PLACE(400u, 200u));

    open_touch_page();

    EXPECT_EQ(value_of("Reset Position"), "");
    EXPECT_EQ(canon_top()->rows, 6u);
}

TEST_F(ResetPosition, BringsBothDiagramsBackAndSaysSo)
{
    cine_position_choose(0, CINE_PLACE(400u, 200u));
    cine_position_choose(1, CINE_PLACE(400u, 200u));
    open_touch_page();

    press("Reset Position");

    EXPECT_EQ(cine_position_read(0), 0u);
    EXPECT_EQ(cine_position_read(1), 0u);
    EXPECT_EQ(value_of("Reset Position"), "Done");
}

TEST_F(ResetPosition, IsThereAgainAfterTheNextMove)
{
    cine_position_choose(1, CINE_PLACE(400u, 200u));
    open_touch_page();
    press("Reset Position");
    canon_back();

    cine_position_choose(0, CINE_PLACE(400u, 200u));
    press("Button and Touch");

    EXPECT_EQ(value_of("Reset Position"), "");
}
