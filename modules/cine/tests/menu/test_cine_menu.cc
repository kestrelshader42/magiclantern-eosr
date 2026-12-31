// The Canon-style menu as a whole: its entry, opening and closing pages, the two tabs, the colors, and what happens
// when Canon refuses a page or takes one away without a word. The rows and their values: test_cine_menu_values.cc.
// How to run it: README.md
// FROM: cine_menu.c cine_menu_form.c cine_menu_rows.c cine_menu_settings.c cine_menu_digits.c cine_menu_number.c
// FROM: cine_menu_number_form.c cine_dialog.c cine_dialog_table.c cine_dialog_items.c cine_markers_plan.c
// FROM: cine_waveform_plan.c fake_canon_dialog.c fake_canon_menu.c
#include "canon_menu_test.h"
#include "case_name.h"

using testing::Values;
using testing::ValuesIn;
using testing::WithParamInterface;

constexpr uint32_t ORANGE = 0xAE, CANON_RED = 1;  // groups of Canon's colors
constexpr uint32_t OTHER_TABLE = 0x90000;         // neither Canon's table of dialogs nor ours
constexpr uint32_t SECOND = 50;                   // ticks

static uint32_t &table_word() { return *canon_ram(CANON_DIALOG_TABLE); }

// ---- the entry "Battery info." in Canon's Setup menu ----

class MenuEntry : public CanonMenuTest {
protected:
    // Whose it is: the name that Canon gets for it from us.
    static std::string entry()
    {
        uint32_t record[5];
        const char *name = cine_video_menu_text(CANON_TEXT_ID_BATTERY_INFO);
        const bool starts_ours = cine_video_menu_record(CANON_MENU_ENTRY_BATTERY_INFO, record);
        if (!name && !starts_ours)
            return "Canon's";
        return name && starts_ours ? name : "half ours";
    }
};

TEST_F(MenuEntry, IsCanonsBeforeTheFirstTick)
{
    EXPECT_EQ(entry(), "Canon's");
}

TEST_F(MenuEntry, IsOursAfterTheFirstTick)
{
    pass(1);

    EXPECT_EQ(entry(), "Assistance Functions");
    EXPECT_TRUE(cine_live_table_is_active());
}

TEST_F(MenuEntry, OtherEntriesStayCanons)
{
    uint32_t record[5];

    pass(1);

    EXPECT_EQ(cine_video_menu_text(CANON_TEXT_ID_BATTERY_INFO + 1), nullptr);
    EXPECT_FALSE(cine_video_menu_record(CANON_MENU_ENTRY_BATTERY_INFO + 1, record));
}

TEST_F(MenuEntry, IsGivenBackByTheRowOfThePageCine)
{
    pass(1);

    others[CINE_OTHER_ENTRY] = 0;

    EXPECT_EQ(entry(), "Canon's");
}

TEST_F(MenuEntry, IsOursAgainByTheRowOfThePageCine)
{
    pass(1);
    others[CINE_OTHER_ENTRY] = 0;
    pass(1);
    EXPECT_EQ(entry(), "Canon's");

    others[CINE_OTHER_ENTRY] = 1;
    pass(1);

    EXPECT_EQ(entry(), "Assistance Functions");
}

// The title of the page is the text of the entry.
TEST_F(MenuEntry, IsGivenBackOnlyAfterTheOpenPage)
{
    open_menu();
    others[CINE_OTHER_ENTRY] = 0;
    EXPECT_EQ(entry(), "Assistance Functions");

    canon_menu_closes();
    EXPECT_EQ(entry(), "Canon's");
}

TEST_F(MenuEntry, StaysCanonsInAnotherProgramOfCanons)
{
    canon.known = 0;

    pass(500);

    EXPECT_EQ(entry(), "Canon's");
    EXPECT_EQ(table_word(), CANON_DIALOGS);
}

TEST_F(MenuEntry, IsOursOnceTheProgramIsTheKnownOne)
{
    canon.known = 0;
    pass(500);

    canon.known = 1;
    pass(1);

    EXPECT_EQ(entry(), "Assistance Functions");
}

