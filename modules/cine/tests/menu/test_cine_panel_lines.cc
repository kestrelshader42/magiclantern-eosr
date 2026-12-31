// The settings as a panel over the live picture: which lines it has, their words and places on both displays, and what
// lies under a finger.
// How to run it: README.md
// FROM: cine_panel_lines.c cine_menu_rows.c cine_menu_settings.c cine_menu_digits.c cine_markers_plan.c
// FROM: cine_waveform_plan.c cine_dialog_items.c fake_canon_dialog.c
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>
#include "canon_test.h"
#include "case_name.h"
#include "panel_view.h"

using testing::ElementsAreArray;
using testing::Gt;
using testing::IsEmpty;
using testing::SizeIs;
using testing::Values;
using testing::WithParamInterface;

using Words = std::vector<std::string>;
using Item = struct live_dialog_item;

constexpr uint32_t SELECTED_LINE = 540;
constexpr uint32_t PITCH = CINE_PANEL_PITCH, LINES = CINE_PANEL_LINES;

class PanelLines : public CanonTest {
protected:
    // ---- one picture ----
    static std::vector<Item> draw(PanelView view, uint32_t display = REAR)
    {
        static cine_panel_words words;
        std::vector<Item> items(CINE_PANEL_ITEMS + 10);
        items.resize(cine_video_panel_items_make(view, display, SELECTED_LINE, &words, items.data()));
        return items;
    }
    static uint32_t line_of(const Item &item) { return (item.y - CINE_PANEL_TOP) / PITCH; }

    // The words of the head and of each line, those of one line with " | " between them. "(gray)", "* " at the mark.
    static Words lines_of(PanelView view)
    {
        Words lines(1 + LINES);
        for (const Item &item : draw(view)) {
            std::string &line = lines[line_of(item)];
            if (item.kind == LIVE_ITEM_FIELD)
                line += "* ";
            if (item.kind != LIVE_ITEM_TEXT)
                continue;
            line += (line.empty() || line == "* " ? "" : " | ") + std::string(item.text);
            if (item.colour & LIVE_TEXT_GREY)
                line += " (gray)";
        }
        while (!lines.empty() && lines.back().empty())
            lines.pop_back();
        return lines;
    }

    // ---- all pictures ----
    // The pages of one user marker are not among them: they are set in the menu.
    static std::vector<PanelView> all_pages()
    {
        std::vector<PanelView> pages;
        for (uint32_t page = CINE_PAGE_FIRST; page <= CINE_PAGE_USERS; page++)
            pages.push_back(view_of(page));
        return pages;
    }
    // Each page and each list of a row, on each place to which it can be turned
    static std::vector<PanelView> all_screens()
    {
        std::vector<PanelView> screens;
        for (PanelView view : all_pages()) {
            const uint32_t rows = cine_video_panel_count(view);
            for (view.list = 0; view.list <= rows; view.list++) {
                const uint32_t count = cine_video_panel_count(view);
                for (view.first = 0; count && (!view.first || view.first + LINES <= count); view.first++)
                    screens.push_back(view);
            }
        }
        return screens;
    }
    static std::string name_of(PanelView view)
    {
        return "page " + std::to_string(view.page) + ", list " + std::to_string(view.list) + ", from line " +
               std::to_string(view.first);
    }
    // The screens on which something is wrong, on either display, at either side, with and without a ground
    template <class Check> static Words screens_where(Check is_wrong)
    {
        Words found;
        for (PanelView view : all_screens())
            for (uint32_t look = 0; look < 8; look++) {
                view.right = look & 1;
                view.solid = look >> 1 & 1;
                const uint32_t display = look >> 2;
                if (is_wrong(view, display, draw(view, display)))
                    found.push_back(name_of(view) + ", look " + std::to_string(look));
            }
        return found;
    }

    void SetUp() override
    {
        CanonTest::SetUp();
        others[CINE_OTHER_LINE] = SELECTED_LINE;
    }
};

// ---- what stands on it ----

