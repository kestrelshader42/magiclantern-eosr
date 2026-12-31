// Our dialogs and the quick row reach Canon through two tables, cine_live_dialog_api and cine_quick_row_api. Before that,
// cine_menu_program_is_known() looks whether the program in the camera is the one whose addresses we know.
// How to run it: README.md
// FROM: door_cine_dialog_canon_api.c
#include "mock_canon_menu.h"
#include "mock_canon_events.h"

extern "C" {
#include "cine_menu_hooks.h"
}

using testing::Return;
using testing::StrictMock;
using testing::Test;
using testing::Values;
using testing::WithParamInterface;

static bool sum_is_right;
static uint32_t regions_summed;
static bool movie_mode;
static bool magic_lanterns_menu;

extern "C" {
uint32_t cine_regions_are_known(const struct cine_region *, uint32_t count)
{
    regions_summed = count;
    return sum_is_right;
}
int is_movie_mode(void) { return movie_mode; }
int gui_menu_shown(void) { return magic_lanterns_menu; }
}

// ---- is it the program that we know? ----

class KnownProgram : public Test {
protected:
    void SetUp() override
    {
        program_place();
        sum_is_right = true;
        put_canons_words();
    }

    static void put_canons_words()
    {
        const uint8_t text[8] = {0x70, 0xB5, 0x04, 0x46, 0x01, 0x21, 0x0E, 0x20};
        const uint8_t start[8] = {0x70, 0xB5, 0x0D, 0x46, 0x59, 0x4C, 0x01, 0x46};
        memcpy(bytes_at(CANON_HOOK_MENU_TEXT), text, sizeof(text));
        memcpy(bytes_at(CANON_HOOK_MENU_START), start, sizeof(start));
        word_at(CANON_DIALOGS) = CANON_DIALOG_COUNT;
    }
};

TEST_F(KnownProgram, CanonsOwnWordsAreKnown)
{
    EXPECT_EQ(cine_menu_program_is_known(), 1u);
    EXPECT_GT(regions_summed, 0u);
}

// Later our own hooks stand there, and that is no other program.
TEST_F(KnownProgram, StaysKnownWhenWeHaveChangedIt)
{
    cine_menu_program_is_known();
    word_at(CANON_HOOK_MENU_TEXT) = 0;
    word_at(CANON_HOOK_MENU_START) = 0;

    EXPECT_EQ(cine_menu_program_is_known(), 1u);
}

TEST_F(KnownProgram, AnotherSumIsAnotherProgram)
{
    sum_is_right = false;

    EXPECT_EQ(cine_menu_program_is_known(), 0u);
}

struct Difference {
    const char *name;
    uint32_t address;
};

class OtherProgram : public KnownProgram, public WithParamInterface<Difference> {
protected:
    void SetUp() override
    {
        KnownProgram::SetUp();
        word_at(GetParam().address) ^= 0x01000000u;
    }
};

INSTANTIATE_TEST_SUITE_P(OneBitIn, OtherProgram, Values(
    Difference{"TheFunctionForTexts", CANON_HOOK_MENU_TEXT},
    Difference{"TheFunctionForTextsLater", CANON_HOOK_MENU_TEXT + 4},
    Difference{"TheFunctionForEntries", CANON_HOOK_MENU_START},
    Difference{"TheFunctionForEntriesLater", CANON_HOOK_MENU_START + 4},
    Difference{"TheNumberOfDialogs", CANON_DIALOGS}),
    [](const auto &info) { return std::string(info.param.name); });

TEST_P(OtherProgram, IsNotKnown)
{
    EXPECT_EQ(cine_menu_program_is_known(), 0u);
}

TEST_P(OtherProgram, IsNotAskedAgain)
{
    cine_menu_program_is_known();
    put_canons_words();

    EXPECT_EQ(cine_menu_program_is_known(), 0u);
}

// ---- the table of the dialogs ----

static const auto &dialog = cine_live_dialog_api;

using Order = CanonEntry<void>;
class DialogOrder : public CanonMenuTest, public WithParamInterface<Order> {};

