// The run of the two Cine self-tests: one row after the other, what a row says, what ends the test, the log, and the result on
// the screen. Here the rows do nothing but say something. What the real ones do is in test_cine_selftest.cc.
// How to run it: README.md
// FROM: door_cine_selftest_run.c door_cine_testkit.c door_cine_testkit_card.c door_cine_testkit_buttons.c
#include "fake_testkit_camera.h"

extern "C" {
#include "cine_menu_hooks.h"
#include "cine_selftest.h"
}

using testing::AllOf;
using testing::Ge;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Le;
using testing::StartsWith;
using testing::StrEq;
using testing::Values;
using testing::WithParamInterface;

// What cine_selftest.c and the driver do for a run.
static int put_back;           // so often everything was switched off
static int settings_restored;  // and so often the settings were put back
static uint32_t menu_entry = 1, menu_row = 1;  // what was wanted last
static uint32_t settings_sum;  // over all settings of the page Cine
static int pages_are_back = 1;

extern "C" {
struct cine_waveform_state cine_waveform_state;
volatile uint32_t cine_position[CINE_MOVES_NOT];
void cine_selftest_all_restore(void) { ++put_back; }
void cine_selftest_settings_restore(void) { ++settings_restored; }
uint32_t cine_selftest_settings_sum(void) { return settings_sum; }
int cine_selftest_all_pages_restore(void) { return pages_are_back; }
void cine_menu_want(uint32_t entry, uint32_t row)
{
    menu_entry = entry;
    menu_row = row;
}
uint32_t cine_waveform_stack_left(void) { return 4000; }
}

// ---- what a row says ----

class RowSays : public CheckTest {};

TEST_F(RowSays, FirstReasonCounts)
{
    cine_selftest_bad("Page %d: no diagram.", 1);
    cine_selftest_bad("Page %d: no diagram.", 2);

    EXPECT_EQ(cine_selftest.verdict, CINE_ROW_BAD);
    EXPECT_STREQ(cine_selftest.why, "Page 1: no diagram.");
}

TEST_F(RowSays, BadCountsMoreThanNotChecked)
{
    cine_selftest_not_checked("The card is too slow.");
    cine_selftest_bad("The diagram stays.");

    EXPECT_EQ(cine_selftest.verdict, CINE_ROW_BAD);
    EXPECT_STREQ(cine_selftest.why, "The diagram stays.");
}

TEST_F(RowSays, NotCheckedDoesNotReplaceBad)
{
    cine_selftest_bad("The diagram stays.");
    cine_selftest_not_checked("The card is too slow.");

    EXPECT_EQ(cine_selftest.verdict, CINE_ROW_BAD);
    EXPECT_STREQ(cine_selftest.why, "The diagram stays.");
}

TEST_F(RowSays, NothingCountsAfterTheEnd)
{
    cine_selftest.ended = "A button was pressed.";

    cine_selftest_bad("The diagram stays.");

    EXPECT_EQ(cine_selftest.verdict, CINE_ROW_GOOD);
}

TEST_F(RowSays, BothAnswerZeroForTheRowToReturn)
{
    EXPECT_EQ(cine_selftest_not_checked("The card is too slow."), 0);
    EXPECT_EQ(cine_selftest_bad("The diagram stays."), 0);
}

TEST_F(RowSays, LongReasonIsCut)
{
    cine_selftest_bad("%s", std::string(200, 'x').c_str());

    EXPECT_EQ(cine_selftest.why, std::string(sizeof(cine_selftest.why) - 1, 'x'));
}

// ---- what ends the whole test ----

struct End {
    const char *name;
    int user_key;
    uint32_t error;
    uint32_t heat;
    int still;
    const char *reason;
};
class EndReason : public testing::TestWithParam<End> {};