struct Screen {
    const char *name;
    uint32_t page, list, first;
    Words lines;
};

class PanelScreen : public PanelLines, public WithParamInterface<Screen> {};

INSTANTIATE_TEST_SUITE_P(Page, PanelScreen, Values(
    Screen{"First", CINE_PAGE_FIRST, 0, 0,
        {"Assistance Functions | Up | Dn", "WFM: LCD | Off", "WFM: VF | Off", "WFM Opacity Level | Standard (60%)",
         "WFM Function | Waveform Monitor", "Waveform Settings"}},
    Screen{"FirstLowerEnd", CINE_PAGE_FIRST, 0, 2,
        {"Assistance Functions | Up | Dn", "WFM Opacity Level | Standard (60%)", "WFM Function | Waveform Monitor",
         "Waveform Settings", "Vectorscope Settings", "Extended Settings"}},
    Screen{"Waveform", CINE_PAGE_WAVEFORM, 0, 0,
        {"Back | Waveform Settings | Up | Dn", "Size: LCD/VF | Normal", "Position | Right", "Type | Line",
         "Gain | 1x", "Vertical Scale for HDR | IRE"}},
    Screen{"WaveformLowerEnd", CINE_PAGE_WAVEFORM, 0, 3,
        {"Back | Waveform Settings | Up | Dn", "Gain | 1x", "Vertical Scale for HDR | IRE",
         "Y Position (gray) | 0% (gray)", "Select Line (gray) | --- (gray)", "Scale | Off"}},
    Screen{"Vectorscope", CINE_PAGE_VECTOR, 0, 0,
        {"Back | Vectorscope Settings", "Size: LCD/VF | Normal", "Position | Right", "Type | Normal", "Gain | 1x",
         "Scale | Off"}},
    Screen{"Extended", CINE_PAGE_EXTENDED, 0, 0,
        {"Back | Extended Settings | Up | Dn", "Waveform Lines | Off", "Trace and Lines",
         "Canon Histogram | Smart Hide", "Button and Touch", "False Color"}},
    Screen{"ExtendedLowerEnd", CINE_PAGE_EXTENDED, 0, 2,
        {"Back | Extended Settings | Up | Dn", "Canon Histogram | Smart Hide", "Button and Touch", "False Color",
         "Markers", "Menu Color | Cine Orange"}},
    Screen{"Trace", CINE_PAGE_TRACE, 0, 0,
        {"Back | Trace and Lines", "Attack | Normal", "Persistence | Off", "Vectorscope Lines (gray) | Off (gray)"}},
    Screen{"Touch", CINE_PAGE_TOUCH, 0, 0,
        {"Back | Button and Touch", "Button | Off", "Button Switches (gray) | WFM: All (gray)",
         "Tap on Scope | Normal / 2x", "Quick Bar | Off", "Viewfinder Hint (gray) | Off (gray)"}},
    Screen{"FalseColor", CINE_PAGE_FALSE_COLOR, 0, 0,
        {"Back | False Color", "Show on | Off", "Levels (gray) | Auto (gray)", "Color Key (gray) | Off (gray)"}},
    Screen{"Markers", CINE_PAGE_MARKERS, 0, 0,
        {"Back | Markers | Up | Dn", "Show on | Off", "Center Marker | Off", "Horizontal Marker | Off",
         "Vertical Marker | Off", "Grid Marker | Off"}},
    Screen{"MarkersLowerEnd", CINE_PAGE_MARKERS, 0, 2,
        {"Back | Markers | Up | Dn", "Horizontal Marker | Off", "Vertical Marker | Off", "Grid Marker | Off",
         "Frames and Masks", "User Markers"}},
    Screen{"Center", CINE_PAGE_CENTER, 0, 0,
        {"Back | Center Marker", "Center Marker | Off", "Center Marker Type (gray) | Cross 1 (gray)"}},
    Screen{"Frames", CINE_PAGE_FRAMES, 0, 0,
        {"Back | Frames and Masks | Up | Dn", "Aspect Marker | Off", "Marker Aspect Ratio (gray) | 4:3 (gray)",
         "Custom Ratio W (gray)", "Custom Ratio H (gray)", "Safe Area Marker | Off"}},
    Screen{"FramesLowerEnd", CINE_PAGE_FRAMES, 0, 2,
        {"Back | Frames and Masks | Up | Dn", "Custom Ratio W (gray)", "Custom Ratio H (gray)",
         "Safe Area Marker | Off", "Basis for Marker Safe Area (gray) | Whole Picture (gray)",
         "Marker Safe Area % (gray) | 80% (Side Length) (gray)"}},
    Screen{"Users", CINE_PAGE_USERS, 0, 0,
        {"Back | User Markers", "User Marker 1 (gray) | Off (gray)", "User Marker 2 (gray) | Off (gray)",
         "User Marker 3 (gray) | Off (gray)"}}), CaseName{});
