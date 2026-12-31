// The Memory Check and the Cine self-tests press buttons for the user, and any button of the user stops them. So each button that
// comes has to be told apart: ours, one that was asked for, or a wish of the user.
// How to run it: README.md
// FROM: door_cine_testkit_buttons.c
#include "fake_testkit_camera.h"

using testing::ElementsAre;
using testing::IsEmpty;
using testing::Values;
using testing::WithParamInterface;

int cine_testkit_running;

constexpr int NONE = 0;
constexpr int INFO = CINE_KEY_INFO, SET = CINE_KEY_SET, REC = CINE_KEY_REC, PLAY = CINE_KEY_PLAY;
constexpr int was(int code) { return code + 1; }  // how cine_testkit.h names the last button, so that 0 is none
constexpr int RELEASE = 1;                        // the next number is the release

class CheckButtons : public CheckTest {
protected:
    void SetUp() override
    {
        cine_testkit_running = 1;
        cine_testkit_buttons_begin();
    }

    // Canon empties its list of events now and then. Until then a new one would be lost.
    void canons_list_is_full() { canon.words[CANON_GUI_QUEUE] = 1; }
    void canons_list_is_empty() { canon.words[CANON_GUI_QUEUE] = 0; }
};

// ---- the user presses ----

TEST_F(CheckButtons, NoButtonIsPressedAtFirst)
{
    EXPECT_EQ(cine_testkit_user_key_read(), NONE);
    EXPECT_EQ(cine_testkit_user_has_pressed_rec(), 0);
}

struct Key {
    const char *name;
    int code;
};

class CountingKey : public CheckButtons, public WithParamInterface<Key> {};

INSTANTIATE_TEST_SUITE_P(Press, CountingKey, Values(
    Key{"First", 0}, Key{"Set", SET}, Key{"Menu", CINE_KEY_MENU}, Key{"Info", INFO}, Key{"Play", PLAY}, Key{"Rec", REC},
    Key{"StickRight", CINE_KEY_STICK_RIGHT}, Key{"Last", 0x9F}), CaseName{});

TEST_P(CountingKey, IsAWishOfTheUser)
{
    const int held_back = cine_testkit_key_take(GetParam().code);

    EXPECT_EQ(cine_testkit_user_key_read(), was(GetParam().code));
    EXPECT_EQ(held_back, 0);
}

class OtherEvent : public CheckButtons, public WithParamInterface<Key> {};

INSTANTIATE_TEST_SUITE_P(Is, OtherEvent, Values(
    Key{"ReleaseOfMenu", CINE_KEY_MENU + RELEASE}, Key{"StickReleased", CINE_KEY_STICK_FREE}, Key{"Finger", 0xBF}), CaseName{});

TEST_P(OtherEvent, IsNoWishOfTheUser)
{
    cine_testkit_key_take(GetParam().code);

    EXPECT_EQ(cine_testkit_user_key_read(), NONE);
}

TEST_F(CheckButtons, NothingCountsWhileNoTestRuns)
{
    cine_testkit_running = 0;

    cine_testkit_key_take(PLAY);

    EXPECT_EQ(cine_testkit_user_key_read(), NONE);
}

// ---- the test presses ----

TEST_F(CheckButtons, PressIsFollowedByItsRelease)
{
    const int before = clock.now;

    EXPECT_EQ(cine_testkit_button_press(INFO, 1000), 1);

    EXPECT_THAT(canon.sent, ElementsAre(INFO, INFO + RELEASE));
    EXPECT_GE(clock.now - before, 1000);
}

TEST_F(CheckButtons, StickHasOneReleaseForAllDirections)
{
    cine_testkit_button_press(CINE_KEY_STICK_RIGHT, 100);

    EXPECT_THAT(canon.sent, ElementsAre(CINE_KEY_STICK_RIGHT, CINE_KEY_STICK_FREE));
}

TEST_F(CheckButtons, OwnButtonIsNoWishOfTheUser)
{
    cine_testkit_button_press(INFO, 100);

    EXPECT_EQ(cine_testkit_button_has_arrived(), 1);
    EXPECT_EQ(cine_testkit_user_key_read(), NONE);
}

TEST_F(CheckButtons, SameButtonOnceMoreIsTheUsers)
{
    cine_testkit_button_press(INFO, 100);

    cine_testkit_key_take(INFO);

    EXPECT_EQ(cine_testkit_user_key_read(), was(INFO));
}

TEST_F(CheckButtons, AnotherButtonIsTheUsersWhileOursIsStillDue)
{
    cine_testkit_own_key_expect(INFO);

    cine_testkit_key_take(PLAY);

    EXPECT_EQ(cine_testkit_user_key_read(), was(PLAY));
    EXPECT_EQ(cine_testkit_button_has_arrived(), 0);
}

TEST_F(CheckButtons, ButtonThatCanonLosesHasNotArrived)
{
    canon.dead = {INFO};

    cine_testkit_button_press(INFO, 100);

    EXPECT_EQ(cine_testkit_button_has_arrived(), 0);
}