TEST_F(MenuEntry, StaysCanonsWithoutMemory)
{
    canon.room = {-1, 0};

    pass(500);

    EXPECT_EQ(entry(), "Canon's");
}

TEST_F(MenuEntry, IsOursWhenThereIsMemoryLater)
{
    canon.room = {3, 0};

    pass(4 * SECOND);

    EXPECT_EQ(entry(), "Assistance Functions");
}

struct OtherPage {
    const char *name;
    uint32_t dialog;
};

class CanonsPageOfAnotherForm : public MenuEntry, public WithParamInterface<OtherPage> {
protected:
    uint32_t right = 0;

    static uint32_t &first_word() { return *canon_form(GetParam().dialog); }

    void SetUp() override
    {
        MenuEntry::SetUp();
        right = first_word();
        first_word() = 2;
        pass(4 * SECOND);
    }
};

INSTANTIATE_TEST_SUITE_P(Is, CanonsPageOfAnotherForm, Values(
    OtherPage{"ThePageWithRows", CANON_DIALOG_MENU_PAGE}, OtherPage{"ThePageWithDigits", CANON_DIALOG_NUMBER_PAGE},
    OtherPage{"ThePageWithALineOfText", CANON_DIALOG_LINE_PAGE}, OtherPage{"TheHistogram", LIVE_DIALOG_MODEL}),
    CaseName{});

TEST_P(CanonsPageOfAnotherForm, LeavesTheEntryToCanon)
{
    EXPECT_EQ(entry(), "Canon's");
}

TEST_P(CanonsPageOfAnotherForm, IsLookedAtAgain)
{
    first_word() = right;

    pass(SECOND + 1);

    EXPECT_EQ(entry(), "Assistance Functions");
}

// It was taken with the first try, when the page was another one.
TEST_F(MenuEntry, MemoryIsTakenOnce)
{
    *canon_form(CANON_DIALOG_MENU_PAGE) = 2;
    pass(1);
    *canon_form(CANON_DIALOG_MENU_PAGE) = 1;
    canon.room = {-1, 0};

    pass(SECOND + 1);

    EXPECT_EQ(entry(), "Assistance Functions");
}

// ---- each page ----

struct Page {
    const char *name;
    Way way;
    uint32_t page;
    const char *title;       // "": the tabs stand there
};

static const Page pages[] = {
    {"First", {}, CINE_PAGE_FIRST, ""},
    {"Waveform", {"Waveform Settings"}, CINE_PAGE_WAVEFORM, "Waveform Settings"},
    {"Vectorscope", {"Vectorscope Settings"}, CINE_PAGE_VECTOR, "Vectorscope Settings"},
    {"Extended", {EXTENDED}, CINE_PAGE_EXTENDED, ""},
    {"Trace", {EXTENDED, "Trace and Lines"}, CINE_PAGE_TRACE, "Trace and Lines"},
    {"Touch", {EXTENDED, "Button and Touch"}, CINE_PAGE_TOUCH, "Button and Touch"},
    {"FalseColor", {EXTENDED, "False Color"}, CINE_PAGE_FALSE_COLOR, "False Color"},
    {"Markers", {EXTENDED, "Markers"}, CINE_PAGE_MARKERS, "Markers"},
    {"Center", {EXTENDED, "Markers", "Center Marker"}, CINE_PAGE_CENTER, "Center Marker"},
    {"Frames", {EXTENDED, "Markers", "Frames and Masks"}, CINE_PAGE_FRAMES, "Frames and Masks"},
    {"LongList", {EXTENDED, "Markers", "Frames and Masks", "Aspect Marker"}, CINE_PAGE_CHOICES, "Aspect Marker"},
    {"Users", {EXTENDED, "Markers", "User Markers"}, CINE_PAGE_USERS, "User Markers"},
    {"User1", {EXTENDED, "Markers", "User Markers", "User Marker 1"}, CINE_PAGE_USER, "User Marker 1"},
    {"User3", {EXTENDED, "Markers", "User Markers", "User Marker 3"}, CINE_PAGE_USER, "User Marker 3"},
    {"UserSize", {EXTENDED, "Markers", "User Markers", "User Marker 2", "Size"}, CINE_PAGE_USER_SIZE, "Marker Size"},
    {"UserPlace", {EXTENDED, "Markers", "User Markers", "User Marker 2", "Position"}, CINE_PAGE_USER_PLACE,
        "Marker Position"},
};