INSTANTIATE_TEST_SUITE_P(List, PanelScreen, Values(
    Screen{"OfFourValues", CINE_PAGE_FIRST, 4, 0,
        {"Back | WFM Function", "* Waveform Monitor", "Vectorscope", "Histogram", "CIE Diagram"}},
    Screen{"OfManyValues", CINE_PAGE_FRAMES, 2, 3,
        {"Back | Marker Aspect Ratio | Up | Dn", "16:9", "1.375:1", "1.66:1", "1.75:1", "1.85:1"}}), CaseName{});

TEST_P(PanelScreen, HasTheRowsOfTheMenuWithTheirValues)
{
    PanelView view = view_of(GetParam().page, GetParam().list);
    view.first = GetParam().first;

    EXPECT_THAT(lines_of(view), ElementsAreArray(GetParam().lines));
}

TEST_F(PanelLines, FirstPageHasTheSecondTabOfTheMenuAsItsLastRow)
{
    EXPECT_EQ(cine_video_panel_count(view_of(CINE_PAGE_FIRST)), 7u);
    EXPECT_STREQ(cine_video_panel_row(CINE_PAGE_FIRST, 6)->name, "Extended Settings");
    EXPECT_EQ(cine_video_panel_row(CINE_PAGE_FIRST, 7), nullptr);
}

TEST_F(PanelLines, ResetPositionIsThereOnlyWhileADiagramIsMoved)
{
    EXPECT_EQ(cine_video_panel_count(view_of(CINE_PAGE_TOUCH)), 5u);

    move_diagram(1);

    EXPECT_EQ(cine_video_panel_count(view_of(CINE_PAGE_TOUCH)), 6u);
    EXPECT_STREQ(cine_video_panel_row(CINE_PAGE_TOUCH, 5)->name, "Reset Position");
}

// ---- values ----

TEST_F(PanelLines, RowShowsTheValueInUse)
{
    settings[CINE_SET_SCOPE_KIND] = CINE_KIND_CIE;

    EXPECT_EQ(lines_of(view_of(CINE_PAGE_FIRST))[4], "WFM Function | CIE Diagram");
}

// As in the menu: its page has a row of the same name.
TEST_F(PanelLines, RowThatOpensTheCenterMarkerShowsItsColor)
{
    settings[CINE_SET_MARKER_CENTER] = MARKER_GREEN;

    EXPECT_EQ(lines_of(view_of(CINE_PAGE_MARKERS))[2], "Center Marker | Green");
}

TEST_F(PanelLines, SelectLineShowsItsNumberWhenItIsInUse)
{
    PanelView view = view_of(CINE_PAGE_WAVEFORM);
    view.first = 3;
    settings[CINE_SET_WAVEFORM_TYPE] = CINE_TYPE_ONE_LINE;

    EXPECT_EQ(lines_of(view)[4], "Select Line | 540");
}

struct Kind {
    const char *name;
    int kind;
    Words lines;
};

class MarkInTheList : public PanelLines, public WithParamInterface<Kind> {};

