// The Memory Check as the user sees it. Canon's menu, playback and a clip are needed for it: the check presses the buttons
// itself, asks the user when one does nothing, and leaves the camera as it was. The look at the memory is cine_memory.c, and
// test_cine_memory.cc tests it. Here a stand-in asks for the visits.
// How to run it: README.md
// FROM: door_cine_memory_check.c door_cine_testkit.c door_cine_testkit_card.c door_cine_testkit_buttons.c
#include "fake_testkit_camera.h"

using testing::Contains;
using testing::ElementsAre;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Not;
using testing::StrEq;
using testing::Values;
using testing::WithParamInterface;

enum Visit { WIFI, PLAYBACK, CLIP };  // the order in cine_memory.c

constexpr int MENU = CINE_KEY_MENU, PLAY = CINE_KEY_PLAY, REC = CINE_KEY_REC, SET = CINE_KEY_SET;
constexpr const char *LOG = "ML/LOGS/CINEMEM.TXT";
constexpr const char *GOOD = "No change seen in Wi-Fi, playback and a";  // the first line of the text

// What Canon does with the buttons that the check uses.
static void canon_pages(int code)
{
    if (code == MENU)
        gui_mode = gui_mode ? 0 : GUIMODE_MENU;
    if (code == PLAY)
        gui_mode = gui_mode ? 0 : GUIMODE_PLAY;
    if (code == REC)
        RECORDING = !RECORDING;
}

// cine_memory.c asks for one visit after the other. This one asks only for those that a test needs.
static const cine_memory_host *host;
static std::vector<Visit> visits;
static const char *look_result;
static int last_look_ms;
static int looks;
static int asked_at;  // when the last visit was asked for

static bool is_there(Visit visit)
{
    return visit == WIFI ? gui_mode == GUIMODE_MENU && !gui_menu_shown() : visit == PLAYBACK ? gui_mode == GUIMODE_PLAY : RECORDING;
}

static bool is_over(Visit visit) { return !is_there(visit); }

// As cine_memory.c: until the check says that it ended, or five minutes.
static bool visit_comes_to(bool (*good)(Visit), Visit visit)
{
    while (!host->ended() && get_ms_clock() - asked_at < 300000)
    {
        if (good(visit))
            return true;
        host->say("What to do");
        msleep(100);
    }
    return false;
}

extern "C" const char *cine_memory_watch_changes(const cine_memory_host *from_the_check)
{
    host = from_the_check;
    ++looks;
    for (const Visit visit : visits)
    {
        asked_at = get_ms_clock();
        host->help(visit);
        if (!visit_comes_to(is_there, visit) || !visit_comes_to(is_over, visit))
            return "A visit is missing.";
        if (!host->sure(visit))
            return "Wi-Fi was not connected.";
    }
    msleep(last_look_ms);
    return look_result;
}

class MemoryCheckTest : public CheckTest {
protected:
    void SetUp() override { canon.gets = canon_pages; }

    // The user does it so many ms after the check has begun to run.
    void user_presses(int code, int after) { clock.after(after, [this, code] { canon.button(code); }); }

    int seconds_since(int before) const { return (clock.now - before) / 1000; }
};

// ---- the result ----

TEST_F(MemoryCheckTest, GoodResultIsGreenAndInTheLog)
{
    cine_memory_check_task();

    EXPECT_THAT(screen.said, ElementsAre(GOOD));
    EXPECT_EQ(screen.fonts[Screen::TEXT], FONT_LARGE + COLOR_GREEN1);
    EXPECT_THAT(card.text(LOG), HasSubstr("\nNO CHANGE SEEN\n"));
}

TEST_F(MemoryCheckTest, BadResultIsRedAndInTheLog)
{
    look_result = "The camera uses it.";

    cine_memory_check_task();

    EXPECT_THAT(screen.said, ElementsAre("The camera uses it."));
    EXPECT_EQ(screen.fonts[Screen::TEXT], FONT_LARGE + COLOR_RED);
    EXPECT_THAT(card.text(LOG), HasSubstr("\nThe camera uses it.\n"));
}

TEST_F(MemoryCheckTest, ResultStandsForEightSeconds)
{
    const int before = clock.now;

    cine_memory_check_task();

    EXPECT_EQ(seconds_since(before), 8);
}