class MenuPage : public CanonMenuTest, public WithParamInterface<Page> {
protected:
    void SetUp() override
    {
        CanonMenuTest::SetUp();
        open_menu();
        open(GetParam().way);
    }
};

INSTANTIATE_TEST_SUITE_P(Of, MenuPage, ValuesIn(pages), CaseName{});

TEST_P(MenuPage, OpensWithItsTitleAndTheFocusOnTheFirstRow)
{
    EXPECT_EQ(page_now(), GetParam().page);
    EXPECT_STREQ(canon_title(), GetParam().title);
    EXPECT_TRUE(canon_top()->shown);
    EXPECT_TRUE(canon_top()->menu_field);
    EXPECT_EQ(canon_top()->focus, CINE_FIRST_ITEM);
}

// Canon calls the functions of a page also for no row at all, and for a row whose list it opens itself.
TEST_P(MenuPage, PressOnNoRowChangesNothing)
{
    const uint32_t open_pages = canon.pages;

    canon_top()->press(0, 0);
    canon_top()->press(CINE_FIRST_ITEM + cine_pages[GetParam().page].count, 0);

    EXPECT_EQ(canon.pages, open_pages);
    EXPECT_EQ(cine_settings_changes, 0u);
}

TEST_P(MenuPage, LateCallsForAPageThatIsGoneChangeNothing)
{
    const canon_page gone = *canon_top();
    canon_menu_closes();
    canon_menu_opens();

    gone.press(CINE_FIRST_ITEM, 0);
    EXPECT_EQ(gone.event(CINE_FIRST_ITEM, 0, 0), FOR_CANON);

    EXPECT_EQ(canon.pages, 0u);
    EXPECT_EQ(cine_settings_changes, 0u);
}

class PageWithLists : public MenuPage {};

// All but the page with the values of a long list
INSTANTIATE_TEST_SUITE_P(Of, PageWithLists, Values(pages[0], pages[1], pages[2], pages[3], pages[4], pages[5], pages[6],
    pages[7], pages[8], pages[9], pages[11], pages[12], pages[14], pages[15]), CaseName{});

// After any other answer the screen would stand still.
TEST_P(PageWithLists, LateWordAboutAListIsAnsweredAndChangesNothing)
{
    const canon_page gone = *canon_top();
    canon_menu_closes();
    canon_menu_opens();

    EXPECT_EQ(gone.opens(), 1u);
    EXPECT_EQ(gone.closes(1), 1u);
    EXPECT_EQ(gone.closes(0), 1u);

    EXPECT_EQ(cine_settings_changes, 0u);
}

class PageOverAnother : public MenuPage {};

INSTANTIATE_TEST_SUITE_P(Of, PageOverAnother, Values(pages[1], pages[2], pages[4], pages[5], pages[6], pages[7],
    pages[8], pages[9], pages[10], pages[11], pages[12], pages[13], pages[14], pages[15]), CaseName{});

TEST_P(PageOverAnother, LatePressAfterItWentLeavesTheOneBelow)
{
    const auto gone = canon_top()->press;
    canon_back();
    const uint32_t below = page_now(), focus = canon_top()->focus;

    gone(CINE_FIRST_ITEM, 0);

    EXPECT_EQ(page_now(), below);
    EXPECT_EQ(canon_top()->focus, focus);
    EXPECT_EQ(cine_settings_changes, 0u);
}

class OpenMenu : public CanonMenuTest {
protected:
    void SetUp() override
    {
        CanonMenuTest::SetUp();
        open_menu();
    }
};