INSTANTIATE_TEST_SUITE_P(Of, MarkInTheList, Values(
    Kind{"Waveform", CINE_KIND_WAVEFORM, {"* Waveform Monitor", "Vectorscope", "Histogram", "CIE Diagram"}},
    Kind{"Vectorscope", CINE_KIND_VECTOR, {"Waveform Monitor", "* Vectorscope", "Histogram", "CIE Diagram"}},
    Kind{"Histogram", CINE_KIND_HISTOGRAM, {"Waveform Monitor", "Vectorscope", "* Histogram", "CIE Diagram"}},
    Kind{"CieDiagram", CINE_KIND_CIE, {"Waveform Monitor", "Vectorscope", "Histogram", "* CIE Diagram"}}),
    CaseName{});

TEST_P(MarkInTheList, StandsAtTheValueInUse)
{
    settings[CINE_SET_SCOPE_KIND] = GetParam().kind;

    Words lines = lines_of(view_of(CINE_PAGE_FIRST, 4));
    lines.erase(lines.begin());  // the head

    EXPECT_THAT(lines, ElementsAreArray(GetParam().lines));
}

// ---- why a row is gray ----

struct Reason {
    const char *name;
    uint32_t page, row;
    const char *lines;
};

class PanelReason : public PanelLines, public WithParamInterface<Reason> {};

INSTANTIATE_TEST_SUITE_P(With, PanelReason, Values(
    Reason{"OneLine", CINE_PAGE_USERS, 1, "Set this in the menu, before the clip."},
    Reason{"TwoLines", CINE_PAGE_TOUCH, 5, "Set Button to one of the buttons to use | this function."}), CaseName{});

TEST_P(PanelReason, StandsInThePlaceOfTheRow)
{
    PanelView view = view_of(GetParam().page);
    view.note = GetParam().row;

    EXPECT_EQ(lines_of(view)[GetParam().row], GetParam().lines);
}

// The note is one of a row that was gray a moment ago.
TEST_F(PanelLines, RowThatIsNotGrayAnyMoreKeepsItsName)
{
    PanelView view = view_of(CINE_PAGE_FIRST);
    view.note = 1;

    EXPECT_EQ(lines_of(view)[1], "WFM: LCD | Off");
}

TEST_F(PanelLines, RowOfAToolThatCannotWorkSaysTheReasonOfThePageCine)
{
    PanelView view = view_of(CINE_PAGE_FIRST);
    refused[CINE_SET_SCOPE_REAR] = "The memory is in use.";
    EXPECT_EQ(lines_of(view)[1], "WFM: LCD (gray) | Off (gray)");

    view.note = 1;

    EXPECT_EQ(lines_of(view)[1], "The memory is in use.");
}

class AllReasons : public PanelLines {
protected:
    // The rows with this property, once for each value of each setting. "check" gets the page with the row as its note,
    // and why the row is gray, or "".
    template <class Check> static Words rows_where(Check check)
    {
        Words found;
        for (uint32_t setting = 0; setting < CINE_SET_USER_2; setting++) {
            for (uint32_t value = 0; value < cine_setting_choices_count(setting); value++) {
                settings[setting] = value;
                for (const PanelView &row : all_rows())
                    if (check(row, why(row)))
                        found.push_back(name_of(row) + ", row " + std::to_string(row.note) + ": " + why(row));
            }
            settings[setting] = 0;
        }
        return found;
    }
    static std::string why(PanelView row)
    {
        const char *reason = cine_video_panel_reason(cine_video_panel_row(row.page, row.note - 1));
        return reason ? reason : "";
    }

    // The row is the last line that is seen, or on the first screen.
    static std::vector<PanelView> all_rows()
    {
        std::vector<PanelView> rows;
        for (PanelView view : all_pages()) {
            const uint32_t count = cine_video_panel_count(view);
            for (uint32_t row = 1; row <= count; row++) {
                view.note = row;
                view.first = row > LINES ? row - LINES : 0;
                rows.push_back(view);
            }
        }
        return rows;
    }

