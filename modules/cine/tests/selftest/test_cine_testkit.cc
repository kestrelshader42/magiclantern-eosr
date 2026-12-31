// What the Memory Check and the Cine self-tests share: large text over the live picture, a task of their own, the stop of the live
// view, and how a test begins and ends without leaving a trace on the page Cine.
// How to run it: README.md
// FROM: door_cine_testkit.c door_cine_testkit_card.c door_cine_testkit_buttons.c
#include "fake_testkit_camera.h"

using testing::ElementsAre;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::StartsWith;
using testing::StrEq;
using testing::Values;
using testing::WithParamInterface;

extern "C" void door_use_stack(int bytes);

constexpr int STACK_BYTES = 0x2000;

// ---- large text ----

class CheckText : public CheckTest {};

TEST_F(CheckText, TitleAndTextStandOverTheLivePicture)
{
    cine_testkit_text_draw(COLOR_RED, "Title", "What to do");

    EXPECT_THAT(screen.lines[Screen::TITLE], StartsWith("Title"));
    EXPECT_THAT(screen.lines[Screen::TEXT], StartsWith("What to do"));
    EXPECT_EQ(screen.fonts[Screen::TEXT], FONT_LARGE + COLOR_RED);
}

// The blanks wipe the end of the text before, which can be longer.
TEST_F(CheckText, EachLineEndsWithBlanks)
{
    cine_testkit_text_draw(COLOR_WHITE, "Title", "Text");

    EXPECT_EQ(screen.lines[Screen::TITLE], "Title   ");
    EXPECT_EQ(screen.lines[Screen::TEXT], "Text   ");
}

TEST_F(CheckText, LongTextGoesOnInTheNextLineBetweenTwoWords)
{
    cine_testkit_text_draw(COLOR_WHITE, "Title", "One two three four five six seven eight nine ten eleven");

    EXPECT_EQ(screen.lines[Screen::TEXT], "One two three four five six seven eight   ");
    EXPECT_EQ(screen.lines[Screen::LAST], "nine ten eleven   ");
}

TEST_F(CheckText, FortyTwoLettersFitIntoOneLine)
{
    cine_testkit_text_draw(COLOR_WHITE, "Title", "One two three four five six seven eight ni");

    EXPECT_EQ(screen.lines[Screen::TEXT], "One two three four five six seven eight ni   ");
    EXPECT_EQ(screen.lines.count(Screen::LAST), 0u);
}

class NoPlaceForText : public CheckText, public WithParamInterface<Situation> {
protected:
    void SetUp() override { GetParam().comes(camera); }
};

INSTANTIATE_TEST_SUITE_P(In, NoPlaceForText, Values(
    Situation{"NoLiveView", [](CheckCamera &) { lv = 0; }}, Situation{"CanonsMenu", [](CheckCamera &) { gui_mode = GUIMODE_MENU; }},
    Situation{"AClip", [](CheckCamera &) { RECORDING = 1; }}), CaseName{});

TEST_P(NoPlaceForText, NothingIsWritten)
{
    cine_testkit_text_draw(COLOR_WHITE, "Title", "Text");

    EXPECT_THAT(screen.lines, IsEmpty());
}

TEST_P(NoPlaceForText, OnlyARequestForAButtonIsWritten)
{
    cine_testkit_key_policy_set(CINE_KEYS_ASKED);

    cine_testkit_text_draw(COLOR_WHITE, "Title", "Please press MENU");

    EXPECT_THAT(screen.said, ElementsAre("Please press MENU"));
}

TEST_F(CheckText, SmallTextStandsBelowThePictureOfAClip)
{
    RECORDING = 1;

    cine_testkit_small_text_draw("Clip 3:20");

    EXPECT_THAT(screen.lines[Screen::SMALL], StartsWith("Clip 3:20"));
    EXPECT_EQ(screen.fonts[Screen::SMALL], FONT_MED + COLOR_WHITE);
}

TEST_F(CheckText, SmallTextNeedsTheLiveView)
{
    lv = 0;

    cine_testkit_small_text_draw("Clip 3:20");

    EXPECT_THAT(screen.lines, IsEmpty());
}