INSTANTIATE_TEST_SUITE_P(Of, EndReason, Values(
    End{"AButton", 1, 0, 0, 0, "A button was pressed."}, End{"AnError", 0, 1, 0, 0, "Canon reports an error."},
    End{"Heat", 0, 0, 1, 0, "The camera is too warm."}, End{"AStillPicture", 0, 0, 0, 1, "The live view stands still."},
    End{"AButtonAndMore", 1, 1, 1, 1, "A button was pressed."}), CaseName{});

TEST_P(EndReason, SaysWhatItWas)
{
    const End &end = GetParam();

    EXPECT_THAT(cine_selftest_end_reason(end.user_key, end.error, end.heat, end.still), StrEq(end.reason));
}

TEST(EndReasonOfNothing, IsNone) { EXPECT_EQ(cine_selftest_end_reason(0, 0, 0, 0), nullptr); }

class RunStep : public CheckTest {
protected:
    // The live view with the unit, and a new picture in each step.
    void pictures_come()
    {
        camera.unit_open = true;
        cine_waveform_state.pictures = 1000;
        clock.passes = [](int) { ++cine_waveform_state.pictures; };
    }
    void pictures_stop() { clock.passes = [](int) {}; }
};

TEST_F(RunStep, GoesOnWhenNothingHappens)
{
    const int before = clock.now;

    EXPECT_EQ(cine_selftest_tick("Waveform"), 1);

    EXPECT_EQ(clock.now - before, 50);
    EXPECT_EQ(cine_selftest.ended, nullptr);
}

TEST_F(RunStep, EndsTheTestWhenTheCameraIsTooWarm)
{
    canon.words[CINE_HEAT] = 1;

    EXPECT_EQ(cine_selftest_tick("Waveform"), 0);

    EXPECT_THAT(cine_selftest.ended, StrEq("The camera is too warm."));
    EXPECT_EQ(cine_selftest.verdict, CINE_ROW_GOOD);
}

TEST_F(RunStep, EndStaysWhenItsReasonIsGone)
{
    canon.words[CINE_HEAT] = 1;
    cine_selftest_tick("Waveform");
    canon.words[CINE_HEAT] = 0;

    EXPECT_EQ(cine_selftest_tick("Waveform"), 0);

    EXPECT_THAT(cine_selftest.ended, StrEq("The camera is too warm."));
}

TEST_F(RunStep, LiveViewThatStandsStillForFiveSecondsIsBad)
{
    pictures_come();
    cine_selftest_pause(1000, "Waveform");
    pictures_stop();
    const int before = clock.now;

    cine_selftest_pause(10000, "Waveform");

    EXPECT_THAT(clock.now - before, AllOf(Ge(5000), Le(5200)));
    EXPECT_EQ(cine_selftest.verdict, CINE_ROW_BAD);
    EXPECT_STREQ(cine_selftest.why, "The live view stands still.");
}

class NoPictureNeeded : public RunStep, public WithParamInterface<Situation> {};

INSTANTIATE_TEST_SUITE_P(With, NoPictureNeeded, Values(
    Situation{"AClosedUnit", [](CheckCamera &camera) { camera.unit_open = false; }},
    Situation{"NoLiveView", [](CheckCamera &) { lv = 0; }},
    Situation{"CanonsMenu", [](CheckCamera &) { gui_mode = GUIMODE_MENU; }}), CaseName{});

TEST_P(NoPictureNeeded, TheTestGoesOn)
{
    pictures_come();
    cine_selftest_pause(1000, "Waveform");
    pictures_stop();
    GetParam().comes(camera);

    cine_selftest_pause(10000, "Waveform");

    EXPECT_EQ(cine_selftest.ended, nullptr);
}

// ---- somebody at the viewfinder ----

class DisplayChange : public CheckTest {
protected:
    void SetUp() override
    {
        cine_selftest.moved_at = clock.now;
        canon.words[CINE_DISPLAY] = 1;
    }
};

TEST_F(DisplayChange, DisturbsTheRow)
{
    cine_selftest_pause(4000, "Waveform");

    EXPECT_EQ(cine_selftest.disturbed, 1);
}

