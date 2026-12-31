// The description of the page on which a number is typed, made in the camera from two pages of Canon's: the fourth
// digit that Canon's page does not have, the line of text, and that none is made when Canon's pages are other ones.
// How to run it: README.md
// FROM: cine_menu_number_form.c cine_dialog_table.c cine_dialog_items.c fake_canon_dialog.c
#include <algorithm>
#include <vector>
#include "canon_test.h"
#include "case_name.h"

extern "C" {
#include "cine_menu.h"
#include "cine_menu_number.h"
}

using testing::IsEmpty;
using testing::Values;
using testing::WithParamInterface;

constexpr uint32_t FORM_WORDS = NUMBER_FORM_BYTES / 4;
constexpr uint32_t HEAD = 19;               // words in front of the first item
constexpr uint32_t CANONS_ITEMS = 17;       // on the page with digits
constexpr uint32_t LINE = HEAD + 6 * 6;     // the line of text, behind six other items

static uint32_t description[FORM_WORDS];
static uint32_t *digits() { return canon_form(CANON_DIALOG_NUMBER_PAGE); }
static uint32_t *line_page() { return canon_form(CANON_DIALOG_LINE_PAGE); }

class NumberForm : public CanonTest {
protected:
    static uint32_t make(uint32_t room = FORM_WORDS) { return cine_video_number_form_make(description, room); }

    static const canon_dialog &as_canon_reads_it()
    {
        EXPECT_EQ(make(), FORM_WORDS);
        EXPECT_TRUE(cine_live_table_install());
        cine_live_table_entry_write(LIVE_MENU_PAGE, description);
        return *canon_dialog_from_table(cine_live_table_number(LIVE_MENU_PAGE));
    }
};

TEST_F(NumberForm, FillsItsRoomToTheLastWord)
{
    EXPECT_EQ(make(FORM_WORDS), FORM_WORDS);
}

TEST_F(NumberForm, RoomThatIsOneWordTooSmallGivesNone)
{
    EXPECT_EQ(make(FORM_WORDS - 1), 0u);
}

TEST_F(NumberForm, HasFiveItemsMoreThanCanonsPage)
{
    EXPECT_EQ(as_canon_reads_it().items, CANONS_ITEMS + 5);
}

struct Place {
    const char *name;
    uint32_t item;
    int x, w;
};

class NumberFormItem : public NumberForm, public WithParamInterface<Place> {
protected:
    static const CanonItem *item(uint32_t number)
    {
        const canon_dialog &page = as_canon_reads_it();
        for (const CanonItem &one : page.item)
            if (one.number == number)
                return &one;
        return nullptr;
    }
};

INSTANTIATE_TEST_SUITE_P(Digit, NumberFormItem, Values(
    Place{"One", NUMBER_DIGIT, 224, 62}, Place{"Two", NUMBER_DIGIT + 1, 298, 62},
    Place{"Three", NUMBER_DIGIT + 2, 372, 62}, Place{"Four", NUMBER_DIGIT_4, 446, 62}), CaseName{});
INSTANTIATE_TEST_SUITE_P(Frame, NumberFormItem, Values(
    Place{"One", NUMBER_FRAME, 224, 62}, Place{"Four", NUMBER_FRAME_4, 446, 62}), CaseName{});
// The fields for a finger reach over the gaps between the digits.
INSTANTIATE_TEST_SUITE_P(Field, NumberFormItem, Values(
    Place{"One", NUMBER_FIELD, 224, 62}, Place{"Two", NUMBER_FIELD + 1, 286, 74},
    Place{"Three", NUMBER_FIELD + 2, 360, 74}, Place{"Four", NUMBER_FIELD_4, 434, 62}), CaseName{});
INSTANTIATE_TEST_SUITE_P(Text, NumberFormItem, Values(
    Place{"Range", NUMBER_RANGE, 100, 520}, Place{"Sign", NUMBER_SIGN, 200, 24}), CaseName{});

TEST_P(NumberFormItem, StandsAtItsPlace)
{
    const CanonItem *found = item(GetParam().item);

    ASSERT_NE(found, nullptr);
    EXPECT_EQ(found->x, GetParam().x);
    EXPECT_EQ(found->w, GetParam().w);
}

// ---- Canon's pages are other ones ----

struct Change {
    const char *name;
    void (*change)();
};

class OtherNumberPages : public NumberForm, public WithParamInterface<Change> {};