TEST_F(CheckText, SmallTextIsNotWrittenOverCanonsMenu)
{
    gui_mode = GUIMODE_MENU;

    cine_testkit_small_text_draw("Clip 3:20");

    EXPECT_THAT(screen.lines, IsEmpty());
}

// ---- waiting ----

static int button_was_pressed(void) { return cine_testkit_user_key_read(); }

class CheckWait : public CheckTest {
protected:
    void SetUp() override { cine_testkit_running = 1; }
};

TEST_F(CheckWait, EndsWithWhatItWaitsFor)
{
    const int before = clock.now;
    clock.after(300, [] { cine_testkit_key_take(CINE_KEY_PLAY); });

    EXPECT_EQ(cine_testkit_wait_until(button_was_pressed, 5000, "Title", "Waiting"), 1);

    EXPECT_EQ(clock.now - before, 300);
    EXPECT_THAT(screen.said, ElementsAre("Waiting"));
}

TEST_F(CheckWait, GivesUpAfterItsTime)
{
    const int before = clock.now;

    EXPECT_EQ(cine_testkit_wait_until(button_was_pressed, 5000, "Title", "Waiting"), 0);

    EXPECT_THAT(clock.now - before, testing::AllOf(testing::Gt(5000), testing::Le(5200)));
}

// ---- the live view ----

TEST_F(CheckTest, PictureOfAMovieIsFree)
{
    EXPECT_NE(cine_testkit_view_is_fine(), 0);
}

class CoveredPicture : public CheckTest, public WithParamInterface<Situation> {};

INSTANTIATE_TEST_SUITE_P(In, CoveredPicture, Values(
    Situation{"PhotoMode", [](CheckCamera &camera) { camera.movie = false; }}, Situation{"NoLiveView", [](CheckCamera &) { lv = 0; }},
    Situation{"CanonsMenu", [](CheckCamera &camera) { camera.idle = false; }}), CaseName{});

TEST_P(CoveredPicture, IsNotFree)
{
    GetParam().comes(camera);

    EXPECT_EQ(cine_testkit_view_is_fine(), 0);
}

class StopOfTheLiveView : public CheckTest {
protected:
    void SetUp() override
    {
        ASSERT_NE(cine_testkit_live_view_stop(), 0);
        ASSERT_EQ(camera.stop_is_done(), 0);
    }

    int done_after(int ms)
    {
        clock.sleep(ms);
        return camera.stop_is_done();
    }
};

TEST_F(StopOfTheLiveView, HasThreeSecondsAtMost)
{
    EXPECT_EQ(camera.stop_ms, 3000);
    EXPECT_EQ(camera.stop_for, "cine check");
}

TEST_F(StopOfTheLiveView, IsDoneWhenItWasOffForHalfASecond)
{
    lv = 0;

    EXPECT_EQ(done_after(0), 0);
    EXPECT_EQ(done_after(490), 0);
    EXPECT_EQ(done_after(20), 1);
}

TEST_F(StopOfTheLiveView, APictureInBetweenStartsTheHalfSecondAnew)
{
    lv = 0;
    done_after(0);
    lv = 1;
    done_after(300);
    lv = 0;
    done_after(0);

    EXPECT_EQ(done_after(490), 0);
    EXPECT_EQ(done_after(20), 1);
}

TEST_F(StopOfTheLiveView, NextStopNeedsItsOwnHalfSecond)
{
    lv = 0;
    done_after(0);
    ASSERT_EQ(done_after(510), 1);

    EXPECT_EQ(done_after(10), 0);
}

TEST_F(CheckTest, RefusedStopIsSaid)
{
    camera.refuses_stop = true;

    EXPECT_EQ(cine_testkit_live_view_stop(), 0);
}

// ---- may a test begin? ----

class CheckReady : public CheckTest {
protected:
    void SetUp() override { ASSERT_EQ(cine_testkit_begin("Cine self-test", "LOG.TXT"), 1); }
};

TEST_F(CheckReady, NothingStandsInTheWay)
{
    EXPECT_EQ(cine_testkit_check_ready(), nullptr);
}

struct Obstacle {
    Situation situation;
    const char *reason;
};
class NotReady : public CheckReady, public WithParamInterface<Obstacle> {};