TEST_F(DisplayChange, RightAfterAChangeOfTheTestItselfDoesNotCount)
{
    cine_selftest_pause(3000, "Waveform");

    EXPECT_EQ(cine_selftest.disturbed, 0);
}

// ---- waiting ----

class RunWait : public CheckTest {
protected:
    static int two_seconds_later(void) { return the_camera().clock.now >= 12000; }  // the clock begins at 10000
};

TEST_F(RunWait, EndsWithWhatItWaitsFor)
{
    EXPECT_EQ(cine_selftest_wait_until(two_seconds_later, 5000, "Waveform"), 1);

    EXPECT_EQ(clock.now, 12000);
}

TEST_F(RunWait, GivesUpAfterItsTime)
{
    EXPECT_EQ(cine_selftest_wait_until(two_seconds_later, 1000, "Waveform"), 0);

    EXPECT_THAT(clock.now, AllOf(Ge(11000), Le(11100)));
}

TEST_F(RunWait, EndsWithTheTest)
{
    canon.words[CINE_ERROR] = 1;

    EXPECT_EQ(cine_selftest_wait_until(two_seconds_later, 5000, "Waveform"), 0);

    EXPECT_EQ(clock.now, 10050);
}

TEST_F(RunWait, HintOfAClipStandsBelowThePicture)
{
    RECORDING = 1;
    cine_selftest_clip_hint_set("Long clip 1:00");

    cine_selftest_pause(1000, "Waveform");

    EXPECT_THAT(screen.lines[Screen::SMALL], StartsWith("Long clip 1:00"));
}

// ---- once more, or the next row? ----

struct Try {
    const char *name;
    int verdict;
    int disturbed;
    int asked;
    int seconds;
    int tries;
    int proven_before;
    int next;
};
class NextAfter : public testing::TestWithParam<Try> {};

constexpr int GOOD = CINE_ROW_GOOD, BAD = CINE_ROW_BAD, NOT_CHECKED = CINE_ROW_NOT_CHECKED;

INSTANTIATE_TEST_SUITE_P(Row, NextAfter, Values(
    // name, verdict, disturbed, asked, seconds, tries, proven before
    Try{"Good", GOOD, 0, 0, 10, 1, 0, CINE_NEXT_ROW},
    Try{"BadForTheFirstTime", BAD, 0, 0, 10, 1, 0, CINE_ONCE_MORE},
    Try{"BadTwice", BAD, 0, 0, 10, 2, 1, CINE_NEXT_ROW_PROVEN},
    Try{"BadTwiceButDisturbed", BAD, 1, 0, 10, 2, 1, CINE_ONCE_MORE},
    Try{"NeverAClearAnswer", BAD, 1, 0, 10, 3, 0, CINE_NEXT_ROW_UNDECIDED},
    Try{"NotChecked", NOT_CHECKED, 0, 0, 10, 1, 0, CINE_ONCE_MORE},
    Try{"NotCheckedTwice", NOT_CHECKED, 0, 0, 10, 2, 0, CINE_NEXT_ROW},
    Try{"NotCheckedAfterTheUserWasAsked", NOT_CHECKED, 0, 1, 10, 1, 0, CINE_NEXT_ROW},
    Try{"NotCheckedIn40Seconds", NOT_CHECKED, 0, 0, 40, 1, 0, CINE_ONCE_MORE},
    Try{"NotCheckedAndLonger", NOT_CHECKED, 0, 0, 41, 1, 0, CINE_NEXT_ROW},
    Try{"NotCheckedAfterItWasBad", NOT_CHECKED, 0, 0, 10, 2, 1, CINE_ONCE_MORE},
    Try{"BadIn299Seconds", BAD, 0, 0, 299, 1, 0, CINE_ONCE_MORE},
    Try{"BadAndLonger", BAD, 0, 0, 300, 1, 0, CINE_NEXT_ROW}), CaseName{});