TEST_F(MemoryCheckTest, ResultWaitsForTheLivePicture)
{
    camera.idle = false;
    std::vector<std::string> said_before;
    clock.after(5000, [&] {
        said_before = screen.said;
        camera.idle = true;
    });

    cine_memory_check_task();

    EXPECT_THAT(said_before, IsEmpty());
    EXPECT_THAT(screen.said, ElementsAre(GOOD));
}

TEST_F(MemoryCheckTest, LooksOnlyInMovieMode)
{
    camera.movie = false;

    cine_memory_check_task();

    EXPECT_EQ(looks, 0);
    EXPECT_THAT(screen.said, ElementsAre("Switch to movie mode first."));
}

TEST_F(MemoryCheckTest, DoesNothingWhileACineTestRuns)
{
    cine_testkit_running = 1;

    cine_memory_check_task();

    EXPECT_EQ(looks, 0);
    EXPECT_THAT(card.files, IsEmpty());
}

TEST_F(MemoryCheckTest, GivesThePageItsToolsBack)
{
    cine_memory_check_task();

    EXPECT_EQ(cine_testkit_running, 0);
}

// The card belongs to that clip, and the log can wait.
TEST_F(MemoryCheckTest, LogFollowsAClipThatBeginsDuringTheAnswer)
{
    look_result = "The camera uses it.";
    clock.after(3000, [this] { card.files.clear(); });
    user_presses(REC, 4000);

    cine_memory_check_task();
    const std::string during_the_clip = card.text(LOG);
    canon.button(REC);
    clock.sleep(1000);
    cine_testkit_tick();

    EXPECT_EQ(during_the_clip, "no file");
    EXPECT_THAT(card.text(LOG), HasSubstr("The camera uses it."));
    EXPECT_THAT(canon.sent, IsEmpty());
}

// ---- the unit has to be closed first ----

class ClosedUnit : public MemoryCheckTest {
protected:
    void SetUp() override { camera.unit_open = true; }
};

TEST_F(ClosedUnit, LooksWhenTheUnitHasClosed)
{
    camera.on_stop = [this] { clock.after(2000, [this] { camera.unit_open = false; }); };

    EXPECT_EQ(cine_memory_check_run("Title"), nullptr);

    EXPECT_EQ(looks, 1);
    EXPECT_EQ(camera.diagram, uint32_t{CINE_WANT_OFF});
    EXPECT_THAT(screen.said, ElementsAre("Canon's menu opens for a moment"));
}

TEST_F(ClosedUnit, DoesNotLookWhenTheLiveViewCannotBeStopped)
{
    camera.refuses_stop = true;

    EXPECT_THAT(cine_memory_check_run("Title"), StrEq("The live view could not be stopped."));

    EXPECT_EQ(looks, 0);
}

TEST_F(ClosedUnit, GivesUpWhenItStaysOpen)
{
    const int before = clock.now;

    EXPECT_THAT(cine_memory_check_run("Title"), StrEq("The live view could not be stopped."));

    EXPECT_EQ(looks, 0);
    EXPECT_EQ(seconds_since(before), 15);
}

// ---- playback and a clip: the check does it alone ----

struct VisitCase {
    const char *name;
    Visit visit;
    int button;
    const char *request;
};

class VisitTest : public MemoryCheckTest {
protected:
    void SetUp() override
    {
        MemoryCheckTest::SetUp();
        ASSERT_EQ(cine_testkit_begin("Memory Check", LOG), 1);
    }

    const char *check(Visit visit)
    {
        visits = {visit};
        return cine_memory_check_run("Title");
    }

    static std::vector<int> pressed(int button, int times)
    {
        std::vector<int> all;
        for (int i = 0; i < times; i++)
            all.insert(all.end(), {button, button + 1});  // each with its release
        return all;
    }
};

class OwnVisit : public VisitTest, public WithParamInterface<VisitCase> {
protected:
    const int button = GetParam().button;

    const char *check() { return VisitTest::check(GetParam().visit); }
};

INSTANTIATE_TEST_SUITE_P(To, OwnVisit, Values(
    VisitCase{"Playback", PLAYBACK, PLAY, "Please press PLAY, and again after 5 s"},
    VisitCase{"AClip", CLIP, REC, "Please press REC, and again after 5 s"}), CaseName{});

TEST_P(OwnVisit, OneButtonThereAndBack)
{
    EXPECT_EQ(check(), nullptr);

    EXPECT_EQ(canon.sent, pressed(button, 2));
    EXPECT_THAT(screen.said, Not(Contains(HasSubstr("Please press"))));
}

