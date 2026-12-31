// The descriptions of the pages with rows, made in the camera from a page of Canon's: where rows, values, lists and
// tabs stand, and that none is made when Canon's page is not the one that we know.
// How to run it: README.md
// FROM: cine_menu_form.c cine_menu_rows.c cine_dialog_table.c cine_dialog_items.c fake_canon_dialog.c
#include "canon_test.h"
#include "case_name.h"

extern "C" {
#include "cine_menu.h"
}

using testing::Values;
using testing::WithParamInterface;

// Properties of a row in the description
enum : uint32_t { PLAIN_VALUE_PLACE = 0x0F, VALUE_PLACE = 0x1F, LIST_PLACE = 0x23, LIST_SIZE = 0x24 };
constexpr uint32_t HEAD = 19, LIST_ROW = 39, PLAIN_ROW = 17;    // words
constexpr uint32_t PLENTY = 1000;

static uint32_t description[PLENTY];

class MenuForm : public CanonTest {
protected:
    static uint32_t make(uint32_t page, uint32_t room = PLENTY) { return cine_video_page_form_make(page, description,
        room); }

    // Canon looks the page up in the table and reads it.
    static const canon_dialog &as_canon_reads_it(uint32_t page)
    {
        EXPECT_NE(make(page), 0u);
        EXPECT_TRUE(cine_live_table_install());
        cine_live_table_entry_write(LIVE_MENU_PAGE, description);
        return *canon_dialog_from_table(cine_live_table_number(LIVE_MENU_PAGE));
    }
    static uint32_t property(const CanonItem &item, uint32_t number) { return canon_form_value(&item, number, ~0u); }
};

// ---- where everything stands, in 720 x 480 steps ----

struct Rows {
    const char *name;
    uint32_t page, count;
    int height;
};

class MenuFormRows : public MenuForm, public WithParamInterface<Rows> {};

// Fewer rows are higher. The lists of colors on the pages of the markers need the room of eight rows.
INSTANTIATE_TEST_SUITE_P(Of, MenuFormRows, Values(
    Rows{"First", CINE_PAGE_FIRST, 8, 44}, Rows{"Waveform", CINE_PAGE_WAVEFORM, 8, 38},
    Rows{"Vectorscope", CINE_PAGE_VECTOR, 5, 52}, Rows{"Extended", CINE_PAGE_EXTENDED, 9, 44},
    Rows{"Trace", CINE_PAGE_TRACE, 3, 52}, Rows{"Touch", CINE_PAGE_TOUCH, 6, 44},
    Rows{"Markers", CINE_PAGE_MARKERS, 7, 38}, Rows{"Center", CINE_PAGE_CENTER, 2, 38},
    Rows{"LongList", CINE_PAGE_CHOICES, 7, 38}), CaseName{});

// The two tabs count as items too.
TEST_P(MenuFormRows, FollowEachOtherFromTheTop)
{
    const canon_dialog &page = as_canon_reads_it(GetParam().page);

    EXPECT_EQ(page.items, GetParam().count);
    EXPECT_EQ(page.item[0].number, CINE_FIRST_ITEM);
    EXPECT_EQ(page.item[0].x, 0);
    EXPECT_EQ(page.item[0].y, 92);
    EXPECT_EQ(page.item[0].w, 720);
    EXPECT_EQ(page.item[0].h, GetParam().height);
    EXPECT_EQ(page.item[1].number, CINE_FIRST_ITEM + 1);
    EXPECT_EQ(page.item[1].y, 92 + GetParam().height);
}

struct Columns {
    const char *name;
    uint32_t page;
    uint32_t value, list, list_width;
};

class MenuFormColumns : public MenuForm, public WithParamInterface<Columns> {};