static uint32_t &way_to(uint32_t dialog) { return *canon_rom(CANON_DIALOGS + 4 * dialog); }
constexpr uint32_t property_head(uint32_t number, uint32_t bytes) { return number << 8 | bytes << 24; }

INSTANTIATE_TEST_SUITE_P(PageWithDigits, OtherNumberPages, Values(
    Change{"AtAnOddAddress", [] { way_to(CANON_DIALOG_NUMBER_PAGE) = 1; }},
    Change{"WithoutAWindow", [] { digits()[0] = 0; }},
    Change{"WithOneItemMore", [] { digits()[1] = 1 | 18 << 16; }},
    Change{"WithOnePropertyLess", [] { digits()[2] = 90; }},
    Change{"WithAnotherWindow", [] { digits()[7] = 53; }}), CaseName{});
INSTANTIATE_TEST_SUITE_P(PageWithTheLine, OtherNumberPages, Values(
    Change{"BehindTheRom", [] { way_to(CANON_DIALOG_LINE_PAGE) = 0x20000000; }},
    Change{"WithoutAWindow", [] { line_page()[0] = 0; }},
    Change{"WithOneItemLess", [] { line_page()[1] = 1 | 38 << 16; }},
    Change{"WithAnotherWindow", [] { line_page()[7] = 53; }},
    Change{"WithAnItemOfNoLengthBefore", [] { line_page()[HEAD + 4] = property_head(0x40, 2); }}), CaseName{});
INSTANTIATE_TEST_SUITE_P(LineOfText, OtherNumberPages, Values(
    Change{"WithOnePropertyMore", [] { line_page()[LINE] = 14 | 3 << 16; }},
    Change{"OfAnotherKind", [] { line_page()[LINE] = 13 | 2 << 16; }},
    Change{"WithAnotherNumber", [] { line_page()[LINE + 1] = 9; }},
    Change{"OfAnotherLength", [] { line_page()[LINE + 4] = property_head(0x08, 12); }}), CaseName{});

TEST_P(OtherNumberPages, GiveNoDescription)
{
    GetParam().change();

    EXPECT_EQ(make(), 0u);
}

// The same change in each of the 17 items of the page with digits, one after the other.
struct ItemChange {
    const char *name;
    void (*change)(uint32_t *item);
};

class OtherItemOnNumberPage : public NumberForm, public WithParamInterface<ItemChange> {
protected:
    static std::vector<uint32_t> first_words_of_the_items()
    {
        std::vector<uint32_t> found;
        uint32_t at = HEAD;
        for (uint32_t i = 0; i < CANONS_ITEMS; i++) {
            found.push_back(at);
            uint32_t properties = digits()[at] >> 16;
            for (at += 4; properties; properties--)
                at += 1 + (digits()[at] >> 24) / 4;
        }
        return found;
    }

    // The numbers of the items that may have this change without anybody noticing.
    static std::vector<uint32_t> items_that_are_not_checked()
    {
        std::vector<uint32_t> unchecked;
        for (uint32_t at : first_words_of_the_items()) {
            uint32_t *const item = digits() + at;
            const std::vector<uint32_t> right(item, item + 5);
            GetParam().change(item);
            if (make())
                unchecked.push_back(right[1]);
            std::copy(right.begin(), right.end(), item);
        }
        return unchecked;
    }
};

INSTANTIATE_TEST_SUITE_P(With, OtherItemOnNumberPage, Values(
    ItemChange{"AnotherKind", [](uint32_t *item) { item[0] += 1; }},
    ItemChange{"AnotherNumber", [](uint32_t *item) { item[1] = 40; }},
    ItemChange{"APropertyOfNoLength", [](uint32_t *item) { item[4] = property_head(0x40, 3); }},
    ItemChange{"ALongerProperty", [](uint32_t *item) { item[4] = property_head(0x40, 16); }},
    ItemChange{"TooManyProperties", [](uint32_t *item) { item[0] = (item[0] & 0xFFFF) | 200u << 16; }}), CaseName{});

TEST_P(OtherItemOnNumberPage, GivesNoDescription)
{
    EXPECT_THAT(items_that_are_not_checked(), IsEmpty());
}

TEST_F(NumberForm, IsMadeAgainWhenCanonsPageIsRight)
{
    digits()[0] = 0;
    EXPECT_EQ(make(), 0u);
    digits()[0] = 1;

    EXPECT_EQ(make(), FORM_WORDS);
}