INSTANTIATE_TEST_SUITE_P(In, NotReady, Values(
    Obstacle{{"PhotoMode", [](CheckCamera &camera) { camera.movie = false; }}, "Switch to movie mode first."},
    Obstacle{{"AClip", [](CheckCamera &) { RECORDING = 1; }}, "Stop the clip first."},
    Obstacle{{"AClipThatIsWritten", [](CheckCamera &camera) { camera.busy = true; }}, "Stop the clip first."},
    Obstacle{{"ACardWithoutRoom", [](CheckCamera &camera) { camera.card.takes_half = true; }}, "The card takes no log: full or locked?"}),
    [](const auto &info) { return std::string(info.param.situation.name); });

TEST_P(NotReady, TheUserHearsWhy)
{
    GetParam().situation.comes(camera);

    EXPECT_THAT(cine_testkit_check_ready(), StrEq(GetParam().reason));
}

// ---- the task ----

static int runs_of_first, runs_of_second, awake_in_run;

static void first_test(void)
{
    ++runs_of_first;
    awake_in_run = the_camera().stays_awake;
}
static void second_test(void) { ++runs_of_second; }

static void choose(void (*test)(void)) { cine_testkit_request(reinterpret_cast<void *>(test), 0); }

class CheckTask : public CheckTest {
protected:
    void SetUp() override { ASSERT_EQ(cine_testkit_task_create(), 1); }
};

TEST_F(CheckTask, HasAStackOfItsOwn)
{
    EXPECT_EQ(camera.task.name, "cine_check");
    EXPECT_EQ(camera.task.bytes, uint32_t{STACK_BYTES});
}

TEST_F(CheckTask, UnusedStackIsLeft)
{
    EXPECT_EQ(cine_testkit_stack_left(), STACK_BYTES);
}

TEST_F(CheckTask, UsedStackIsNotLeft)
{
    door_use_stack(1000);

    EXPECT_EQ(cine_testkit_stack_left(), STACK_BYTES - 1000);
}

class NoTask : public CheckTest, public WithParamInterface<uintptr_t> {};

INSTANTIATE_TEST_SUITE_P(CanonAnswers, NoTask, Values(0, 0x1001),
    [](const auto &info) { return info.param ? "AnErrorWhichIsOdd" : "Nothing"; });

TEST_P(NoTask, AddSaysIt)
{
    camera.task_answer = GetParam();

    EXPECT_EQ(cine_testkit_task_create(), 0);
}

TEST_F(CheckTask, ChoiceInTheMenuClosesTheMenu)
{
    camera.own_menu = true;

    choose(first_test);

    EXPECT_FALSE(camera.own_menu);
    EXPECT_EQ(runs_of_first, 0);
}

TEST_F(CheckTask, ChosenTestRunsOnceOnTheTask)
{
    choose(first_test);

    camera.task.entry(nullptr);

    EXPECT_EQ(runs_of_first, 1);
}

TEST_F(CheckTask, SecondChoiceDoesNotReplaceTheFirst)
{
    choose(first_test);
    choose(second_test);

    camera.task.entry(nullptr);

    EXPECT_EQ(runs_of_first, 1);
    EXPECT_EQ(runs_of_second, 0);
}

TEST_F(CheckTask, NextTestCanBeChosenAfterwards)
{
    choose(first_test);
    cine_testkit_tick();

    choose(second_test);
    cine_testkit_tick();

    EXPECT_EQ(runs_of_second, 1);
}

TEST_F(CheckTask, CanonDoesNotSwitchItselfOffDuringATest)
{
    choose(first_test);

    cine_testkit_tick();

    EXPECT_EQ(awake_in_run, 1);
    EXPECT_EQ(camera.stays_awake, 0);
}

TEST_F(CheckTask, SavesALogThatStillWaits)
{
    cine_testkit_begin("Cine self-test", "LOG.TXT");
    camera.busy = true;
    cine_testkit_end();
    camera.busy = false;
    clock.sleep(1000);

    cine_testkit_tick();

    EXPECT_THAT(card.text("LOG.TXT"), StartsWith("Cine self-test"));
}

// ---- begin ----

