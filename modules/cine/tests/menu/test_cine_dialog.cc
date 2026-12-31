// When a dialog of Magic Lantern over the live picture is made, changed and removed, and how it comes back after
// everything that Canon can refuse. Canon is a model that refuses once or for ever.
// How to run it: README.md
// FROM: cine_dialog.c cine_dialog_table.c cine_dialog_items.c fake_canon_dialog.c
#include <algorithm>
#include <cstdio>
#include <string>
#include "canon_test.h"
#include "case_name.h"

using testing::AllOf;
using testing::Ge;
using testing::Le;
using testing::Values;
using testing::WithParamInterface;

// Ticks of 20 ms
constexpr uint32_t SHORT_PAUSE = 5;    // between two dialogs
constexpr uint32_t FEW_PAUSE = 25;     // when few of Canon's timers are free
constexpr uint32_t LONG_PAUSE = 250;   // after a refusal, and until a timer that is never called is given up
constexpr uint32_t SOON = 3;           // a request and Canon's answer

constexpr uint32_t OTHER_TABLE = 0x90000;  // neither Canon's table nor ours
static uint32_t &table_word() { return *canon_ram(CANON_DIALOG_TABLE); }

// ---- somebody who wants a dialog with one number in it ----

struct Wish {
    bool on;
    uint32_t view[LIVE_VIEW_WORDS];    // the display, and then the number
    bool form_fails;
    uint32_t written;                  // how often the dialog was described
};
static Wish wish;
static struct live_dialog state;
static uint32_t resource[200];

static uint32_t wanted(uint32_t view[LIVE_VIEW_WORDS])
{
    std::copy(wish.view, wish.view + LIVE_VIEW_WORDS, view);
    return wish.on;
}

static uint32_t describe(const uint32_t view[LIVE_VIEW_WORDS])
{
    if (wish.form_fails)
        return 0;
    wish.written++;
    live_dialog_item item = {};
    item.kind = LIVE_ITEM_WORD;
    item.points = 20;
    snprintf(item.word, sizeof(item.word), "%u", view[1] % 1000);
    return cine_live_dialog_write(CANON_DIALOGS, &item, 1, resource, sizeof(resource));
}

static void apply(uint32_t time, uint32_t request);
static void cancelled(uint32_t, uint32_t request) { cine_live_dialog_cancel(&state, request); }
static uint32_t event(uint32_t dialog, uint32_t context, uint32_t number, uint32_t value, uint32_t argument);
static const struct live_dialog_owner owner = {LIVE_QUICK_ROW, resource, wanted, describe, apply, cancelled, event};
static void apply(uint32_t, uint32_t request) { cine_live_dialog_apply(&state, &owner, request); }
static uint32_t event(uint32_t dialog, uint32_t, uint32_t number, uint32_t, uint32_t argument)
{
    return cine_live_dialog_event_take(&state, &owner, dialog, number, argument);
}

class LiveDialog : public CanonTest {
protected:
    void SetUp() override
    {
        CanonTest::SetUp();
        wish = {true, {0, 5, 0, 0}, false, 0};
    }

    // Whatever a test has done: when nobody wants a dialog any more, nothing of ours stays.
    void TearDown() override
    {
        wish.on = false;
        if (!cine_live_table_is_active())
            table_word() = CANON_DIALOGS;
        canon.spare = 20;
        pass(2 * LONG_PAUSE + 10);
        EXPECT_EQ(shown(), "nothing");
        EXPECT_EQ(canon_timers_wait(), 0u);
        CanonTest::TearDown();
    }

    // Our own task alone: Canon's does not come to its timers.
    static void pass_without_canon(uint32_t ticks)
    {
        while (ticks--)
            cine_live_dialog_tick(&state, &owner);
    }
    static void pass(uint32_t ticks)
    {
        while (ticks--) {
            pass_without_canon(1);
            canon_timers();
        }
    }