// The first row of this page has a list. Canon opens it, and "pressed" is not for us.
TEST_F(OpenMenu, PressOnARowWithAListIsLeftToCanon)
{
    canon_top()->press(CINE_FIRST_ITEM, 0);

    EXPECT_EQ(canon.pages, 1u);
    EXPECT_EQ(cine_settings_changes, 0u);
}

TEST_F(OpenMenu, WordAboutAListOnARowWithoutOneChangesNothing)
{
    canon_top()->focus = row("Waveform Settings").number;

    EXPECT_EQ(canon_top()->closes(1), 1u);

    EXPECT_EQ(cine_settings_changes, 0u);
}

TEST_F(OpenMenu, KeyMenuGoesBackOnePage)
{
    open({"Waveform Settings"});

    canon_back();

    EXPECT_EQ(page_now(), CINE_PAGE_FIRST);
    EXPECT_EQ(canon.pages, 1u);
}

TEST_F(CanonMenuTest, QuickRowOpensTheFirstPageToo)
{
    pass(1);
    canon_menu_opens();

    cine_video_page_open();

    EXPECT_EQ(page_now(), CINE_PAGE_FIRST);
}

// ---- Canon does not make a page ----

// 0 and every odd number are errors.
class RefusedPage : public CanonMenuTest, public WithParamInterface<uint32_t> {
protected:
    static void canon_refuses_pages(int times) { canon.make = {times, GetParam()}; }
};

INSTANTIATE_TEST_SUITE_P(With, RefusedPage, Values(0u, 0x17u), testing::PrintToStringParamName());

TEST_P(RefusedPage, LeavesTheUserInCanonsMenu)
{
    pass(1);
    canon_menu_opens();
    canon_refuses_pages(-1);

    EXPECT_FALSE(canon_entry());

    EXPECT_EQ(canon.pages, 0u);
    EXPECT_EQ(colors(), CANON_RED);
    EXPECT_FALSE(cine_video_page_is_busy());
}

TEST_P(RefusedPage, OpensWithTheNextPress)
{
    pass(1);
    canon_menu_opens();
    canon_refuses_pages(1);
    canon_entry();

    EXPECT_TRUE(canon_entry());

    EXPECT_EQ(page_now(), CINE_PAGE_FIRST);
}

TEST_P(RefusedPage, OtherTabLeavesTheOldOneOpen)
{
    open_menu();
    canon_refuses_pages(1);

    canon_event(MAIN_DIAL_RIGHT, 0, 0);

    EXPECT_EQ(page_now(), CINE_PAGE_FIRST);
    EXPECT_EQ(canon.pages, 1u);
    EXPECT_EQ(colors(), ORANGE);
    EXPECT_FALSE(cine_menu_state.entering);
}

TEST_P(RefusedPage, OtherTabOpensWithTheNextStep)
{
    open_menu();
    canon_refuses_pages(1);
    canon_event(MAIN_DIAL_RIGHT, 0, 0);

    canon_event(MAIN_DIAL_RIGHT, 0, 0);

    EXPECT_EQ(page_now(), CINE_PAGE_EXTENDED);
}

TEST_P(RefusedPage, BothTabsLeaveTheUserInCanonsMenu)
{
    open_menu();
    canon_refuses_pages(2);

    canon_event(MAIN_DIAL_RIGHT, 0, 0);

    EXPECT_EQ(canon.pages, 0u);
    EXPECT_EQ(colors(), CANON_RED);
    EXPECT_FALSE(cine_video_page_is_busy());
    EXPECT_FALSE(cine_menu_state.entering);
}

TEST_P(RefusedPage, EntryOpensAfterBothTabsWereRefused)
{
    open_menu();
    canon_refuses_pages(2);
    canon_event(MAIN_DIAL_RIGHT, 0, 0);

    EXPECT_TRUE(canon_entry());

    EXPECT_EQ(page_now(), CINE_PAGE_FIRST);
}

struct RowThatOpens {
    const char *name;
    Way way;
    const char *row;
    uint32_t stays, opens;
    uint32_t answer;    // of Canon's to the first try: 0 and every odd number are errors
};