TEST_P(OwnVisit, StaysForFiveSeconds)
{
    check();

    EXPECT_THAT(clock.now - asked_at, testing::AllOf(testing::Ge(5000), testing::Le(6500)));
}

TEST_P(OwnVisit, ButtonThatDoesNothingIsPressedOnceMore)
{
    canon.dead = {button};
    clock.after(3000, [this] { canon.dead.clear(); });

    EXPECT_EQ(check(), nullptr);

    EXPECT_EQ(canon.sent, pressed(button, 3));
}

TEST_P(OwnVisit, AfterTwoTriesTheUserIsAsked)
{
    canon.dead = {button};
    user_presses(button, 15000);
    clock.after(16000, [this] { canon.dead.clear(); });

    EXPECT_EQ(check(), nullptr);

    EXPECT_THAT(screen.said, Contains(GetParam().request));
}

TEST_P(OwnVisit, WithoutTheUserItEndsAfterTwentySeconds)
{
    canon.dead = {button};

    EXPECT_THAT(check(), StrEq("A visit is missing."));

    EXPECT_EQ(canon.sent, pressed(button, 2));
    EXPECT_THAT(clock.now - asked_at, testing::AllOf(testing::Ge(30000), testing::Le(33000)));
}

TEST_P(OwnVisit, WayBackIsTriedAgain)
{
    clock.after(2000, [this] { canon.dead = {button}; });
    clock.after(8000, [this] { canon.dead.clear(); });

    EXPECT_EQ(check(), nullptr);

    EXPECT_EQ(canon.sent, pressed(button, 3));
}

// A second REC would stop a clip that begins late.
TEST_F(VisitTest, RecIsNotPressedAgainWhileCanonIsBusy)
{
    canon.dead = {REC};
    camera.busy = true;
    clock.after(9000, [this] {
        RECORDING = 1;
        canon.dead.clear();
    });

    EXPECT_EQ(check(CLIP), nullptr);

    EXPECT_EQ(canon.sent, pressed(REC, 2));
}

// ---- REC of the user: that clip is theirs ----

struct Moment {
    const char *name;
    Visit visit;
    int recs_of_the_check;
};
class UsersRec : public VisitTest, public WithParamInterface<Moment> {};

INSTANTIATE_TEST_SUITE_P(Comes, UsersRec, Values(
    Moment{"BeforeCanonsMenuOpens", WIFI, 0}, Moment{"InPlayback", PLAYBACK, 0}, Moment{"InTheClipOfTheCheck", CLIP, 1}), CaseName{});

TEST_P(UsersRec, EndsTheCheckWithoutAnotherRec)
{
    user_presses(REC, 2000);

    EXPECT_THAT(check(GetParam().visit), StrEq("A visit is missing."));

    EXPECT_EQ(std::count(canon.sent.begin(), canon.sent.end(), REC), GetParam().recs_of_the_check);
    EXPECT_EQ(cine_testkit_user_has_pressed_rec(), 1);
}

TEST_F(VisitTest, ClipOfTheUserRunsOn)
{
    canon.dead = {REC};
    user_presses(REC, 4000);

    check(CLIP);

    EXPECT_NE(RECORDING, 0);
    EXPECT_EQ(canon.sent, pressed(REC, 1));
}

TEST_F(VisitTest, ClipOfTheUserAfterTheLastVisitRunsOn)
{
    last_look_ms = 5000;
    user_presses(REC, 8000);

    check(CLIP);

    EXPECT_NE(RECORDING, 0);
    EXPECT_EQ(canon.sent, pressed(REC, 2));
}

// ---- Wi-Fi: only the user can do that, in Canon's menu ----

class WifiVisit : public VisitTest {
protected:
    // Comes into Canon's menu, uses Wi-Fi there for a while and goes back to the live view.
    void user_uses_wifi()
    {
        user_presses(SET, 10000);
        user_presses(MENU, 30000);
    }
};

TEST_F(WifiVisit, InstructionStandsForFiveSecondsBeforeTheMenuOpens)
{
    int opened_at = 0;
    canon.gets = [&](int code) {
        opened_at = opened_at ? opened_at : clock.now;
        canon_pages(code);
    };
    user_uses_wifi();
    user_presses(SET, 31000);

    check(WIFI);

    EXPECT_GE(opened_at - asked_at, 5000);
    EXPECT_THAT(screen.said, Contains("What to do"));
}