    static std::string shown()
    {
        if (!canon_dialogs())
            return state.dialog ? "nothing, and ours is not forgotten" : "nothing";
        const canon_dialog *now = state.dialog ? canon_dialog_at(state.dialog) : nullptr;
        if (!now || canon_dialogs() != 1)
            return std::to_string(canon_dialogs()) + " dialogs, " + (now ? "one is ours" : "none is ours");
        if (now->number != cine_live_table_number(LIVE_QUICK_ROW) || !now->shown || !now->drawn || !now->passes_keys)
            return "a dialog that is not finished";
        return std::string(canon_word(&now->item[0])) + (now->display ? " in the viewfinder" : " on the rear screen");
    }
};

// ---- the usual way ----

TEST_F(LiveDialog, WantedOneIsThereAfterOneTick)
{
    pass(1);

    EXPECT_EQ(shown(), "5 on the rear screen");
    EXPECT_EQ(state.why, LIVE_FINE);
}

TEST_F(LiveDialog, SameViewIsMadeOnce)
{
    pass(500);

    EXPECT_EQ(state.made, 1u);
    EXPECT_EQ(wish.written, 1u);
}

struct Change {
    const char *name;
    uint32_t word, value;
    const char *shown;
};

class ChangedView : public LiveDialog, public WithParamInterface<Change> {};

INSTANTIATE_TEST_SUITE_P(With, ChangedView, Values(
    Change{"OtherDisplay", 0, 1, "5 in the viewfinder"}, Change{"OtherNumber", 1, 6, "6 on the rear screen"},
    Change{"ThirdWord", 2, 9, "5 on the rear screen"}, Change{"LastWord", 3, 9, "5 on the rear screen"}), CaseName{});

TEST_P(ChangedView, IsANewDialogInPlaceOfTheOldOne)
{
    pass(1);

    wish.view[GetParam().word] = GetParam().value;
    pass(SHORT_PAUSE + SOON);

    EXPECT_EQ(shown(), GetParam().shown);
    EXPECT_EQ(state.made, 2u);
}

// A dial that is turned changes the view at each tick. Canon gets one dialog in five ticks.
class TurnedDial : public LiveDialog {
protected:
    static void turn(uint32_t from, uint32_t to)
    {
        for (wish.view[1] = from; wish.view[1] < to; wish.view[1]++)
            pass(1);
    }
};

TEST_F(TurnedDial, ChangesDialogsWithAPauseBetweenThem)
{
    turn(100, 160);

    EXPECT_THAT(state.made, AllOf(Ge(3u), Le(13u)));
}

TEST_F(TurnedDial, EndsWithTheLastNumber)
{
    turn(100, 160);

    pass(SHORT_PAUSE + SOON);

    EXPECT_EQ(shown(), "160 on the rear screen");
}

TEST_F(LiveDialog, GoesWhenItIsNotWantedAnyMore)
{
    pass(1);

    wish.on = false;
    pass(SOON);

    EXPECT_EQ(shown(), "nothing");
}

TEST_F(LiveDialog, StaysAwayWhileItIsNotWanted)
{
    pass(1);

    wish.on = false;
    pass(100);

    EXPECT_EQ(shown(), "nothing");
}

TEST_F(LiveDialog, ComesBackWhenItIsWantedAgain)
{
    pass(1);
    wish.on = false;
    pass(100);

    wish.on = true;
    pass(SHORT_PAUSE + SOON);

    EXPECT_EQ(shown(), "5 on the rear screen");
}

TEST_F(LiveDialog, NumberOfTheRequestsGoesOnAfterItsHighest)
{
    state.posted = state.served = state.seen = 0xFFFFFFFF;

    pass(1);

    EXPECT_EQ(shown(), "5 on the rear screen");
    EXPECT_EQ(state.posted, 0u);
}

// ---- a change between the request and Canon's call ----

TEST_F(LiveDialog, ViewThatChangedMeanwhileIsNotMade)
{
    pass_without_canon(1);
    wish.view[1] = 77;

    canon_timers();

    EXPECT_EQ(shown(), "nothing");
    EXPECT_EQ(state.why, LIVE_NOT_WANTED);
}

TEST_F(LiveDialog, ViewThatChangedMeanwhileComesWithTheNextRequest)
{
    pass_without_canon(1);
    wish.view[1] = 77;
    canon_timers();

    pass(SHORT_PAUSE + SOON);

    EXPECT_EQ(shown(), "77 on the rear screen");
}