class RefusedPageOfARow : public CanonMenuTest, public WithParamInterface<RowThatOpens> {
protected:
    void SetUp() override
    {
        CanonMenuTest::SetUp();
        settings[CINE_SET_WAVEFORM_TYPE] = CINE_TYPE_ONE_LINE;
        open_menu();
        open(GetParam().way);
        canon.make = {1, GetParam().answer};
    }
};

INSTANTIATE_TEST_SUITE_P(With, RefusedPageOfARow, Values(
    RowThatOpens{"Rows", {}, "Waveform Settings", CINE_PAGE_FIRST, CINE_PAGE_WAVEFORM, 0},
    RowThatOpens{"RowsAndAnError", {}, "Waveform Settings", CINE_PAGE_FIRST, CINE_PAGE_WAVEFORM, 0x17},
    RowThatOpens{"ANumber", {"Waveform Settings"}, "Select Line", CINE_PAGE_WAVEFORM, CINE_PAGE_NUMBER, 0},
    RowThatOpens{"ANumberAndAnError", {"Waveform Settings"}, "Select Line", CINE_PAGE_WAVEFORM, CINE_PAGE_NUMBER,
        0x17},
    RowThatOpens{"ALongList", {EXTENDED, "Markers", "Frames and Masks"}, "Aspect Marker", CINE_PAGE_FRAMES,
        CINE_PAGE_CHOICES, 0},
    RowThatOpens{"ALongListAndAnError", {EXTENDED, "Markers", "Frames and Masks"}, "Aspect Marker",
        CINE_PAGE_FRAMES, CINE_PAGE_CHOICES, 0x17},
    RowThatOpens{"AUserMarker", {EXTENDED, "Markers", "User Markers"}, "User Marker 2", CINE_PAGE_USERS,
        CINE_PAGE_USER, 0}), CaseName{});

TEST_P(RefusedPageOfARow, LeavesThePageWithTheRow)
{
    press(GetParam().row);

    EXPECT_EQ(page_now(), GetParam().stays);
}

TEST_P(RefusedPageOfARow, OpensWithTheNextPress)
{
    press(GetParam().row);

    press(GetParam().row);

    EXPECT_EQ(page_now(), GetParam().opens);
}

// ---- the table in which Canon finds the pages ----

// With a number that is not in its table Canon makes an empty page and says nothing.
TEST_F(OpenMenu, NoPageOpensWhileCanonHasItsOwnTable)
{
    table_word() = CANON_DIALOGS;

    press("Waveform Settings");

    EXPECT_EQ(page_now(), CINE_PAGE_FIRST);
}

TEST_F(OpenMenu, OurTableIsBackAtTheNextTickWhileAPageIsOpen)
{
    table_word() = CANON_DIALOGS;

    pass(1);

    EXPECT_TRUE(cine_live_table_is_active());
}

TEST_F(MenuEntry, IsCanonsWhileThereIsAnotherTable)
{
    open_menu();
    table_word() = OTHER_TABLE;
    pass(100);

    canon_back();

    EXPECT_EQ(table_word(), OTHER_TABLE);
    EXPECT_EQ(entry(), "Canon's");
}

TEST_F(MenuEntry, IsOursAgainAfterAnotherTable)
{
    pass(1);
    table_word() = OTHER_TABLE;
    pass(100);

    table_word() = CANON_DIALOGS;
    pass(SECOND + 1);

    EXPECT_EQ(entry(), "Assistance Functions");
}

// ---- the two tabs ----

constexpr uint32_t FIRST_TAB = CINE_TAB_ITEM, SECOND_TAB = CINE_TAB_ITEM + 1;
constexpr uint32_t FINGER = 1;                      // "b" of an event that comes from a finger
constexpr uint32_t WHITE = 0x40000118, GRAY = 0x40000119, BLACK = 0x4000019A, DARK_ORANGE = 0x400000A9;