    static bool is_gray(PanelView, const std::string &why) { return !why.empty(); }
    static bool has_two_lines(PanelView, const std::string &why) { return why.size() > CINE_PANEL_REASON_LETTERS; }
    static bool is_too_long(PanelView, const std::string &why) { return why.size() > CINE_PANEL_REASON_MOST; }
    static bool has_a_wrong_gray(PanelView view, const std::string &why)
    {
        const uint32_t line = view.note - view.first;
        view.note = 0;
        return (lines_of(view)[line].find("(gray)") != std::string::npos) != !why.empty();
    }
    static bool is_not_whole(PanelView view, const std::string &why)
    {
        if (why.empty())
            return false;
        const uint32_t line = view.note - view.first;
        Words texts;
        for (const Item &item : draw(view))
            if (item.kind == LIVE_ITEM_TEXT && line_of(item) == line)
                texts.push_back(item.text);
        if (why.size() <= CINE_PANEL_REASON_LETTERS)
            return texts != Words{why};
        return texts.size() != 2 || texts[0] + " " + texts[1] != why ||
               std::max(texts[0].size(), texts[1].size()) > CINE_PANEL_REASON_LETTERS;
    }
};

// So that the tests below have looked at something
TEST_F(AllReasons, AreManyAndSomeOfThemHaveTwoLines)
{
    EXPECT_THAT(rows_where(is_gray), SizeIs(Gt(100u)));
    EXPECT_THAT(rows_where(has_two_lines), SizeIs(Gt(20u)));
}

TEST_F(AllReasons, StandThereWithAllTheirWordsInOneOrTwoLines)
{
    EXPECT_THAT(rows_where(is_not_whole), IsEmpty());
}

TEST_F(AllReasons, AreNotLongerThanTwoLines)
{
    EXPECT_THAT(rows_where(is_too_long), IsEmpty());
}

TEST_F(AllReasons, MakeTheirRowsGrayAndNoOtherOnes)
{
    EXPECT_THAT(rows_where(has_a_wrong_gray), IsEmpty());
}

struct MenuRow {
    const char *name;
    uint32_t page, row;
};

class RowOnlyForTheMenu : public PanelLines, public WithParamInterface<MenuRow> {};

// Behind it stands a number that is typed, or a page that all three markers share.
INSTANTIATE_TEST_SUITE_P(Is, RowOnlyForTheMenu, Values(
    MenuRow{"CustomRatioW", CINE_PAGE_FRAMES, 2}, MenuRow{"CustomRatioH", CINE_PAGE_FRAMES, 3},
    MenuRow{"UserMarker1", CINE_PAGE_USERS, 0}, MenuRow{"UserMarker2", CINE_PAGE_USERS, 1},
    MenuRow{"UserMarker3", CINE_PAGE_USERS, 2}), CaseName{});

TEST_P(RowOnlyForTheMenu, SaysThatItIsSetBeforeTheClip)
{
    settings[CINE_SET_MARKER_ASPECT] = MARKER_RED;
    settings[CINE_SET_MARKER_RATIO] = MARKER_CUSTOM;

    EXPECT_STREQ(cine_video_panel_reason(cine_video_panel_row(GetParam().page, GetParam().row)),
                 "Set this in the menu, before the clip.");
}

// ---- where it stands ----

struct Corner {
    const char *name;
    uint32_t display, right;
    int x, y;
};

class PanelCorner : public PanelLines, public WithParamInterface<Corner> {};

INSTANTIATE_TEST_SUITE_P(On, PanelCorner, Values(
    Corner{"RearScreenLeft", REAR, 0, 4, 72}, Corner{"RearScreenRight", REAR, 1, 248, 72},
    Corner{"ViewfinderLeft", FINDER, 0, 46, 92}, Corner{"ViewfinderRight", FINDER, 1, 332, 92}), CaseName{});

TEST_P(PanelCorner, IsWhereTheFirstItemStands)
{
    PanelView view = view_of(CINE_PAGE_FIRST);
    view.right = GetParam().right;

    const Item first = draw(view, GetParam().display).front();

    EXPECT_EQ(first.x, GetParam().x);
    EXPECT_EQ(first.y, GetParam().y);
}

