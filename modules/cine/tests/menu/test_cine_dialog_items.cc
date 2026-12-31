// Fields, buttons, pictures and words in the form in which Canon's window system keeps a dialog. The model of Canon
// reads each description from its beginning to its end, as the camera does.
// How to run it: README.md
// FROM: cine_dialog_items.c cine_dialog_table.c fake_canon_dialog.c
#include <algorithm>
#include <cstring>
#include <string>
#include "canon_test.h"
#include "case_name.h"

using testing::Range;
using testing::StrEq;
using testing::Values;
using testing::WithParamInterface;

// Canon's kinds of items, and its colors: this bit and a number in its table.
constexpr uint32_t PICTURE = 1, RECTANGLE = 10, TEXT = 14;
constexpr uint32_t COLORS = 0x40000000, WHITE = COLORS | 1, BLACK = COLORS | 2, GRAY = COLORS | 0x34;

// Canon's numbers for the properties of an item. The same number means something else in another kind.
enum : uint32_t { FILLED = 0x09, ROUND = 0x0D, CORNERS = 0x0F, INSIDE = 0x10 };
enum : uint32_t { LEFT_AND_TOP = 0x11, RIGHT_AND_BOTTOM = 0x12 };  // the edge
enum : uint32_t { PICTURE_NUMBER = 0x0E, PICTURE_WIDTH = 0x19, PICTURE_HEIGHT = 0x1A };
enum : uint32_t { TEXT_COLOR = 0x08, TEXT_PLACE = 0x0D, TEXT_IN_POINTS = 0x16, TEXT_POINTS = 0x17 };

static uint32_t description[400];

class DialogItem : public CanonTest {
protected:
    live_dialog_item item = {};

    void SetUp() override
    {
        CanonTest::SetUp();
        item.x = 100;
        item.y = 200;
        item.w = 60;
        item.h = 40;
        item.colour = 9;
        item.points = 22;
    }

    uint32_t write(uint32_t room = sizeof(description))
    {
        return cine_live_dialog_write(CANON_DIALOGS, &item, 1, description, room);
    }

    // Canon looks the dialog up in the table and reads it.
    static const canon_dialog &dialog_as_canon_reads_it()
    {
        EXPECT_TRUE(cine_live_table_install());
        cine_live_table_entry_write(LIVE_QUICK_ROW, description);
        return *canon_dialog_from_table(cine_live_table_number(LIVE_QUICK_ROW));
    }
    const CanonItem &as_canon_reads_it()
    {
        EXPECT_NE(write(), 0u);
        return dialog_as_canon_reads_it().item[0];
    }

    static uint32_t property(const CanonItem &read, uint32_t number) { return canon_form_value(&read, number, ~0u); }
};

// ---- fields and buttons ----

TEST_F(DialogItem, FieldHasItsColorAndAWhiteEdge)
{
    item.kind = LIVE_ITEM_FIELD;

    const CanonItem &read = as_canon_reads_it();

    EXPECT_EQ(read.kind, RECTANGLE);
    EXPECT_EQ(property(read, FILLED), 1u);
    EXPECT_EQ(property(read, INSIDE), COLORS | 9);
    EXPECT_EQ(property(read, LEFT_AND_TOP), WHITE);
    EXPECT_EQ(property(read, RIGHT_AND_BOTTOM), WHITE);
}

TEST_F(DialogItem, GroundIsBlackWithItsEdge)
{
    item.kind = LIVE_ITEM_GROUND;

    const CanonItem &read = as_canon_reads_it();

    EXPECT_EQ(read.kind, RECTANGLE);
    EXPECT_EQ(property(read, FILLED), 1u);
    EXPECT_EQ(property(read, INSIDE), BLACK);
    EXPECT_EQ(property(read, LEFT_AND_TOP), BLACK);
    EXPECT_EQ(property(read, RIGHT_AND_BOTTOM), BLACK);
}

struct ButtonLook {
    const char *name;
    uint16_t look;
    uint32_t inside, edge;
};

class DialogButton : public DialogItem, public WithParamInterface<ButtonLook> {};

INSTANTIATE_TEST_SUITE_P(Is, DialogButton, Values(
    ButtonLook{"Usual", LIVE_BUTTON_USUAL, COLORS | 0x19, COLORS | 0x77},
    ButtonLook{"Chosen", LIVE_BUTTON_CHOSEN, COLORS | 0x5A, COLORS | 0x59},
    ButtonLook{"Solid", LIVE_BUTTON_SOLID, BLACK, COLORS | 0x77}), CaseName{});

TEST_P(DialogButton, HasTheRoundCornersAndTheColorsOfCanonsTouchIcons)
{
    item.kind = LIVE_ITEM_BUTTON;
    item.colour = GetParam().look;

    const CanonItem &read = as_canon_reads_it();

    EXPECT_EQ(read.kind, RECTANGLE);
    EXPECT_EQ(property(read, FILLED), 1u);
    EXPECT_EQ(property(read, ROUND), 1u);
    EXPECT_EQ(property(read, CORNERS), COLORS | 11);
    EXPECT_EQ(property(read, INSIDE), GetParam().inside);
    EXPECT_EQ(property(read, LEFT_AND_TOP), GetParam().edge);
    EXPECT_EQ(property(read, RIGHT_AND_BOTTOM), GetParam().edge);
}