TEST_P(NextAfter, IsDecidedByProofs)
{
    struct cine_selftest row = {};
    row.verdict = GetParam().verdict;
    row.disturbed = GetParam().disturbed;
    row.asked = GetParam().asked;

    EXPECT_EQ(cine_selftest_next_decide(&row, GetParam().seconds, GetParam().tries, GetParam().proven_before), GetParam().next);
}

TEST(NextAfterTheEnd, NothingIsDoneOnceMore)
{
    struct cine_selftest row = {};
    row.verdict = BAD;
    row.ended = "A button was pressed.";

    EXPECT_EQ(cine_selftest_next_decide(&row, 10, 1, 0), CINE_NEXT_ROW);
}

// ---- a whole run ----

static int tries_of_second;
static std::function<void(int number)> second;

static void first_row(int) {}
static void second_row(int) { second(++tries_of_second); }

static const struct cine_selftest_row two_rows[] = {{"First", first_row, 0, 20}, {"Second", second_row, 0, 25}};

class WholeRun : public CheckTest {
protected:
    void SetUp() override { second = [](int) {}; }

    void run() { cine_selftest_run("Cine self-test", "LOG.TXT", "About it.", two_rows, 2); }
    std::string log() const { return card.text("LOG.TXT"); }
    int result_color() const { return screen.fonts.at(Screen::TEXT) - FONT_LARGE; }
    std::string last_line() const { return screen.lines.at(Screen::LAST); }
};

TEST(RunMinutes, AreRoundedUp)
{
    const struct cine_selftest_row rows[] = {{"First", first_row, 0, 60}, {"Second", first_row, 0, 1}};

    EXPECT_EQ(cine_selftest_minutes(rows, 1), 1);
    EXPECT_EQ(cine_selftest_minutes(rows, 2), 2);
}

TEST_F(WholeRun, BeginsWithWhatItIsAndHowLongItTakes)
{
    std::string title;
    clock.after(4000, [&] { title = screen.lines[Screen::TITLE]; });

    run();

    EXPECT_THAT(title, StartsWith("Cine self-test: 1 minutes"));
    EXPECT_EQ(screen.said.front(), "About it.");
}

TEST_F(WholeRun, RowSaysItsNumberAndTheTimeThatIsLeft)
{
    std::string title;
    std::string left;
    second = [&](int) {
        cine_selftest_pause(1000, "Working");
        title = screen.lines[Screen::TITLE];
        left = screen.lines[Screen::LAST];
    };

    run();

    EXPECT_THAT(title, StartsWith("2 of 2: Second"));
    EXPECT_THAT(left, StartsWith("0:25 left. Any button stops the test"));
}

TEST_F(WholeRun, AllRowsGoodIsAGoodResult)
{
    run();

    EXPECT_THAT(log(), HasSubstr("\n1 First: good, 0 s\n"));
    EXPECT_THAT(log(), HasSubstr("\n2 Second: good, 0 s\n"));
    EXPECT_THAT(log(), HasSubstr("\nGOOD: 2 good, 0 bad, 0 not checked\n"));
    EXPECT_THAT(screen.lines[Screen::TITLE], StartsWith("Cine self-test: GOOD"));
    EXPECT_THAT(last_line(), StartsWith("The log is on the card."));
    EXPECT_EQ(result_color(), COLOR_GREEN1);
}

TEST_F(WholeRun, BadTwiceIsABadResultWithTheNumberOfTheRow)
{
    second = [](int number) { cine_selftest_bad("Fault %d.", number); };

    run();

    EXPECT_EQ(tries_of_second, 2);
    EXPECT_THAT(log(), HasSubstr("\n2 Second: BAD, Fault 1., 0 s\n"));
    EXPECT_THAT(log(), HasSubstr("\nNOT GOOD: 1 good, 1 bad, 0 not checked\n"));
    EXPECT_THAT(last_line(), StartsWith("Bad: 2. The log is on the card"));
    EXPECT_EQ(result_color(), COLOR_RED);
}