TEST_F(LiveDialog, WishThatEndedMeanwhileIsNotDescribed)
{
    pass_without_canon(1);
    wish.on = false;

    canon_timers();

    EXPECT_EQ(state.why, LIVE_NOT_WANTED);
    EXPECT_EQ(wish.written, 0u);
}

TEST_F(LiveDialog, TableThatChangedMeanwhileGetsNoDialog)
{
    pass_without_canon(1);
    table_word() = OTHER_TABLE;

    canon_timers();

    EXPECT_EQ(shown(), "nothing");
    EXPECT_EQ(state.why, LIVE_NO_TABLE);
}

// ---- Canon makes no dialog ----

// 0 and every odd number are errors.
struct Answer {
    const char *name;
    uint32_t answer;
};

class RefusedDialog : public LiveDialog, public WithParamInterface<Answer> {
protected:
    static void canon_refuses(int times) { canon.create = {times, GetParam().answer}; }
};

INSTANTIATE_TEST_SUITE_P(With, RefusedDialog, Values(Answer{"Zero", 0}, Answer{"One", 1}, Answer{"OddNumber", 0x17}),
    CaseName{});

TEST_P(RefusedDialog, IsAskedForEveryFiveSeconds)
{
    canon_refuses(-1);

    pass(10 * LONG_PAUSE);

    EXPECT_EQ(shown(), "nothing");
    EXPECT_EQ(state.why, LIVE_REFUSED);
    EXPECT_THAT(wish.written, AllOf(Ge(9u), Le(11u)));
}

TEST_P(RefusedDialog, ComesWhenCanonMakesOneAgain)
{
    canon_refuses(-1);
    pass(10 * LONG_PAUSE);

    canon_refuses(0);
    pass(LONG_PAUSE + SOON);

    EXPECT_EQ(shown(), "5 on the rear screen");
}

TEST_P(RefusedDialog, IsNotAskedForAgainAtOnce)
{
    canon_refuses(1);

    pass(SHORT_PAUSE + SOON);
    EXPECT_EQ(shown(), "nothing");

    pass(LONG_PAUSE);
    EXPECT_EQ(shown(), "5 on the rear screen");
}

TEST_F(LiveDialog, WithoutADescriptionThereIsNone)
{
    wish.form_fails = true;

    pass(5 * LONG_PAUSE);

    EXPECT_EQ(shown(), "nothing");
    EXPECT_EQ(state.why, LIVE_NO_FORM);
}

TEST_F(LiveDialog, ComesWhenItCanBeDescribedAgain)
{
    wish.form_fails = true;
    pass(5 * LONG_PAUSE);

    wish.form_fails = false;
    pass(LONG_PAUSE + SOON);

    EXPECT_EQ(shown(), "5 on the rear screen");
}

// Its number stands somewhere else than we think. It could never be told from one of Canon's, so nobody gets to see it.
TEST_F(LiveDialog, OneThatDoesNotSayItIsOursGoesAtOnce)
{
    canon.other_layout = 1;

    pass(10 * LONG_PAUSE);

    EXPECT_EQ(shown(), "nothing");
    EXPECT_EQ(state.why, LIVE_UNKNOWN);
    EXPECT_EQ(state.made, 0u);
}

TEST_F(LiveDialog, ComesWhenItSaysAgainThatItIsOurs)
{
    canon.other_layout = 1;
    pass(10 * LONG_PAUSE);

    canon.other_layout = 0;
    pass(LONG_PAUSE + SOON);

    EXPECT_EQ(shown(), "5 on the rear screen");
}

// ---- no request reaches Canon ----

// Canon has 30 timers for everybody and stops when one more is asked for. Eight stay for Canon.
struct Obstacle {
    const char *name;
    void (*comes)();
    void (*goes)();
    uint32_t why;
};

static uint32_t right_queue;
static void timer_answers(uint32_t answer) { canon.timer = {-1, answer}; }
static void timer_is_right() { canon.timer = {}; }
static void queue_is_right() { *canon_ram(CANON_GUI_TIMERS) = right_queue; }
static void many_timers_are_free() { canon.spare = 20; }
static void canon_has_dialogs(uint32_t count) { *canon_rom(CANON_DIALOGS) = count; }
static void count_is_right() { canon_has_dialogs(CANON_DIALOG_COUNT); }
static void table_is_right() { table_word() = CANON_DIALOGS; }