TEST_F(CheckTest, BeginWritesWhatRunsAndWhere)
{
    cine_testkit_begin("Cine self-test", "LOG.TXT");
    cine_testkit_log_save();

    EXPECT_EQ(card.text("LOG.TXT"), "Cine self-test, EOS " CINE_CAMERA " " CINE_FIRMWARE ", Magic Lantern test, build 4d\n");
}

TEST_F(CheckTest, BeginTakesTheToolsFromThePageCine)
{
    EXPECT_EQ(cine_testkit_begin("Cine self-test", "LOG.TXT"), 1);

    EXPECT_NE(cine_testkit_running, 0);
    EXPECT_EQ(camera.diagram, uint32_t{CINE_WANT_OFF});
    EXPECT_EQ(camera.colors, 0u);
    EXPECT_FALSE(camera.markers);
}

// The page looks every 20 ms whether a test runs. Before that it would switch its tools on again.
TEST_F(CheckTest, BeginGivesThePageTimeToSeeIt)
{
    const int before = clock.now;

    cine_testkit_begin("Cine self-test", "LOG.TXT");

    EXPECT_GE(camera.wanted_at - before, 50);
}

TEST_F(CheckTest, OnlyOneTestRuns)
{
    cine_testkit_begin("Cine self-test", "LOG.TXT");

    EXPECT_EQ(cine_testkit_begin("Memory Check", "OTHER.TXT"), 0);

    EXPECT_NE(cine_testkit_running, 0);
}

TEST_F(CheckTest, WithoutMemoryNothingBegins)
{
    camera.memory_none = true;

    EXPECT_EQ(cine_testkit_begin("Cine self-test", "LOG.TXT"), 0);

    EXPECT_EQ(cine_testkit_running, 0);
    EXPECT_EQ(camera.diagram, uint32_t{CINE_WANT_SHOW});
    EXPECT_THAT(camera.notices, ElementsAre("No memory for the log."));
}

TEST_F(CheckTest, NothingBeginsBeforeTheLastLogIsSaved)
{
    cine_testkit_begin("Cine self-test", "LOG.TXT");
    camera.busy = true;
    cine_testkit_end();

    EXPECT_EQ(cine_testkit_begin("Memory Check", "OTHER.TXT"), 0);

    EXPECT_EQ(cine_testkit_running, 0);
    EXPECT_THAT(camera.notices, ElementsAre(HasSubstr("The last log is not saved yet.")));
}

// ---- end ----

class CheckEnd : public CheckReady {
protected:
    void SetUp() override
    {
        CheckReady::SetUp();
        camera.diagram = CINE_WANT_SHOW;
        camera.colors = 3;
        camera.markers = true;
    }
};

TEST_F(CheckEnd, LeavesNoToolOn)
{
    cine_testkit_end();

    EXPECT_EQ(camera.diagram, uint32_t{CINE_WANT_OFF});
    EXPECT_EQ(camera.colors, 0u);
    EXPECT_FALSE(camera.markers);
}

TEST_F(CheckEnd, GivesThePageItsToolsBack)
{
    cine_testkit_end();

    EXPECT_EQ(cine_testkit_running, 0);
    EXPECT_EQ(camera.redraws, 1);
}

TEST_F(CheckEnd, SavesTheLog)
{
    cine_testkit_log_write("last line\n");

    cine_testkit_end();

    EXPECT_THAT(card.text("LOG.TXT"), HasSubstr("last line\n"));
}

// While SET belongs to a test, nobody else gets it.
TEST_F(CheckEnd, SetIsTheUsersAgain)
{
    cine_testkit_set_button_define(CINE_SET_IGNORED);

    cine_testkit_end();
    cine_testkit_running = 1;  // only while a test runs are buttons looked at

    EXPECT_EQ(cine_testkit_key_take(CINE_KEY_SET), 0);
}

// The word of Canon's for a clip can be wrong and stay so.
TEST_F(CheckEnd, DoesNotWaitForAClip)
{
    camera.busy = true;
    const int before = clock.now;

    cine_testkit_end();

    EXPECT_EQ(clock.now, before);
    EXPECT_EQ(cine_testkit_running, 0);
}