TEST_F(WholeRun, BadOnceIsGoodWhenItWorksThen)
{
    second = [](int number) { number == 1 ? cine_selftest_bad("Fault.") : 0; };

    run();

    EXPECT_THAT(log(), HasSubstr("  Fault. Once more\n"));
    EXPECT_THAT(log(), HasSubstr("\nGOOD: 2 good, 0 bad, 0 not checked\n"));
}

TEST_F(WholeRun, BadOnceAndThenUnseenIsNotChecked)
{
    second = [](int number) { number == 1 ? cine_selftest_bad("Fault.") : cine_selftest_not_checked("Covered."); };

    run();

    EXPECT_EQ(tries_of_second, 3);
    EXPECT_THAT(log(), HasSubstr("\n2 Second: not checked, Only once: Fault., 0 s\n"));
    EXPECT_THAT(log(), HasSubstr("\nGOOD: 1 good, 0 bad, 1 not checked\n"));
}

TEST_F(WholeRun, SomebodyAtTheViewfinderIsNoProof)
{
    second = [this](int number) {
        canon.words[CINE_DISPLAY] = number % 2;
        cine_selftest_pause(4000, "Working");
        cine_selftest_bad("Fault.");
    };

    run();

    EXPECT_THAT(log(), HasSubstr("Once more, because the display has changed\n"));
    EXPECT_THAT(log(), HasSubstr("2 Second: not checked, The display changes. Is something at the viewfinder?"));
}

TEST_F(WholeRun, EverythingIsSwitchedOffAfterARowThatWasNotGood)
{
    second = [](int) { cine_selftest_not_checked("Covered."); };

    run();

    EXPECT_EQ(put_back, 3);  // after both tries, and at the end
}

TEST_F(WholeRun, SettingsArePutBackAfterEachTry)
{
    second = [](int number) { number == 1 ? cine_selftest_bad("Fault.") : 0; };

    run();

    EXPECT_EQ(settings_restored, 3);  // one try of the first row, two of the second
}

TEST_F(WholeRun, EntryAndRowOfThePageAreOffMeanwhile)
{
    uint32_t entry = 1;
    uint32_t row = 1;
    second = [&](int) {
        entry = menu_entry;
        row = menu_row;
    };

    run();

    EXPECT_EQ(entry, 0u);
    EXPECT_EQ(row, 0u);
}

// After a freeze the log on the card says how far the test came.
TEST_F(WholeRun, LogIsOnTheCardBeforeEachRow)
{
    std::string during_the_row;
    second = [&](int) { during_the_row = log(); };

    run();

    EXPECT_THAT(during_the_row, testing::EndsWith("1 First: good, 0 s\nnext: Second\n"));
}

TEST_F(WholeRun, WithoutTheConditionsNothingIsTested)
{
    const struct cine_selftest_row rows[] = {
        {"Conditions", [](int) { cine_selftest_not_checked("Switch to movie mode first."); }, 0, 2}, {"Second", second_row, 0, 25}};

    cine_selftest_run("Cine self-test", "LOG.TXT", "About it.", rows, 2);

    EXPECT_EQ(tries_of_second, 0);
    EXPECT_THAT(log(), HasSubstr("\n2 Second: not checked, Switch to movie mode first., 0 s\n"));
    EXPECT_THAT(log(), HasSubstr("\nSTOPPED: 0 good, 0 bad, 2 not checked\n"));
    EXPECT_THAT(last_line(), StartsWith("Switch to movie mode first."));
    EXPECT_EQ(result_color(), COLOR_WHITE);
}

TEST_F(WholeRun, ButtonOfTheUserStopsIt)
{
    clock.after(6000, [] { cine_testkit_key_take(CINE_KEY_PLAY); });
    second = [](int) { cine_selftest_pause(20000, "Working"); };

    run();

    EXPECT_THAT(log(), HasSubstr("\n2 Second: not checked, A button was pressed., "));
    EXPECT_THAT(log(), HasSubstr("\nSTOPPED: 1 good, 0 bad, 1 not checked\n"));
}