// 40 for the head and for each line
TEST_F(PanelLines, HeightIsThatOfTheHeadAndUpToFiveLines)
{
    EXPECT_EQ(cine_video_panel_height(view_of(CINE_PAGE_CENTER)), 120u);
    EXPECT_EQ(cine_video_panel_height(view_of(CINE_PAGE_TRACE)), 160u);
    EXPECT_EQ(cine_video_panel_height(view_of(CINE_PAGE_FIRST)), 240u);
}

class EachScreen : public PanelLines {
protected:
    // So that Reset Position is there too
    void SetUp() override
    {
        PanelLines::SetUp();
        move_diagram(0);
    }

    static uint32_t count_of(const std::vector<Item> &items, uint32_t kind)
    {
        uint32_t count = 0;
        for (const Item &item : items)
            count += item.kind == kind;
        return count;
    }
    static bool leaves_the_panel(PanelView view, uint32_t display, const std::vector<Item> &items)
    {
        const int left = display ? view.right ? 332 : 46 : view.right ? 248 : 4, top = display ? 92 : 72;
        const int right = left + 344, bottom = top + cine_video_panel_height(view);
        for (const Item &item : items)
            if (item.x < left || item.y < top || item.x + item.w > right || item.y + item.h > bottom)
                return true;
        return items.empty() || right > 720 || bottom > (display ? 540 : 480);
    }
    static bool is_no_dialog_for_canon(PanelView, uint32_t, const std::vector<Item> &items)
    {
        uint32_t resource[CINE_PANEL_RESOURCE_BYTES / 4];
        return items.size() > CINE_PANEL_ITEMS ||
               !cine_live_dialog_write(CANON_DIALOGS, items.data(), items.size(), resource, sizeof(resource));
    }
    static bool has_a_text_that_does_not_fit(PanelView, uint32_t, const std::vector<Item> &items)
    {
        for (const Item &item : items)
            if (item.kind == LIVE_ITEM_TEXT && (!item.text || !*item.text || strlen(item.text) > LIVE_TEXT_LETTERS))
                return true;
        return false;
    }
    // The head has a title and an X, and it can have Back, Up and Dn.
    static bool has_other_buttons(PanelView view, uint32_t, const std::vector<Item> &items)
    {
        const uint32_t count = cine_video_panel_count(view);
        const uint32_t back = view.list || view.page != CINE_PAGE_FIRST, arrows = count > LINES ? 2 : 0;
        return count_of(items, LIVE_ITEM_BUTTON) != 2 + back + arrows + (count < LINES ? count : LINES);
    }
    static bool has_a_wrong_ground(PanelView view, uint32_t display, const std::vector<Item> &items)
    {
        return count_of(items, LIVE_ITEM_GROUND) != (view.solid || display ? 1u : 0u);
    }
    // The rows whose list has more or fewer lines than the setting has values now
    static Words lists_of_another_length()
    {
        Words found;
        for (PanelView view : all_pages()) {
            const uint32_t rows = cine_video_panel_count(view);
            for (uint32_t row = 0; row < rows; row++) {
                view.list = row + 1;
                const uint32_t setting = cine_video_panel_setting(cine_video_panel_row(view.page, row));
                if (cine_video_panel_count(view) != (setting == CINE_NOTHING ? 0 : cine_setting_allowed_count(setting)))
                    found.push_back(name_of(view));
            }
        }
        return found;
    }
    // The head has the name of the page or of the row with the list.
    static bool has_another_head(PanelView view, uint32_t, const std::vector<Item> &)
    {
        view.right = 0;
        const char *title = view.page ? cine_pages[view.page].title : "Assistance Functions";
        return lines_of(view)[0].find(view.list ? cine_video_panel_row(view.page, view.list - 1)->name : title) ==
               std::string::npos;
    }
    // Each line has the name of its row, or its value of the list.
    static bool has_another_line(PanelView view, uint32_t, const std::vector<Item> &)
    {
        view.right = 0;
        const Words lines = lines_of(view);
        for (uint32_t line = 1; line < lines.size(); line++) {
            const uint32_t n = view.first + line - 1;
            const cine_row *row = cine_video_panel_row(view.page, view.list ? view.list - 1 : n);
            if (lines[line].find(view.list ? row->values[n] : row->name) == std::string::npos)
                return true;
        }
        const uint32_t count = cine_video_panel_count(view);
        return lines.size() != 1 + (count < LINES ? count : LINES);
    }
};