class RequestWithObstacle : public LiveDialog, public WithParamInterface<Obstacle> {
protected:
    void SetUp() override
    {
        LiveDialog::SetUp();
        right_queue = *canon_ram(CANON_GUI_TIMERS);
        GetParam().comes();
    }
    void TearDown() override
    {
        GetParam().goes();
        LiveDialog::TearDown();
    }
};

INSTANTIATE_TEST_SUITE_P(Timer, RequestWithObstacle, Values(
    Obstacle{"AnswersZero", [] { timer_answers(0); }, timer_is_right, LIVE_NO_TIMER},
    Obstacle{"AnswersOne", [] { timer_answers(1); }, timer_is_right, LIVE_NO_TIMER},
    Obstacle{"AnswersAnOddNumber", [] { timer_answers(0x17); }, timer_is_right, LIVE_NO_TIMER},
    Obstacle{"CannotBeCounted", [] { canon.count = {-1, 5}; }, [] { canon.count = {}; }, LIVE_NO_TIMER},
    Obstacle{"HasNoQueue", [] { *canon_ram(CANON_GUI_TIMERS) = 0; }, queue_is_right, LIVE_NO_TIMER},
    Obstacle{"HasAQueueAtAnOddPlace", [] { *canon_ram(CANON_GUI_TIMERS) += 1; }, queue_is_right, LIVE_NO_TIMER},
    Obstacle{"IsFreeMoreOftenThanCanonHasThem", [] { canon.spare = 31; }, many_timers_are_free, LIVE_NO_TIMER},
    Obstacle{"IsFreeOnlyForCanon", [] { canon.spare = 8; }, many_timers_are_free, LIVE_FEW_TIMERS},
    Obstacle{"IsNotFree", [] { canon.spare = 0; }, many_timers_are_free, LIVE_FEW_TIMERS}), CaseName{});
INSTANTIATE_TEST_SUITE_P(Table, RequestWithObstacle, Values(
    Obstacle{"HasOneDialogLess", [] { canon_has_dialogs(CANON_DIALOG_COUNT - 1); }, count_is_right, LIVE_NO_TABLE},
    Obstacle{"HasOneDialogMore", [] { canon_has_dialogs(CANON_DIALOG_COUNT + 1); }, count_is_right, LIVE_NO_TABLE},
    Obstacle{"IsEmpty", [] { canon_has_dialogs(0); }, count_is_right, LIVE_NO_TABLE},
    Obstacle{"IsNotThereYet", [] { table_word() = 0; }, table_is_right, LIVE_NO_TABLE},
    Obstacle{"IsAnotherOne", [] { table_word() = OTHER_TABLE; }, table_is_right, LIVE_NO_TABLE}), CaseName{});

TEST_P(RequestWithObstacle, IsNotMade)
{
    pass(3 * LONG_PAUSE);

    EXPECT_EQ(shown(), "nothing");
    EXPECT_EQ(state.refused, GetParam().why);
    EXPECT_EQ(state.posted, state.served);
    EXPECT_EQ(wish.written, 0u);
}

TEST_P(RequestWithObstacle, IsMadeWhenAllIsRightAgain)
{
    pass(3 * LONG_PAUSE);

    GetParam().goes();
    pass(LONG_PAUSE + SOON);

    EXPECT_EQ(shown(), "5 on the rear screen");
    EXPECT_EQ(state.refused, LIVE_FINE);
}

// These come and go often, so the pause is half a second.
TEST_F(LiveDialog, ComesSoonAfterTimersAreFreeAgain)
{
    canon.spare = 8;
    pass(1000);

    canon.spare = 9;
    pass(FEW_PAUSE + SOON);

    EXPECT_EQ(shown(), "5 on the rear screen");
}

TEST_F(LiveDialog, ComesWhenAllTimersAreFree)
{
    canon.spare = 30;

    pass(1);

    EXPECT_EQ(shown(), "5 on the rear screen");
}

// ---- Canon takes the timer and does not call ----