// The first row of each of these pages has a list. Long names or long values move the columns.
INSTANTIATE_TEST_SUITE_P(Of, MenuFormColumns, Values(
    Columns{"First", CINE_PAGE_FIRST, 350, 322, 364}, Columns{"Waveform", CINE_PAGE_WAVEFORM, 414, 390, 296},
    Columns{"Extended", CINE_PAGE_EXTENDED, 326, 298, 388}, Columns{"Touch", CINE_PAGE_TOUCH, 326, 298, 388},
    Columns{"Markers", CINE_PAGE_MARKERS, 414, 390, 296}, Columns{"User", CINE_PAGE_USER, 326, 298, 388},
    Columns{"UserSize", CINE_PAGE_USER_SIZE, 326, 298, 388}, Columns{"UserPlace", CINE_PAGE_USER_PLACE, 326, 298, 388}),
    CaseName{});

TEST_P(MenuFormColumns, HoldTheValueAndTheOpenList)
{
    const CanonItem &row = as_canon_reads_it(GetParam().page).item[0];

    EXPECT_EQ(property(row, VALUE_PLACE), GetParam().value);
    EXPECT_EQ(property(row, LIST_PLACE), GetParam().list);
    EXPECT_EQ(property(row, LIST_SIZE), GetParam().list_width);
}

TEST_F(MenuForm, RowWithoutAListHasItsValueInTheSameColumn)
{
    const CanonItem &row = as_canon_reads_it(CINE_PAGE_FIRST).item[4];

    EXPECT_EQ(property(row, PLAIN_VALUE_PLACE), 350u);
}

TEST_F(MenuForm, FramesPageHasRoomForItsLongNames)
{
    const CanonItem &row = as_canon_reads_it(CINE_PAGE_FRAMES).item[5];

    EXPECT_EQ(property(row, VALUE_PLACE), 424u);
    EXPECT_EQ(property(row, LIST_PLACE), 420u);
    EXPECT_EQ(property(row, LIST_SIZE), 266u);
}

TEST_F(MenuForm, TabsStandSideBySideInTheTitleLine)
{
    const canon_dialog &page = as_canon_reads_it(CINE_PAGE_FIRST);
    const CanonItem &first = page.item[6], &second = page.item[7];

    EXPECT_EQ(first.number, CINE_TAB_ITEM);
    EXPECT_EQ(first.x, 26);
    EXPECT_EQ(first.y, 24);
    EXPECT_EQ(first.w, 354);
    EXPECT_EQ(first.h, 46);
    EXPECT_EQ(second.number, CINE_TAB_ITEM + 1);
    EXPECT_EQ(second.x, 384);
    EXPECT_EQ(second.w, 310);
}

// ---- the room for the description ----

struct Room {
    const char *name;
    uint32_t page, words;
};

class MenuFormRoom : public MenuForm, public WithParamInterface<Room> {};

INSTANTIATE_TEST_SUITE_P(Of, MenuFormRoom, Values(
    Room{"PageWithLists", CINE_PAGE_TRACE, HEAD + 3 * LIST_ROW},
    Room{"PageWithoutLists", CINE_PAGE_USERS, HEAD + 3 * PLAIN_ROW},
    Room{"PageWithTabs", CINE_PAGE_FIRST, HEAD + 4 * LIST_ROW + 2 * PLAIN_ROW + 2 * PLAIN_ROW}), CaseName{});

TEST_P(MenuFormRoom, IsFilledToTheLastWord)
{
    EXPECT_EQ(make(GetParam().page, GetParam().words), GetParam().words);
}

TEST_P(MenuFormRoom, OneWordTooSmallGivesNone)
{
    EXPECT_EQ(make(GetParam().page, GetParam().words - 1), 0u);
}

TEST_F(MenuForm, RoomForLessThanARowGivesNone)
{
    EXPECT_EQ(make(CINE_PAGE_FIRST, HEAD - 1), 0u);
    EXPECT_EQ(make(CINE_PAGE_FIRST, HEAD + LIST_ROW - 1), 0u);
}

// ---- Canon's page is another one ----

struct WrongWord {
    const char *name;
    uint32_t word, value;            // of Canon's page
};