// So that the tests below have looked at something
TEST_F(EachScreen, IsOneOfMany)
{
    EXPECT_THAT(all_screens(), SizeIs(Gt(50u)));
}

TEST_F(EachScreen, OfAListHasAllValuesThatCanBeChosenNow)
{
    EXPECT_THAT(lists_of_another_length(), IsEmpty());
}

TEST_F(EachScreen, HasItsNameInTheHead)
{
    EXPECT_THAT(screens_where(has_another_head), IsEmpty());
}

TEST_F(EachScreen, StaysInsideThePanelAndTheDisplay)
{
    EXPECT_THAT(screens_where(leaves_the_panel), IsEmpty());
}

TEST_F(EachScreen, FitsIntoTheRoomForItsDialog)
{
    EXPECT_THAT(screens_where(is_no_dialog_for_canon), IsEmpty());
}

TEST_F(EachScreen, HasOnlyTextsThatFitIntoALine)
{
    EXPECT_THAT(screens_where(has_a_text_that_does_not_fit), IsEmpty());
}

TEST_F(EachScreen, HasTheButtonsOfItsHeadAndOneForEachLine)
{
    EXPECT_THAT(screens_where(has_other_buttons), IsEmpty());
}

TEST_F(EachScreen, HasAGroundInTheViewfinderAndOverADiagram)
{
    EXPECT_THAT(screens_where(has_a_wrong_ground), IsEmpty());
}

TEST_F(EachScreen, HasTheRowsOrValuesFromItsFirstLineOn)
{
    EXPECT_THAT(screens_where(has_another_line), IsEmpty());
}

struct NoView {
    const char *name;
    uint32_t page, list, first;
};

class ViewThatCannotBe : public PanelLines, public WithParamInterface<NoView> {};

// Row 5 of the first page opens the page Waveform Settings.
INSTANTIATE_TEST_SUITE_P(With, ViewThatCannotBe, Values(
    NoView{"AGapAtTheEnd", CINE_PAGE_FIRST, 0, 3}, NoView{"NoSuchPage", 63, 0, 0},
    NoView{"NoSuchRow", CINE_PAGE_FIRST, 15, 0}, NoView{"ARowWithoutAList", CINE_PAGE_FIRST, 5, 0}), CaseName{});

TEST_P(ViewThatCannotBe, DrawsNothing)
{
    PanelView view = view_of(GetParam().page, GetParam().list);
    view.first = GetParam().first;

    EXPECT_THAT(draw(view), IsEmpty());
}

// ---- the finger ----

struct Finger {
    const char *name;
    uint32_t page, x, y, hits;
};

class FingerOnPanel : public PanelLines, public WithParamInterface<Finger> {};

INSTANTIATE_TEST_SUITE_P(FirstPage, FingerOnPanel, Values(
    Finger{"Title", CINE_PAGE_FIRST, 20, 20, CINE_PANEL_NOTHING},
    Finger{"Up", CINE_PAGE_FIRST, 234, 20, CINE_PANEL_UP},
    Finger{"Down", CINE_PAGE_FIRST, 278, 20, CINE_PANEL_DOWN},
    Finger{"X", CINE_PAGE_FIRST, 322, 20, CINE_PANEL_CLOSE},
    Finger{"FirstLine", CINE_PAGE_FIRST, 100, 60, CINE_PANEL_LINE},
    Finger{"LastLine", CINE_PAGE_FIRST, 100, 220, CINE_PANEL_LINE + 4},
    Finger{"BelowIt", CINE_PAGE_FIRST, 100, 240, CINE_PANEL_NOTHING},
    Finger{"BesideIt", CINE_PAGE_FIRST, 344, 60, CINE_PANEL_NOTHING}), CaseName{});