TEST_F(WholeRun, LiveViewThatStandsStillMakesItsRowBad)
{
    camera.unit_open = true;
    cine_waveform_state.pictures = 1000;
    second = [](int) { cine_selftest_pause(20000, "Working"); };

    run();

    EXPECT_THAT(log(), HasSubstr("\n2 Second: BAD, The live view stands still., "));
    EXPECT_THAT(log(), HasSubstr("\nNOT GOOD: "));
    EXPECT_EQ(result_color(), COLOR_RED);
}

struct Leftover {
    const char *name;
    void (*happens)(void);
    const char *last_line;
};
class RunLeavesSomething : public WholeRun, public WithParamInterface<Leftover> {};

INSTANTIATE_TEST_SUITE_P(Behind, RunLeavesSomething, Values(
    Leftover{"ASetting", [] { settings_sum = 1; }, "The settings are not back."},
    Leftover{"APageOfInfo", [] { pages_are_back = 0; }, "The settings are not back."},
    Leftover{"MapsFromTheWrongCore", [] { ++cine_waveform_state.elsewhere; }, "It ran on the wrong core."}), CaseName{});

TEST_P(RunLeavesSomething, IsNotGoodThoughAllRowsAre)
{
    second = [](int) { GetParam().happens(); };

    run();

    EXPECT_THAT(log(), HasSubstr("\nNOT GOOD: 2 good, 0 bad, 0 not checked\n"));
    EXPECT_THAT(last_line(), StartsWith(GetParam().last_line));
    EXPECT_EQ(result_color(), COLOR_RED);
}

TEST_F(WholeRun, WhatWasSoBeforeIsNoLeftover)
{
    settings_sum = 5;
    cine_waveform_state.elsewhere = 5;

    run();

    EXPECT_THAT(log(), HasSubstr("\nGOOD: 2 good, 0 bad, 0 not checked\n"));
    EXPECT_EQ(result_color(), COLOR_GREEN1);
}

TEST_F(WholeRun, CardThatTakesNoLogIsSaid)
{
    card.refuses = true;

    run();

    EXPECT_THAT(last_line(), StartsWith("The card took no log."));
}

TEST_F(WholeRun, ResultStandsForAMinute)
{
    int rows_done = 0;
    second = [&](int) { rows_done = clock.now; };

    run();

    EXPECT_THAT(clock.now - rows_done, AllOf(Ge(60000), Le(61000)));
}

TEST_F(WholeRun, ButtonTakesTheResultAway)
{
    int rows_done = 0;
    second = [&](int) {
        rows_done = clock.now;
        clock.after(7000, [] { cine_testkit_key_take(CINE_KEY_PLAY); });
    };

    run();

    EXPECT_THAT(clock.now - rows_done, AllOf(Ge(7000), Le(7200)));
}

// A button that was meant for the last row must not take the result away unread.
TEST_F(WholeRun, ResultStandsForFiveSecondsAtLeast)
{
    int rows_done = 0;
    second = [&](int) {
        rows_done = clock.now;
        clock.after(1000, [] { cine_testkit_key_take(CINE_KEY_PLAY); });
    };

    run();

    EXPECT_THAT(clock.now - rows_done, AllOf(Ge(5000), Le(5400)));
}

TEST_F(WholeRun, NothingRunsWhileTheMemoryCheckDoes)
{
    cine_testkit_running = 1;

    run();

    EXPECT_EQ(tries_of_second, 0);
    EXPECT_THAT(card.files, IsEmpty());
}

TEST_F(WholeRun, DiagramsStandAtTheirUsualPlace)
{
    cine_position[CINE_MOVES_WAVEFORM] = cine_position[CINE_MOVES_VECTOR] = 77;

    run();

    EXPECT_EQ(cine_position[CINE_MOVES_WAVEFORM], 0u);
    EXPECT_EQ(cine_position[CINE_MOVES_VECTOR], 0u);
}