INSTANTIATE_TEST_SUITE_P(Dialog, DialogOrder, Values(
    Order{"PassKeys", "CANON_DIALOG_PASS_KEYS", [] { dialog.pass_keys(1, 2); }, {1, 2}},
    Order{"Place", "CANON_DIALOG_PLACE", [] { dialog.place(1, 2); }, {1, 2}},
    Order{"Show", "dialog_redraw", [] { dialog.show(1); }, {1}},
    Order{"Draw", "dialog_refresh", [] { dialog.draw(1); }, {1}},
    Order{"Destroy", "CANON_DIALOG_DELETE", [] { dialog.destroy(1); }, {1}}), entry_name<void>);

TEST_P(DialogOrder, ReachesItsFunction)
{
    EXPECT_CALL(canon, call(GetParam().function, BeginWith(GetParam().values)));

    GetParam().use();
}

using Question = CanonEntry<uint32_t>;
class DialogQuestion : public CanonMenuTest, public WithParamInterface<Question> {};

INSTANTIATE_TEST_SUITE_P(Dialog, DialogQuestion, Values(
    Question{"Create", "CANON_DIALOG_CREATE", [] { return dialog.create(1, 2, Address{3}, 4, 5); }, {1, 2, 3, 4, 5}},
    Question{"Timer", "CtrlSrv_SetTimerAfter", [] { return dialog.timer(1, Address{2}, Address{3}, 4); }, {1, 2, 3, 4}},
    Question{"Count", "msg_queue_count", [] { return dialog.count(1, Address{2}); }, {1, 2}}), entry_name<uint32_t>);

TEST_P(DialogQuestion, GivesBackCanonsAnswer)
{
    EXPECT_CALL(canon, call(GetParam().function, BeginWith(GetParam().values))).WillOnce(Return(0x77u));

    const uint32_t answer = GetParam().use();

    EXPECT_EQ(answer, 0x77u);
}

class CameraWords : public Test {
protected:
    void SetUp() override { program_place(); }
};

TEST_F(CameraWords, DialogReadsOne)
{
    word_at(PROGRAM) = 28;

    EXPECT_EQ(cine_live_dialog_api.read(PROGRAM), 28u);
}

TEST_F(CameraWords, DialogWritesOne)
{
    cine_live_dialog_api.write(PROGRAM, 5);

    EXPECT_EQ(word_at(PROGRAM), 5u);
}

TEST_F(CameraWords, QuickRowReadsOne)
{
    word_at(PROGRAM) = 28;

    EXPECT_EQ(cine_quick_row_api.read(PROGRAM), 28u);
}

// ---- when the quick row may be there ----

struct Situation {
    const char *name;
    bool movie;
    bool menu;
    uint32_t row_for_movies;
    uint32_t row_for_photos;
};

class QuickRowPlace : public testing::TestWithParam<Situation> {};

INSTANTIATE_TEST_SUITE_P(In, QuickRowPlace, Values(
    Situation{"MovieMode", true, false, 1, 0}, Situation{"MovieModeUnderMagicLanternsMenu", true, true, 0, 0},
    Situation{"PhotoMode", false, false, 0, 1}, Situation{"PhotoModeUnderMagicLanternsMenu", false, true, 0, 0}),
    [](const auto &info) { return std::string(info.param.name); });

TEST_P(QuickRowPlace, OnlyTheRowOfThisModeIsAllowed)
{
    movie_mode = GetParam().movie;
    magic_lanterns_menu = GetParam().menu;

    EXPECT_EQ(cine_quick_row_api.movie(), GetParam().row_for_movies);
    EXPECT_EQ(cine_quick_row_api.photo(), GetParam().row_for_photos);
}

TEST_F(KnownProgram, QuickRowIsActive)
{
    EXPECT_EQ(cine_quick_row_api.active(), 1u);
}

TEST_F(KnownProgram, QuickRowIsNotActiveInAnotherProgram)
{
    word_at(CANON_DIALOGS) += 1;

    EXPECT_EQ(cine_quick_row_api.active(), 0u);
}

// ---- its buttons and touches go to Canon ----

class QuickRowEvents : public Test {
protected:
    StrictMock<CanonEvents> canon;
};

TEST_F(QuickRowEvents, HeldBackEventGoesOnAsItCame)
{
    const uint32_t event[4] = {0, 28, 0, 1};
    EXPECT_CALL(canon, handle(event));

    cine_quick_row_api.handle(event);
}

TEST_F(QuickRowEvents, NewEventGoesToTheEndOfCanonsList)
{
    EXPECT_CALL(canon, post(0, 12, 0, 1));

    cine_quick_row_api.post(0, 12, 0, 1);
}