TEST_F(CheckButtons, OwnButtonMayComeLate)
{
    cine_testkit_own_key_expect(INFO);

    clock.sleep(2999);
    cine_testkit_key_take(INFO);

    EXPECT_EQ(cine_testkit_user_key_read(), NONE);
}

TEST_F(CheckButtons, AfterThreeSecondsItIsTheUsers)
{
    cine_testkit_own_key_expect(INFO);

    clock.sleep(3000);
    cine_testkit_key_take(INFO);

    EXPECT_EQ(cine_testkit_user_key_read(), was(INFO));
}

TEST_F(CheckButtons, PressWaitsUntilCanonHasEmptiedItsList)
{
    canons_list_is_full();
    int sent_before = -1;
    clock.after(500, [&] {
        sent_before = canon.sent.size();
        canons_list_is_empty();
    });

    EXPECT_EQ(cine_testkit_button_press(INFO, 100), 1);

    EXPECT_EQ(sent_before, 0);
    EXPECT_THAT(canon.sent, ElementsAre(INFO, INFO + RELEASE));
}

TEST_F(CheckButtons, NothingIsPressedWhenCanonTakesNoButtons)
{
    canons_list_is_full();

    EXPECT_EQ(cine_testkit_button_press(INFO, 100), 0);

    EXPECT_THAT(canon.sent, IsEmpty());
}

// A press without its release would stay down.
TEST_F(CheckButtons, ReleaseIsSentEvenWhenCanonStopsTakingButtons)
{
    canon.gets = [&](int) { canons_list_is_full(); };

    EXPECT_EQ(cine_testkit_button_press(INFO, 100), 1);

    EXPECT_THAT(canon.sent, ElementsAre(INFO, INFO + RELEASE));
}

// ---- REC begins and ends a clip, so it is pressed only when nobody else has touched it ----

TEST_F(CheckButtons, RecIsPressedAfterAWaitInWhichNothingHappened)
{
    canons_list_is_full();
    clock.after(500, [&] { canons_list_is_empty(); });

    EXPECT_EQ(cine_testkit_button_press(REC, 100), 1);

    EXPECT_THAT(canon.sent, ElementsAre(REC, REC + RELEASE));
}

class ClipMeanwhile : public CheckButtons, public testing::WithParamInterface<Situation> {};

INSTANTIATE_TEST_SUITE_P(Seen, ClipMeanwhile, Values(
    Situation{"InCanonsWord", [](CheckCamera &camera) { camera.canon.words[CINE_CLIP] = 1; }},
    Situation{"ByMagicLantern", [](CheckCamera &) { RECORDING = 1; }}), CaseName{});

TEST_P(ClipMeanwhile, RecIsNotPressed)
{
    canons_list_is_full();
    clock.after(200, [&] { GetParam().comes(camera); });
    clock.after(500, [&] { canons_list_is_empty(); });

    EXPECT_EQ(cine_testkit_button_press(REC, 100), 0);

    EXPECT_THAT(canon.sent, IsEmpty());
}

TEST_F(CheckButtons, RecIsNotPressedAfterTheUsersRec)
{
    cine_testkit_key_take(REC);

    EXPECT_EQ(cine_testkit_button_press(REC, 100), 0);

    EXPECT_THAT(canon.sent, IsEmpty());
}

TEST_F(CheckButtons, OtherButtonsArePressedAfterTheUsersRec)
{
    cine_testkit_key_take(REC);

    EXPECT_EQ(cine_testkit_button_press(INFO, 100), 1);
}

TEST_F(CheckButtons, UsersRecIsNotForgottenForAnotherButton)
{
    cine_testkit_key_take(REC);
    cine_testkit_key_take(PLAY);

    EXPECT_EQ(cine_testkit_user_has_pressed_rec(), 1);
}

// ---- buttons that were asked for ----

class FreeKeys : public CheckButtons, public WithParamInterface<int> {
protected:
    void SetUp() override
    {
        CheckButtons::SetUp();
        cine_testkit_key_policy_set(GetParam());
    }
};

INSTANTIATE_TEST_SUITE_P(Buttons, FreeKeys, Values(CINE_KEYS_FREE, CINE_KEYS_ASKED),
    [](const auto &info) { return info.param == CINE_KEYS_FREE ? "Free" : "Asked"; });

TEST_P(FreeKeys, AreNoWishToStop)
{
    cine_testkit_key_take(PLAY);

    EXPECT_EQ(cine_testkit_free_key_read(), was(PLAY));
    EXPECT_EQ(cine_testkit_user_key_read(), NONE);
}

TEST_P(FreeKeys, DoNotIncludeRec)
{
    cine_testkit_key_take(REC);

    EXPECT_EQ(cine_testkit_user_has_pressed_rec(), 1);
    EXPECT_EQ(cine_testkit_user_key_read(), was(REC));
    EXPECT_EQ(cine_testkit_free_key_read(), NONE);
}