class MenuTabs : public OpenMenu {
protected:
    static uint32_t ground(uint32_t tab) { return canon_number(canon_top()->dialog, tab, 0x090C1D00); }
    static uint32_t letters(uint32_t tab) { return canon_number(canon_top()->dialog, tab, 0x090C1F00); }
};

TEST_F(MenuTabs, HaveTheNamesOfBothPages)
{
    EXPECT_STREQ(canon_name(canon_item(FIRST_TAB)), "Assistance Functions");
    EXPECT_STREQ(canon_name(canon_item(SECOND_TAB)), "Extended Settings");
}

TEST_F(MenuTabs, OpenOneIsWhiteOnOrange)
{
    EXPECT_EQ(ground(FIRST_TAB), DARK_ORANGE);
    EXPECT_EQ(letters(FIRST_TAB), WHITE);
    EXPECT_EQ(ground(SECOND_TAB), BLACK);
    EXPECT_EQ(letters(SECOND_TAB), GRAY);
}

TEST_F(MenuTabs, ChangeTheirColorsWithThePage)
{
    canon_event(MAIN_DIAL_RIGHT, 0, 0);

    EXPECT_EQ(ground(FIRST_TAB), BLACK);
    EXPECT_EQ(ground(SECOND_TAB), DARK_ORANGE);
}

// 0 in this property: the focus never comes here.
TEST_F(MenuTabs, AreForFingersAndNotForTheFocus)
{
    EXPECT_EQ(canon_top()->dialog->touch_kinds, 1u);
    EXPECT_EQ(canon_top()->dialog->touch_fields, 2u);
    EXPECT_EQ(canon_number(canon_top()->dialog, FIRST_TAB, 0x030C0200), 0u);
}

struct Step {
    const char *name;
    Way from;
    uint32_t event, answer, page;
};

class DialOnTabs : public MenuTabs, public WithParamInterface<Step> {};

INSTANTIATE_TEST_SUITE_P(Is, DialOnTabs, Values(
    Step{"MainDialRight", {}, MAIN_DIAL_RIGHT, USED, CINE_PAGE_EXTENDED},
    Step{"MainDialLeft", {EXTENDED}, MAIN_DIAL_LEFT, USED, CINE_PAGE_FIRST},
    Step{"TopDialRight", {}, TOP_DIAL_RIGHT, USED, CINE_PAGE_EXTENDED},
    Step{"TopDialLeft", {EXTENDED}, TOP_DIAL_LEFT, USED, CINE_PAGE_FIRST},
    Step{"LeftOfTheFirst", {}, MAIN_DIAL_LEFT, USED, CINE_PAGE_FIRST},
    Step{"RightOfTheLast", {EXTENDED}, MAIN_DIAL_RIGHT, USED, CINE_PAGE_EXTENDED},
    Step{"RearDialForTheRows", {}, REAR_DIAL_RIGHT, FOR_CANON, CINE_PAGE_FIRST},
    Step{"AnotherEvent", {}, 0x830, FOR_CANON, CINE_PAGE_FIRST},
    Step{"PageWithoutTabs", {"Waveform Settings"}, MAIN_DIAL_RIGHT, FOR_CANON, CINE_PAGE_WAVEFORM}), CaseName{});

TEST_P(DialOnTabs, GoesToTheTabAtItsSide)
{
    open(GetParam().from);

    EXPECT_EQ(canon_event(GetParam().event, 0, 0), GetParam().answer);

    EXPECT_EQ(page_now(), GetParam().page);
}

// The focus stays where it is.
TEST_F(MenuTabs, StepBeyondTheEndDrawsNothing)
{
    const uint32_t screens = canon.screens;

    canon_event(MAIN_DIAL_LEFT, 0, 0);

    EXPECT_EQ(canon.screens, screens);
}

TEST_F(MenuTabs, TapOpensTheTab)
{
    canon.finger = 1;

    EXPECT_EQ(canon_event(SECOND_TAB, 1, FINGER), USED);
    EXPECT_EQ(page_now(), CINE_PAGE_EXTENDED);

    EXPECT_EQ(canon_event(FIRST_TAB, 1, FINGER), USED);
    EXPECT_EQ(page_now(), CINE_PAGE_FIRST);
}