TEST_F(LiveDialog, RequestIsGivenUpAfterFiveSeconds)
{
    pass_without_canon(LONG_PAUSE);
    EXPECT_NE(state.refused, LIVE_LOST);

    pass_without_canon(1);
    EXPECT_EQ(state.refused, LIVE_LOST);
}

TEST_F(LiveDialog, CallInTheLastTickCounts)
{
    pass_without_canon(LONG_PAUSE);

    canon_timers();

    EXPECT_EQ(shown(), "5 on the rear screen");
}

TEST_F(LiveDialog, NewRequestComesFiveSecondsAfterALostOne)
{
    pass_without_canon(1 + LONG_PAUSE);

    pass_without_canon(LONG_PAUSE - 1);
    EXPECT_EQ(canon_timers_wait(), 1u);

    pass_without_canon(SOON);
    EXPECT_EQ(canon_timers_wait(), 2u);
}

TEST_F(LiveDialog, LateCallForALostRequestDoesNothing)
{
    pass_without_canon(1 + 2 * LONG_PAUSE + SOON);

    canon_timers();

    EXPECT_EQ(shown(), "5 on the rear screen");
    EXPECT_EQ(state.made, 1u);
}

TEST_F(LiveDialog, CanonThatNeverCallsGetsOneTimerInTenSeconds)
{
    pass_without_canon(5 * 2 * LONG_PAUSE);

    EXPECT_LE(canon_timers_wait(), 6u);
}

TEST_F(LiveDialog, ComesWhenCanonCallsAgain)
{
    pass_without_canon(5 * 2 * LONG_PAUSE);

    pass(LONG_PAUSE + SHORT_PAUSE);

    EXPECT_EQ(shown(), "5 on the rear screen");
}

TEST_F(LiveDialog, CallThatHasBegunIsNeverGivenUp)
{
    pass_without_canon(1);
    const uint32_t request = state.posted;
    state.begun = request;

    pass_without_canon(3 * LONG_PAUSE);

    EXPECT_EQ(state.posted, request);
    EXPECT_NE(state.refused, LIVE_LOST);
}

TEST_F(LiveDialog, TimerThatCanonTakesBackMakesNoDialog)
{
    pass_without_canon(1);

    canon_timers_cancel();

    EXPECT_EQ(shown(), "nothing");
    EXPECT_EQ(state.why, LIVE_NOT_WANTED);
}

TEST_F(LiveDialog, TimerThatCanonTakesBackIsAskedForAgain)
{
    pass_without_canon(1);
    canon_timers_cancel();

    pass(SHORT_PAUSE + SOON);

    EXPECT_EQ(shown(), "5 on the rear screen");
}

TEST_F(LiveDialog, UnknownRequestThatCanonTakesBackChangesNothing)
{
    pass(1);

    cancelled(0, state.posted + 5);

    EXPECT_EQ(state.served, state.posted);
    EXPECT_EQ(shown(), "5 on the rear screen");
}

// ---- a dialog that goes without us ----

class OpenDialog : public LiveDialog {
protected:
    uint32_t dialog = 0;

    void SetUp() override
    {
        LiveDialog::SetUp();
        pass(SOON);
        dialog = state.dialog;
    }
};

TEST_F(OpenDialog, OneThatCanonHasDeletedDoesNotComeBackAtOnce)
{
    canon_delete(dialog);

    pass(LONG_PAUSE / 2);

    EXPECT_EQ(state.refused, LIVE_GONE);
    EXPECT_EQ(canon_dialogs(), 0u);
}

TEST_F(OpenDialog, OneThatCanonHasDeletedComesBackAfterFiveSeconds)
{
    canon_delete(dialog);

    pass(LONG_PAUSE + SHORT_PAUSE);

    EXPECT_EQ(shown(), "5 on the rear screen");
    EXPECT_EQ(state.made, 2u);
}

TEST_F(OpenDialog, OneOfCanonsAtTheSameAddressIsNotDeleted)
{
    canon_delete(dialog);
    const canon_dialog *canons = canon_new_dialog(100);
    ASSERT_EQ(canons->address, dialog);

    wish.on = false;
    pass(LONG_PAUSE + SHORT_PAUSE);

    EXPECT_EQ(canon_dialog_at(dialog), canons);
    EXPECT_EQ(state.dialog, 0u);
    canon_delete(dialog);
}