TEST_F(WifiVisit, SetAfterwardsSaysThatWifiWasConnected)
{
    user_uses_wifi();
    user_presses(SET, 31000);

    EXPECT_EQ(check(WIFI), nullptr);

    EXPECT_THAT(screen.said, Contains("Was Wi-Fi connected? Then press SET"));
    cine_testkit_log_save();
    EXPECT_THAT(card.text(LOG), HasSubstr("Wi-Fi: connected, says the user\n"));
}

TEST_F(WifiVisit, AnotherButtonSaysThatItWasNot)
{
    user_uses_wifi();
    user_presses(PLAY, 31000);

    EXPECT_THAT(check(WIFI), StrEq("Wi-Fi was not connected."));

    cine_testkit_log_save();
    EXPECT_THAT(card.text(LOG), HasSubstr("Wi-Fi: not connected, or no answer\n"));
}

TEST_F(WifiVisit, NoAnswerInTwentySecondsIsNo)
{
    user_uses_wifi();

    EXPECT_THAT(check(WIFI), StrEq("Wi-Fi was not connected."));

    EXPECT_THAT(clock.now - asked_at, testing::AllOf(testing::Ge(49000), testing::Le(51000)));
}

TEST_F(WifiVisit, SetIsTheUsersAgainAfterTheAnswer)
{
    user_uses_wifi();
    user_presses(SET, 31000);

    check(WIFI);

    EXPECT_EQ(cine_testkit_key_take(SET), 0);
}

// The menu alone uses no Wi-Fi.
TEST_F(WifiVisit, WithoutTheUserTheMenuClosesAfterNinetySeconds)
{
    EXPECT_THAT(check(WIFI), StrEq("A visit is missing."));

    EXPECT_EQ(canon.sent, pressed(MENU, 2));
    EXPECT_EQ(gui_mode, 0);
    EXPECT_GE(clock.now - asked_at, 90000);
}

TEST_F(WifiVisit, MenuClosesForAUserWhoStays)
{
    user_presses(PLAY, 10000);
    canon.gets = [](int code) { if (code == MENU) canon_pages(code); };
    user_presses(SET, 100000);

    EXPECT_EQ(check(WIFI), nullptr);

    EXPECT_EQ(canon.sent, pressed(MENU, 2));
}

TEST_F(WifiVisit, MagicLanternsMenuIsNotCanons)
{
    canon.gets = [this](int) {
        gui_mode = GUIMODE_MENU;
        camera.own_menu = true;
    };

    EXPECT_THAT(check(WIFI), StrEq("A visit is missing."));

    EXPECT_THAT(screen.said, Not(Contains(HasSubstr("Was Wi-Fi connected?"))));
}

TEST_F(WifiVisit, UserIsAskedWhenTheMenuDoesNotOpen)
{
    canon.dead = {MENU};

    check(WIFI);

    EXPECT_THAT(screen.said, Contains("Please press MENU, use Wi-Fi, come back"));
}

// ---- when it ends early, nothing that our button has opened stays ----

TEST_F(VisitTest, PlaybackThatOpensAfterTheEndIsClosed)
{
    canon.gets = [this](int code) { clock.after(1500, [code] { canon_pages(code); }); };
    clock.after(500, [] { cine_testkit_key_take(REC); });  // ends the check

    check(PLAYBACK);
    clock.sleep(2000);

    EXPECT_EQ(gui_mode, 0);
}

TEST_F(VisitTest, MenuThatTheUserHasOpenedStays)
{
    user_presses(MENU, 2000);
    user_presses(REC, 3000);  // ends the check

    EXPECT_THAT(check(WIFI), StrEq("A visit is missing."));

    EXPECT_THAT(canon.sent, IsEmpty());
    EXPECT_EQ(gui_mode, GUIMODE_MENU);
}

TEST_F(VisitTest, ClosingIsTriedThreeTimes)
{
    canon.gets = [](int code) { gui_mode = code == PLAY ? GUIMODE_PLAY : gui_mode; };  // it never closes
    clock.after(1000, [] { cine_testkit_key_take(REC); });

    check(PLAYBACK);

    EXPECT_EQ(canon.sent, pressed(PLAY, 4));
}

TEST_F(VisitTest, ButtonsOfTheUserCountAgainAfterwards)
{
    check(PLAYBACK);

    cine_testkit_key_take(PLAY);

    EXPECT_NE(cine_testkit_user_key_read(), 0);
}