TEST_F(DialogItem, PictureHasItsNumberAndItsSize)
{
    item.kind = LIVE_ITEM_PICTURE;
    item.colour = 0x74E;

    const CanonItem &read = as_canon_reads_it();

    EXPECT_EQ(read.kind, PICTURE);
    EXPECT_EQ(property(read, PICTURE_NUMBER), COLORS | 0x74E);
    EXPECT_EQ(property(read, PICTURE_WIDTH), 60u);
    EXPECT_EQ(property(read, PICTURE_HEIGHT), 40u);
}

// ---- words and lines ----

struct Letters {
    const char *name, *written, *read;
};

class DialogWord : public DialogItem, public WithParamInterface<Letters> {};

INSTANTIATE_TEST_SUITE_P(With, DialogWord, Values(
    Letters{"NoLetter", "", ""}, Letters{"OneLetter", "A", "A"}, Letters{"FourLetters", "Wave", "Wave"},
    Letters{"SevenLetters", "Seven77", "Seven77"}, Letters{"NoEnd", "Eight888", "Eight88"}), CaseName{});

TEST_P(DialogWord, HasUpToSevenLettersInTheMiddle)
{
    item.kind = LIVE_ITEM_WORD;
    memcpy(item.word, GetParam().written, strnlen(GetParam().written, sizeof(item.word)));

    const CanonItem &read = as_canon_reads_it();

    EXPECT_EQ(read.kind, TEXT);
    EXPECT_STREQ(canon_word(&read), GetParam().read);
    EXPECT_EQ(property(read, TEXT_COLOR), WHITE);
    EXPECT_EQ(property(read, TEXT_PLACE), 1u);
    EXPECT_EQ(property(read, TEXT_IN_POINTS), 1u);
    EXPECT_EQ(property(read, TEXT_POINTS), 22u);
}

// The letters go into the description in steps of four, so each length is tried up to the longest, and longer ones.
class DialogLine : public DialogItem, public WithParamInterface<uint32_t> {
protected:
    const std::string line = std::string(60, 'x').replace(0, 26, "abcdefghijklmnopqrstuvwxyz").substr(0, GetParam());

    void SetUp() override
    {
        DialogItem::SetUp();
        item.kind = LIVE_ITEM_TEXT;
        item.text = line.c_str();
    }
};

INSTANTIATE_TEST_SUITE_P(Letters, DialogLine, Range(0u, 60u), testing::PrintToStringParamName());

TEST_P(DialogLine, IsCutAfter47Letters)
{
    EXPECT_THAT(canon_word(&as_canon_reads_it()), StrEq(line.substr(0, 47)));
}

struct LineLook {
    const char *name;
    uint16_t look;
    uint32_t place, color;
};

class DialogLineLook : public DialogItem, public WithParamInterface<LineLook> {};

INSTANTIATE_TEST_SUITE_P(Is, DialogLineLook, Values(
    LineLook{"Left", LIVE_TEXT_LEFT, 0, WHITE}, LineLook{"Middle", LIVE_TEXT_MIDDLE, 1, WHITE},
    LineLook{"Right", LIVE_TEXT_RIGHT, 2, WHITE}, LineLook{"LeftGray", LIVE_TEXT_LEFT | LIVE_TEXT_GREY, 0, GRAY},
    LineLook{"RightGray", LIVE_TEXT_RIGHT | LIVE_TEXT_GREY, 2, GRAY}), CaseName{});

TEST_P(DialogLineLook, HasItsPlaceAndItsColor)
{
    item.kind = LIVE_ITEM_TEXT;
    item.text = "A line";
    item.colour = GetParam().look;

    const CanonItem &read = as_canon_reads_it();

    EXPECT_STREQ(canon_word(&read), "A line");
    EXPECT_EQ(property(read, TEXT_PLACE), GetParam().place);
    EXPECT_EQ(property(read, TEXT_COLOR), GetParam().color);
    EXPECT_EQ(property(read, TEXT_IN_POINTS), 1u);
    EXPECT_EQ(property(read, TEXT_POINTS), 22u);
}

// ---- each kind ----

struct Kind {
    const char *name;
    uint16_t kind;
    const char *text;                  // of a line, else 0
    uint32_t bytes;                    // of the item in the description
};

class AnyItem : public DialogItem, public WithParamInterface<Kind> {
protected:
    const uint32_t bytes = LIVE_DIALOG_HEAD_BYTES + GetParam().bytes;

    void SetUp() override
    {
        DialogItem::SetUp();
        item.kind = GetParam().kind;
        if (GetParam().text)
            item.text = GetParam().text;
    }
};