TEST_F(OpenDialog, OneWithAnotherNumberIsNotDeleted)
{
    *canon_ram(dialog + LIVE_DIALOG_NUMBER) = 100;

    wish.on = false;
    pass(LONG_PAUSE + SHORT_PAUSE);

    EXPECT_NE(canon_dialog_at(dialog), nullptr);
    EXPECT_EQ(state.dialog, 0u);
    canon_delete(dialog);
}

TEST_F(OpenDialog, OneWithAnotherFunctionForItsEventsIsNotDeleted)
{
    *canon_ram(dialog + 0x54) = 1;

    wish.on = false;
    pass(LONG_PAUSE + SHORT_PAUSE);

    EXPECT_NE(canon_dialog_at(dialog), nullptr);
    EXPECT_EQ(state.dialog, 0u);
    canon_delete(dialog);
}

// ---- Canon's events ----

constexpr uint32_t LIVE_VIEW_ENDS = 0x804, DELETE = 0x805;
constexpr uint32_t TAKEN = 0, FOR_CANON = 1;

TEST_F(OpenDialog, OtherEventsAreForCanon)
{
    EXPECT_EQ(event(dialog, 0, 0x806, 0, 0), FOR_CANON);
    EXPECT_EQ(event(dialog, 0, 0x905, 0, dialog), FOR_CANON);

    EXPECT_EQ(shown(), "5 on the rear screen");
}

TEST_F(OpenDialog, EventsOfAnotherDialogAreForCanon)
{
    EXPECT_EQ(event(dialog + 0x100, 0, DELETE, 0, dialog), FOR_CANON);
    EXPECT_EQ(event(0, 0, LIVE_VIEW_ENDS, 0, 0), FOR_CANON);

    EXPECT_EQ(shown(), "5 on the rear screen");
}

TEST_F(OpenDialog, IsDeletedByUsWhenCanonAsksForItsEnd)
{
    EXPECT_EQ(event(dialog, 0, DELETE, 0, dialog), TAKEN);

    EXPECT_EQ(shown(), "nothing");
}

TEST_F(OpenDialog, GoesTooWhenCanonAsksForTheEndOfAnotherOne)
{
    EXPECT_EQ(event(dialog, 0, DELETE, 0, dialog + 0x100), FOR_CANON);

    EXPECT_EQ(shown(), "nothing");
}

TEST_F(OpenDialog, ComesBackAfterCanonHasAskedForItsEnd)
{
    event(dialog, 0, DELETE, 0, dialog);

    pass(SHORT_PAUSE + SOON);

    EXPECT_EQ(shown(), "5 on the rear screen");
}

// Canon deletes it itself, after our answer.
TEST_F(OpenDialog, IsLeftToCanonWhenTheLiveViewEnds)
{
    EXPECT_EQ(event(dialog, 0, LIVE_VIEW_ENDS, 0, 0), FOR_CANON);

    EXPECT_EQ(state.dialog, 0u);
    EXPECT_NE(canon_dialog_at(dialog), nullptr);
    canon_delete(dialog);
}

TEST_F(OpenDialog, ComesBackAfterTheLiveView)
{
    event(dialog, 0, LIVE_VIEW_ENDS, 0, 0);
    canon_delete(dialog);

    pass(SHORT_PAUSE + SOON);

    EXPECT_EQ(shown(), "5 on the rear screen");
}

// ---- the table changes while the dialog is open ----

// With an unknown number on the screen a change of the language stops the camera.
TEST_F(OpenDialog, StaysWhenCanonWritesItsOwnTableAgain)
{
    table_word() = CANON_DIALOGS;

    pass_without_canon(1);

    EXPECT_TRUE(cine_live_table_is_active());
    EXPECT_EQ(shown(), "5 on the rear screen");
    EXPECT_EQ(state.made, 1u);
}

TEST_F(OpenDialog, GoesAtOnceWhenAnotherTableComes)
{
    table_word() = OTHER_TABLE;

    pass(SOON);

    EXPECT_EQ(shown(), "nothing");
    EXPECT_EQ(table_word(), OTHER_TABLE);
}