INSTANTIATE_TEST_SUITE_P(ShortPage, FingerOnPanel, Values(
    Finger{"Back", CINE_PAGE_TRACE, 28, 20, CINE_PANEL_BACK},
    Finger{"Title", CINE_PAGE_TRACE, 150, 20, CINE_PANEL_NOTHING},
    Finger{"TitleWhereALongPageHasAnArrow", CINE_PAGE_TRACE, 278, 20, CINE_PANEL_NOTHING},
    Finger{"BelowIt", CINE_PAGE_TRACE, 100, 160, CINE_PANEL_NOTHING}), CaseName{});

TEST_P(FingerOnPanel, HitsWhatIsThere)
{
    EXPECT_EQ(cine_video_panel_hit_test(view_of(GetParam().page), GetParam().x, GetParam().y), GetParam().hits);
}

struct Points {
    const char *name;
    uint32_t page, list;
};

class EachPoint : public PanelLines, public WithParamInterface<Points> {
protected:
    // What the drawn buttons mean, from the left in the head, and then line by line
    static std::vector<uint32_t> meaning_of_buttons(PanelView view)
    {
        std::vector<uint32_t> meaning;
        if (view.list || view.page != CINE_PAGE_FIRST)
            meaning.push_back(CINE_PANEL_BACK);
        meaning.push_back(CINE_PANEL_NOTHING);  // the title
        if (cine_video_panel_count(view) > LINES)
            meaning.insert(meaning.end(), {CINE_PANEL_UP, CINE_PANEL_DOWN});
        meaning.push_back(CINE_PANEL_CLOSE);
        for (uint32_t line = 0; line < LINES; line++)
            meaning.push_back(CINE_PANEL_LINE + line);
        return meaning;
    }
    static uint32_t other_hits(PanelView view, const Item &on, uint32_t meaning)
    {
        const uint32_t left = on.x - CINE_PANEL_LEFT, top = on.y - CINE_PANEL_TOP;
        uint32_t other = 0;
        for (uint32_t x = left; x < left + on.w; x++)
            for (uint32_t y = top; y < top + on.h; y++)
                other += cine_video_panel_hit_test(view, x, y) != meaning;
        return other;
    }
    // The points on a button that hit something else. The narrow gaps belong to the button beside them.
    static uint32_t wrong_points(PanelView view)
    {
        const std::vector<uint32_t> meaning = meaning_of_buttons(view);
        uint32_t wrong = 0, button = 0;
        for (const Item &item : draw(view))
            if (item.kind == LIVE_ITEM_BUTTON)
                wrong += other_hits(view, item, meaning[button++]);
        return wrong;
    }
    static uint32_t points_hit_outside(PanelView view)
    {
        uint32_t hit = 0;
        for (uint32_t x = 0; x < CINE_PANEL_WIDTH + 20; x++)
            for (uint32_t y = 0; y < 7 * PITCH; y++)
                if (x >= CINE_PANEL_WIDTH || y >= cine_video_panel_height(view))
                    hit += cine_video_panel_hit_test(view, x, y) != CINE_PANEL_NOTHING;
        return hit;
    }
};

INSTANTIATE_TEST_SUITE_P(Of, EachPoint, Values(
    Points{"FirstPage", CINE_PAGE_FIRST, 0}, Points{"ShortPage", CINE_PAGE_TRACE, 0},
    Points{"LongList", CINE_PAGE_FIRST, 3}, Points{"ShortList", CINE_PAGE_WAVEFORM, 1}), CaseName{});

TEST_P(EachPoint, BelongsToTheButtonThatIsDrawnThere)
{
    EXPECT_EQ(wrong_points(view_of(GetParam().page, GetParam().list)), 0u);
}

TEST_P(EachPoint, OutsideIsNothing)
{
    EXPECT_EQ(points_hit_outside(view_of(GetParam().page, GetParam().list)), 0u);
}