class OtherMenuPage : public MenuForm, public WithParamInterface<WrongWord> {};

// The head of a property: its number, and how many bytes it has.
constexpr uint32_t property_head(uint32_t number, uint32_t bytes) { return number << 8 | bytes << 24; }
// Canon's first row with a list, and its first one without
constexpr uint32_t LIST = HEAD, PLAIN = HEAD + 2 * LIST_ROW;

INSTANTIATE_TEST_SUITE_P(Head, OtherMenuPage, Values(
    WrongWord{"NoWindow", 0, 2}, WrongWord{"FiveRows", 1, 1 | 5 << 16}, WrongWord{"TooManyProperties", 2, 1 << 16},
    WrongWord{"AnotherWindow", 7, 51}), CaseName{});
INSTANTIATE_TEST_SUITE_P(RowWithAList, OtherMenuPage, Values(
    WrongWord{"AnotherKind", LIST, 8 | 16 << 16}, WrongWord{"OnePropertyMore", LIST, 7 | 17 << 16},
    WrongWord{"OnePropertyLess", LIST, 7 | 15 << 16}, WrongWord{"AnotherNumber", LIST + 1, 3},
    WrongWord{"AnotherPlace", LIST + 2, 93 << 16}, WrongWord{"AnotherSize", LIST + 3, 719 | 52 << 16},
    WrongWord{"NoPlaceOfTheValue", LIST + 4, property_head(0x1E, 8)},
    WrongWord{"PlaceOfTheListTwice", LIST + 4, property_head(0x23, 8)},
    WrongWord{"LengthThatIsNoWord", LIST + 4, property_head(0x1F, 7)},
    WrongWord{"PropertyBeyondTheRow", LIST + 4, property_head(0x1F, 0xF8)},
    WrongWord{"NoPlaceOfTheList", LIST + 7, property_head(0x22, 8)},
    WrongWord{"NoSizeOfTheList", LIST + 10, property_head(0x25, 8)},
    WrongWord{"NoSpaceAtTheRight", LIST + 13, property_head(0x27, 4)},
    WrongWord{"SpaceAtTheRightOfAnotherLength", LIST + 13, property_head(0x26, 8)}), CaseName{});
INSTANTIATE_TEST_SUITE_P(RowWithoutAList, OtherMenuPage, Values(
    WrongWord{"OtherProperties", PLAIN, 7 | 6 << 16}, WrongWord{"AnotherNumber", PLAIN + 1, 5},
    WrongWord{"NoPlaceOfTheValue", PLAIN + 4, property_head(0x0E, 8)},
    WrongWord{"PlaceOfTheValueOfAnotherLength", PLAIN + 4, property_head(0x0F, 12)}), CaseName{});

TEST_P(OtherMenuPage, GivesNoDescription)
{
    canon_form(CANON_DIALOG_MENU_PAGE)[GetParam().word] = GetParam().value;

    EXPECT_EQ(make(CINE_PAGE_FIRST), 0u);
}

class MenuPageElsewhere : public MenuForm, public WithParamInterface<WrongWord> {};

INSTANTIATE_TEST_SUITE_P(At, MenuPageElsewhere, Values(
    WrongWord{"AnAddressBetweenTwoWords", 0, 2}, WrongWord{"AnAddressBehindTheRom", 0, 0x20000000}), CaseName{});

TEST_P(MenuPageElsewhere, GivesNoDescription)
{
    *canon_rom(CANON_DIALOGS + 4 * CANON_DIALOG_MENU_PAGE) = GetParam().value;

    EXPECT_EQ(make(CINE_PAGE_FIRST), 0u);
}

TEST_F(MenuForm, OtherRowWithoutAListGivesNoTabs)
{
    canon_form(CANON_DIALOG_MENU_PAGE)[PLAIN + 1] = 5;

    EXPECT_EQ(make(CINE_PAGE_EXTENDED), 0u);
}