TEST_F(OpenDialog, StaysAwayWhileAnotherTableIsThere)
{
    table_word() = OTHER_TABLE;

    pass(3 * LONG_PAUSE);

    EXPECT_EQ(shown(), "nothing");
    EXPECT_EQ(table_word(), OTHER_TABLE);
}

TEST_F(OpenDialog, ComesBackWithCanonsTable)
{
    table_word() = OTHER_TABLE;
    pass(3 * LONG_PAUSE);

    table_word() = CANON_DIALOGS;
    pass(LONG_PAUSE + SHORT_PAUSE);

    EXPECT_EQ(shown(), "5 on the rear screen");
}

// ---- where the live picture is free for a dialog ----

struct Display {
    const char *name;
    uint32_t in_use, asked;
    bool free;
};

class PictureOnDisplay : public CanonTest, public WithParamInterface<Display> {};

INSTANTIATE_TEST_SUITE_P(Is, PictureOnDisplay, Values(
    Display{"RearInUse", 0, 0, true}, Display{"FinderNotInUse", 0, 1, false}, Display{"FinderInUse", 1, 1, true},
    Display{"RearNotInUse", 1, 0, false}, Display{"ThirdDisplayInUse", 2, 0, false}), CaseName{});

TEST_P(PictureOnDisplay, IsFreeOnTheOneInUse)
{
    *canon_ram(CANON_GUI_DISPLAY) = GetParam().in_use;

    EXPECT_EQ(cine_live_dialog_picture_is_free(GetParam().asked), GetParam().free);
}

struct Screen {
    const char *name;
    uint32_t address, value;
    bool free;
};

class PictureUnderAScreen : public CanonTest, public WithParamInterface<Screen> {};

INSTANTIATE_TEST_SUITE_P(Is, PictureUnderAScreen, Values(
    Screen{"Menu", CINE_GUI_MODE, CANON_GUI_MODE_IS_MENU, false}, Screen{"Playback", CINE_GUI_MODE, 1, false},
    Screen{"NoLiveView", CANON_LIVE_VIEW_DIALOG, 0, false}, Screen{"QuickControl", CINE_OVER, 3, false},
    Screen{"Message", CINE_OVER, 61, false}, Screen{"AnythingElse", CINE_OVER, 60, true}), CaseName{});

TEST_P(PictureUnderAScreen, IsFreeOnlyWithoutOneThatWeKnow)
{
    *canon_ram(GetParam().address) = GetParam().value;

    EXPECT_EQ(cine_live_dialog_picture_is_free(0), GetParam().free);
}

// ---- the dials ----

struct Dial {
    const char *name;
    uint32_t event, direction;
};

class DialEvent : public testing::TestWithParam<Dial> {};

INSTANTIATE_TEST_SUITE_P(Of, DialEvent, Values(
    Dial{"RearDialForward", 0x81C, LIVE_DIAL_FORWARD}, Dial{"RearDialBack", 0x81D, LIVE_DIAL_BACK},
    Dial{"UnusedForward", 0x81E, LIVE_DIAL_FORWARD}, Dial{"UnusedBack", 0x81F, LIVE_DIAL_BACK},
    Dial{"TopDialForward", 0x820, LIVE_DIAL_FORWARD}, Dial{"TopDialBack", 0x821, LIVE_DIAL_BACK},
    Dial{"MainDialBack", 0x824, LIVE_DIAL_BACK}, Dial{"MainDialForward", 0x825, LIVE_DIAL_FORWARD},
    Dial{"BeforeTheFirst", 0x81B, LIVE_DIAL_NONE}, Dial{"BetweenTwoDials", 0x822, LIVE_DIAL_NONE},
    Dial{"BetweenTwoDialsOdd", 0x823, LIVE_DIAL_NONE}, Dial{"BehindTheLast", 0x826, LIVE_DIAL_NONE},
    Dial{"NoEvent", 0, LIVE_DIAL_NONE}), CaseName{});

TEST_P(DialEvent, SaysWhichWayItWasTurned)
{
    EXPECT_EQ(live_dial_direction(GetParam().event), GetParam().direction);
}