TEST_P(FreeKeys, IncludeRecWhenItWasAskedFor)
{
    cine_testkit_key_policy_set(GetParam() | CINE_REC_TOO);

    cine_testkit_key_take(REC);

    EXPECT_EQ(cine_testkit_user_has_pressed_rec(), 0);
    EXPECT_EQ(cine_testkit_user_key_read(), NONE);
    EXPECT_EQ(cine_testkit_free_key_read(), was(REC));
}

TEST_P(FreeKeys, CountAgainAfterwards)
{
    cine_testkit_key_take(PLAY);

    cine_testkit_key_policy_set(CINE_KEYS_COUNT);
    cine_testkit_key_take(INFO);

    EXPECT_EQ(cine_testkit_free_key_read(), NONE);
    EXPECT_EQ(cine_testkit_user_key_read(), was(INFO));
}

struct Asking {
    const char *name;
    int keys;
    int asks;
};
class AsksForAKey : public CheckButtons, public WithParamInterface<Asking> {};

INSTANTIATE_TEST_SUITE_P(When, AsksForAKey, Values(
    Asking{"Count", CINE_KEYS_COUNT, 0}, Asking{"Free", CINE_KEYS_FREE, 0}, Asking{"Asked", CINE_KEYS_ASKED, 1},
    Asking{"AskedForRec", CINE_KEYS_ASKED | CINE_REC_TOO, 1}), [](const auto &info) { return std::string(info.param.name); });

TEST_P(AsksForAKey, OnlyWhenTheUserIsAsked)
{
    cine_testkit_key_policy_set(GetParam().keys);

    EXPECT_EQ(cine_testkit_is_asking_for_key(), GetParam().asks);
}

// ---- SET has a meaning of its own at some moments ----

TEST_F(CheckButtons, IgnoredSetReachesNobody)
{
    cine_testkit_set_button_define(CINE_SET_IGNORED);

    EXPECT_EQ(cine_testkit_key_take(SET), 1);
    EXPECT_EQ(cine_testkit_key_take(SET + RELEASE), 1);

    EXPECT_EQ(cine_testkit_set_was_pressed(), 0);
    EXPECT_EQ(cine_testkit_user_key_read(), NONE);
}

TEST_F(CheckButtons, SkippingSetIsSeenByTheTestAlone)
{
    cine_testkit_set_button_define(CINE_SET_SKIPS);

    EXPECT_EQ(cine_testkit_key_take(SET), 1);

    EXPECT_NE(cine_testkit_set_was_pressed(), 0);
    EXPECT_EQ(cine_testkit_user_key_read(), NONE);
}

TEST_F(CheckButtons, ReleaseOfSetSkipsNothing)
{
    cine_testkit_set_button_define(CINE_SET_SKIPS);

    EXPECT_EQ(cine_testkit_key_take(SET + RELEASE), 1);

    EXPECT_EQ(cine_testkit_set_was_pressed(), 0);
}

TEST_F(CheckButtons, OtherButtonsCountWhileSetSkips)
{
    cine_testkit_set_button_define(CINE_SET_SKIPS);

    EXPECT_EQ(cine_testkit_key_take(PLAY), 0);

    EXPECT_EQ(cine_testkit_user_key_read(), was(PLAY));
}

TEST_F(CheckButtons, NewMeaningForgetsTheLastSet)
{
    cine_testkit_set_button_define(CINE_SET_SKIPS);
    cine_testkit_key_take(SET);

    cine_testkit_set_button_define(CINE_SET_USUAL);

    EXPECT_EQ(cine_testkit_set_was_pressed(), 0);
}

// ---- the begin of a test ----

TEST_F(CheckButtons, NextTestKnowsNoButtonOfTheLastOne)
{
    cine_testkit_key_take(REC);
    cine_testkit_own_key_expect(INFO);
    cine_testkit_key_policy_set(CINE_KEYS_ASKED);

    cine_testkit_buttons_begin();

    EXPECT_EQ(cine_testkit_user_key_read(), NONE);
    EXPECT_EQ(cine_testkit_user_has_pressed_rec(), 0);
    EXPECT_EQ(cine_testkit_button_has_arrived(), 1);
    EXPECT_EQ(cine_testkit_is_asking_for_key(), 0);
}

TEST_F(CheckButtons, ButtonThatClosesMagicLanternsMenuDoesNotCount)
{
    camera.own_menu = true;
    clock.after(300, [&] {
        cine_testkit_key_take(CINE_KEY_MENU);
        camera.own_menu = false;
    });

    cine_testkit_buttons_begin();

    EXPECT_EQ(cine_testkit_user_key_read(), NONE);
}

TEST_F(CheckButtons, MenuThatDoesNotCloseHoldsNobodyUp)
{
    camera.own_menu = true;
    const int before = clock.now;

    cine_testkit_buttons_begin();

    EXPECT_EQ(clock.now - before, 5000);
}