struct NoTap {
    const char *name;
    Way page;
    uint32_t touch_in_camera, canon_says, by, answer;
};

class NoTapOnTab : public CanonMenuTest, public WithParamInterface<NoTap> {};

INSTANTIATE_TEST_SUITE_P(With, NoTapOnTab, Values(
    NoTap{"FingerThatIsStillDown", {}, 1, 0, FINGER, USED}, NoTap{"NoFinger", {}, 1, 1, 0, USED},
    NoTap{"TouchOffInTheCamera", {}, 0, 1, FINGER, USED},
    NoTap{"PageWithoutTabs", {"Waveform Settings"}, 1, 1, FINGER, FOR_CANON}), CaseName{});

TEST_P(NoTapOnTab, LeavesThePage)
{
    canon.touch = GetParam().touch_in_camera;
    open_menu();
    open(GetParam().page);
    const uint32_t before = page_now();
    canon.finger = GetParam().canon_says;

    EXPECT_EQ(canon_event(SECOND_TAB, 1, GetParam().by), GetParam().answer);

    EXPECT_EQ(page_now(), before);
}

// Tabs change by taking their page away, and Canon allows that for the uppermost one only.
TEST_F(MenuTabs, StandStillUnderAnotherPage)
{
    const cine_menu_event below = canon_top()->event;
    open({"Waveform Settings"});

    EXPECT_EQ(below(MAIN_DIAL_RIGHT, 0, 0), FOR_CANON);

    EXPECT_EQ(canon.pages, 2u);
}

// The number of a dialog stands somewhere else than we think. So nobody can say whether a page is still ours.
class UnsurePages : public CanonMenuTest {
protected:
    void SetUp() override
    {
        CanonMenuTest::SetUp();
        canon.other_layout = 1;
        open_menu();
    }
};

TEST_F(UnsurePages, OpenAsUsual)
{
    open({"Waveform Settings"});

    EXPECT_EQ(page_now(), CINE_PAGE_WAVEFORM);
}

TEST_F(UnsurePages, AreNeverTakenAwayForAnotherTab)
{
    canon_event(MAIN_DIAL_RIGHT, 0, 0);

    EXPECT_EQ(page_now(), CINE_PAGE_FIRST);
}

// ---- pages that Canon takes away without a word ----

class LostPages : public OpenMenu {
protected:
    void TearDown() override
    {
        canon_menu_closes();
        pass(SECOND);
        cine_video_menu_text(1);
        OpenMenu::TearDown();
    }
};

TEST_F(LostPages, PageStaysOpenAsLongAsThereIsNoLivePicture)
{
    pass(500);

    EXPECT_TRUE(cine_video_page_is_open());
}

TEST_F(LostPages, CountAsClosedAfterOneSecondOfLivePicture)
{
    canon_pages_lost();

    pass(SECOND - 1);
    EXPECT_TRUE(cine_video_page_is_open());

    pass(1);
    EXPECT_FALSE(cine_video_page_is_open());
}

TEST_F(LostPages, LivePictureThatComesOnlyForMomentsIsNoLoss)
{
    uint32_t &screen = *canon_ram(CINE_GUI_MODE);
    screen = 0;
    pass(SECOND - 1);
    screen = CANON_GUI_MODE_IS_MENU;
    pass(1);

    screen = 0;
    pass(SECOND - 1);

    EXPECT_TRUE(cine_video_page_is_open());
}

// Only Canon's task may write them.
TEST_F(LostPages, ColorsAreCanonsWhenItsMenuAsksForItsNextText)
{
    canon_pages_lost();
    pass(SECOND);
    canon_menu_opens();
    colors() = ORANGE;

    cine_video_menu_text(1);

    EXPECT_EQ(colors(), CANON_RED);
}