INSTANTIATE_TEST_SUITE_P(Is, AnyItem, Values(
    Kind{"Field", LIVE_ITEM_FIELD, nullptr, 72}, Kind{"Ground", LIVE_ITEM_GROUND, nullptr, 72},
    Kind{"Button", LIVE_ITEM_BUTTON, nullptr, 80}, Kind{"Picture", LIVE_ITEM_PICTURE, nullptr, 88},
    Kind{"Word", LIVE_ITEM_WORD, nullptr, 92}, Kind{"EmptyLine", LIVE_ITEM_TEXT, "", 88},
    Kind{"LineOf3", LIVE_ITEM_TEXT, "abc", 88}, Kind{"LineOf4", LIVE_ITEM_TEXT, "abcd", 92}), CaseName{});

TEST_P(AnyItem, TakesAsManyBytesAsItSays)
{
    EXPECT_EQ(write(bytes), bytes);
}

TEST_P(AnyItem, IsNotWrittenWithoutRoom)
{
    EXPECT_EQ(write(bytes - 1), 0u);
}

TEST_P(AnyItem, StandsAtItsPlace)
{
    const CanonItem &read = as_canon_reads_it();

    EXPECT_EQ(read.x, 100);
    EXPECT_EQ(read.y, 200);
    EXPECT_EQ(read.w, 60);
    EXPECT_EQ(read.h, 40);
}

// ---- the dialog around them ----

// Both numbers are halves of one word.
TEST_F(DialogItem, PlaceOutsideTheScreenIsKept)
{
    item.kind = LIVE_ITEM_FIELD;
    item.x = -3;
    item.y = -4;

    write();

    EXPECT_EQ(description[LIVE_DIALOG_HEAD_BYTES / 4 + 2], 0xFFFCFFFDu);
}

TEST_F(DialogItem, DialogWithoutItemsIsItsHead)
{
    EXPECT_EQ(cine_live_dialog_write(CANON_DIALOGS, &item, 0, description, LIVE_DIALOG_HEAD_BYTES), LIVE_DIALOG_HEAD_BYTES);
}

TEST_F(DialogItem, ItemsAreNumberedFromTwo)
{
    const live_dialog_item three[] = {item, item, item};

    cine_live_dialog_write(CANON_DIALOGS, three, 3, description, sizeof(description));
    const canon_dialog &dialog = dialog_as_canon_reads_it();

    ASSERT_EQ(dialog.items, 3u);
    EXPECT_EQ(dialog.item[0].number, 2u);
    EXPECT_EQ(dialog.item[1].number, 3u);
    EXPECT_EQ(dialog.item[2].number, 4u);
}

// ---- Canon's histogram dialog, from which the head is copied ----

TEST_F(DialogItem, HistogramDialogOfThisFirmwareIsKnown)
{
    EXPECT_TRUE(cine_live_dialog_model_is_known(CANON_DIALOGS));
}

class OtherHistogramDialog : public DialogItem {
protected:
    void expect_unknown()
    {
        item.kind = LIVE_ITEM_FIELD;
        EXPECT_FALSE(cine_live_dialog_model_is_known(CANON_DIALOGS));
        EXPECT_EQ(write(), 0u);
    }
};

struct WrongWord {
    const char *name;
    uint32_t word, value;
};

class HistogramDialogWithAWrongWord : public OtherHistogramDialog, public WithParamInterface<WrongWord> {};

INSTANTIATE_TEST_SUITE_P(In, HistogramDialogWithAWrongWord, Values(
    WrongWord{"Window", 0, 0}, WrongWord{"Kind", 1, 2}, WrongWord{"Properties", 2, 1 << 16}, WrongWord{"Length", 7, 48},
    WrongWord{"Width", 8, 640u << 16}, WrongWord{"Place", 8, 720u << 16 | 1}, WrongWord{"Height", 9, 540}), CaseName{});

TEST_P(HistogramDialogWithAWrongWord, IsNotKnownAndNotCopied)
{
    canon_form(LIVE_DIALOG_MODEL)[GetParam().word] = GetParam().value;

    expect_unknown();
}

struct Way {
    const char *name;
    void (*change)(uint32_t &way);     // from the table to the dialog
};

class HistogramDialogElsewhere : public OtherHistogramDialog, public WithParamInterface<Way> {};

INSTANTIATE_TEST_SUITE_P(At, HistogramDialogElsewhere, Values(
    Way{"AnOddAddress", [](uint32_t &way) { way += 1; }}, Way{"HalfAWord", [](uint32_t &way) { way += 2; }},
    Way{"AnAddressBeforeTheRom", [](uint32_t &way) { way = 0xF0000000; }},
    Way{"AnAddressBehindTheRom", [](uint32_t &way) { way = 0x20000000; }}), CaseName{});

TEST_P(HistogramDialogElsewhere, IsNotKnownAndNotCopied)
{
    GetParam().change(*canon_rom(CANON_DIALOGS + 4 * LIVE_DIALOG_MODEL));

    expect_unknown();
}
