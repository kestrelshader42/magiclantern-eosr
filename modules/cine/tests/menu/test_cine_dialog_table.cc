// The table in which Canon's window system finds its dialogs, with places for ours behind Canon's own.
// How to run it: README.md
// FROM: cine_dialog_table.c
#include <gmock/gmock.h>
#include <cstdint>
#include "case_name.h"
#include "fake_camera_words.h"

extern "C" {
#include "cine_dialog.h"

extern uint32_t cine_live_table[];
// 1: Canon's histogram dialog, the model for ours, is the known one
static uint32_t model_is_known;
uint32_t cine_live_dialog_model_is_known(uint32_t) { return model_is_known; }
}

using testing::Values;
using testing::WithParamInterface;

static struct live_dialog_api canons_memory()
{
    struct live_dialog_api api = {};
    api.read = read_word;
    api.write = [](uint32_t address, uint32_t value) { words[address] = value; };
    return api;
}
const struct live_dialog_api cine_live_dialog_api = canons_memory();

constexpr uint32_t OTHER_TABLE = 0x90000;  // neither Canon's nor ours

static uint32_t address_of(const uint32_t *words_of_ours)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(words_of_ours));
}
// Where Canon goes for the dialog with this number.
static uint32_t description_of(uint32_t number) { return address_of(cine_live_table) + cine_live_table[number]; }
static uint32_t canons_description_of(uint32_t number) { return CANON_DIALOGS + 0x4000 + 0x100 * number; }

class DialogTable : public testing::Test {
protected:
    DialogTable()
    {
        model_is_known = 1;
        words[CANON_DIALOG_TABLE] = CANON_DIALOGS;
        words[CANON_DIALOGS] = CANON_DIALOG_COUNT;
        for (uint32_t number = 1; number <= CANON_DIALOG_COUNT; number++)
            words[CANON_DIALOGS + 4 * number] = canons_description_of(number) - CANON_DIALOGS;
    }

    // The first of Canon's numbers that leads somewhere else than before, 0: none.
    static uint32_t first_wrong_number()
    {
        for (uint32_t number = 1; number <= CANON_DIALOG_COUNT; number++)
            if (description_of(number) != canons_description_of(number))
                return number;
        return 0;
    }
};

TEST_F(DialogTable, IsCanonsUntilOursIsPutIn)
{
    EXPECT_FALSE(cine_live_table_is_active());
}

TEST_F(DialogTable, IsOursAfterItIsPutIn)
{
    EXPECT_TRUE(cine_live_table_install());

    EXPECT_TRUE(cine_live_table_is_active());
    EXPECT_EQ(words[CANON_DIALOG_TABLE], address_of(cine_live_table));
}

TEST_F(DialogTable, StaysWhenItIsPutInAgain)
{
    cine_live_table_install();

    EXPECT_TRUE(cine_live_table_install());
    EXPECT_EQ(words[CANON_DIALOG_TABLE], address_of(cine_live_table));
}

TEST_F(DialogTable, CanonsNumbersLeadWhereTheyDid)
{
    cine_live_table_install();

    EXPECT_EQ(cine_live_table[0], CANON_DIALOG_COUNT + LIVE_DIALOGS);
    EXPECT_EQ(first_wrong_number(), 0u);
}

TEST_F(DialogTable, OurNumbersComeBehindCanons)
{
    EXPECT_EQ(cine_live_table_number(LIVE_MENU_PAGE), CANON_DIALOG_COUNT + 1);
    EXPECT_EQ(cine_live_table_number(LIVE_QUICK_ROW), CANON_DIALOG_COUNT + 17);
}

// So the table is whole at every moment.
TEST_F(DialogTable, OurNumberLeadsToADialogOfCanonsUntilOursIsWritten)
{
    cine_live_table_install();

    EXPECT_EQ(description_of(cine_live_table_number(LIVE_QUICK_ROW)), canons_description_of(LIVE_DIALOG_MODEL));
}

TEST_F(DialogTable, OurNumberLeadsToOurDialogOnceItIsWritten)
{
    static const uint32_t dialog[1] = {};
    cine_live_table_install();

    cine_live_table_entry_write(LIVE_QUICK_ROW, dialog);

    EXPECT_EQ(description_of(cine_live_table_number(LIVE_QUICK_ROW)), address_of(dialog));
    EXPECT_EQ(first_wrong_number(), 0u);
}

TEST_F(DialogTable, GoesInAgainAfterCanonHasWrittenItsOwn)
{
    cine_live_table_install();
    words[CANON_DIALOG_TABLE] = CANON_DIALOGS;

    EXPECT_TRUE(cine_live_table_install());

    EXPECT_EQ(words[CANON_DIALOG_TABLE], address_of(cine_live_table));
}

struct WrongWord {
    const char *name;
    uint32_t address, value;
    uint32_t table_word;               // what stands there before and after
};

class UnknownTable : public DialogTable, public WithParamInterface<WrongWord> {};

INSTANTIATE_TEST_SUITE_P(With, UnknownTable, Values(
    WrongWord{"OneDialogLess", CANON_DIALOGS, CANON_DIALOG_COUNT - 1, CANON_DIALOGS},
    WrongWord{"OneDialogMore", CANON_DIALOGS, CANON_DIALOG_COUNT + 1, CANON_DIALOGS},
    WrongWord{"NoDialogs", CANON_DIALOGS, 0, CANON_DIALOGS},
    WrongWord{"NoAddressYet", CANON_DIALOG_TABLE, 0, 0},
    WrongWord{"AnotherAddress", CANON_DIALOG_TABLE, OTHER_TABLE, OTHER_TABLE}), CaseName{});

TEST_P(UnknownTable, IsLeftAlone)
{
    words[GetParam().address] = GetParam().value;

    EXPECT_FALSE(cine_live_table_install());

    EXPECT_EQ(words[CANON_DIALOG_TABLE], GetParam().table_word);
}

TEST_F(DialogTable, IsLeftAloneWhenCanonsHistogramDialogIsUnknown)
{
    model_is_known = 0;

    EXPECT_FALSE(cine_live_table_install());

    EXPECT_EQ(words[CANON_DIALOG_TABLE], CANON_DIALOGS);
}

TEST_F(DialogTable, AnotherTableThatComesWhileOursIsMadeStays)
{
    after_read = [](uint32_t address) {
        if (address == CANON_DIALOGS + 4 * CANON_DIALOG_COUNT)
            words[CANON_DIALOG_TABLE] = OTHER_TABLE;
    };

    EXPECT_FALSE(cine_live_table_install());

    EXPECT_EQ(words[CANON_DIALOG_TABLE], OTHER_TABLE);
}