TEST_F(LostPages, EntryOpensTheFirstPageAgain)
{
    open({"Waveform Settings"});
    canon_pages_lost();
    pass(SECOND);
    canon_menu_opens();

    EXPECT_TRUE(canon_entry());

    EXPECT_EQ(page_now(), CINE_PAGE_FIRST);
    EXPECT_TRUE(cine_video_page_is_open());
}

// Canon gives the number of a page that is gone to the next one.
TEST_F(LostPages, PageOfCanonsWithTheSameNumberIsNotOurs)
{
    canon_pages_lost();
    canon_menu_opens();

    const uint32_t canons = canon_other_page(100);

    ASSERT_EQ(canons, cine_menu_state.page[CINE_PAGE_FIRST]);
    EXPECT_EQ(cine_video_page_dialog(CINE_PAGE_FIRST), 0u);
}

TEST_F(LostPages, PageOfCanonsWithTheSameNumberIsNotTakenAway)
{
    canon_pages_lost();
    canon_menu_opens();
    canon_other_page(100);

    EXPECT_TRUE(canon_entry());

    ASSERT_EQ(canon.pages, 2u);
    EXPECT_EQ(canon.page[0].dialog->number, 100u);
    EXPECT_EQ(page_now(), CINE_PAGE_FIRST);
}

TEST_F(OpenMenu, EntryTakesOldPagesAwayFirst)
{
    open({"Waveform Settings"});

    EXPECT_TRUE(canon_entry());

    EXPECT_EQ(canon.pages, 1u);
    EXPECT_EQ(page_now(), CINE_PAGE_FIRST);
}

TEST_F(LostPages, ListThatWasOpenChangesNothingAfterwards)
{
    press("WFM: LCD");
    const canon_page lost = *canon_top();
    canon_pages_lost();
    canon_menu_opens();

    EXPECT_EQ(lost.closes(1), 1u);

    EXPECT_EQ(cine_settings_changes, 0u);
    EXPECT_EQ(canon.pages, 0u);
}

// ---- the colors of the menu ----

TEST_F(OpenMenu, ColorIsOrange)
{
    EXPECT_EQ(colors(), ORANGE);
}

TEST_F(OpenMenu, ColorStaysOrangeAfterAPageOverAnother)
{
    press("Waveform Settings");

    canon_back();

    EXPECT_EQ(colors(), ORANGE);
}

TEST_F(OpenMenu, ColorIsCanonsAgainAfterTheLastPage)
{
    canon_back();

    EXPECT_EQ(colors(), CANON_RED);
}

TEST_F(OpenMenu, ColorIsOursAgainWhenCanonHasWrittenItsOwn)
{
    colors() = 0x55;

    press("Waveform Settings");

    EXPECT_EQ(colors(), ORANGE);
}

struct MenuColor {
    const char *name;
    uint32_t value, group, open_tab;
};

class ChosenMenuColor : public MenuTabs, public WithParamInterface<MenuColor> {
protected:
    void SetUp() override
    {
        MenuTabs::SetUp();
        open({EXTENDED});
        choose("Menu Color", GetParam().value);
    }
};

INSTANTIATE_TEST_SUITE_P(Is, ChosenMenuColor, Values(
    MenuColor{"CineOrange", 0, 0xAE, 0x400000A9}, MenuColor{"Red", 1, 0x01, 0x40000061},
    MenuColor{"Magenta", 2, 0x23, 0x400000F9}, MenuColor{"Blue", 3, 0x4C, 0x40000079},
    MenuColor{"Purple", 4, 0x56, 0x400001D2}, MenuColor{"Yellow", 5, 0x71, 0x40000091},
    MenuColor{"Green", 6, 0x86, 0x400000C1}), CaseName{});

TEST_P(ChosenMenuColor, WaitsForTheNextTab)
{
    EXPECT_EQ(colors(), ORANGE);
}

TEST_P(ChosenMenuColor, IsThereWithTheNextTab)
{
    canon_event(MAIN_DIAL_LEFT, 0, 0);

    EXPECT_EQ(colors(), GetParam().group);
    EXPECT_EQ(ground(FIRST_TAB), GetParam().open_tab);
}
