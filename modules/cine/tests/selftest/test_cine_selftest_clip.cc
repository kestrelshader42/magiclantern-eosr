// A clip of the Cine self-tests: it begins and ends by the button REC, it never stays running, and a clip of the user is never ended.
// How to run it: README.md
// FROM: door_cine_selftest.c door_cine_selftest_run.c door_cine_selftest_clip.c door_cine_selftest_long.c
// FROM: door_cine_testkit.c door_cine_testkit_card.c door_cine_testkit_buttons.c cine_markers_plan.c
#include "fake_selftest_camera.h"

using testing::Contains;
using testing::HasSubstr;
using testing::Not;
using testing::StartsWith;
using testing::Values;
using testing::WithParamInterface;

constexpr int SECOND = 1000;  // ms

static struct cine_selftest_row clip_of(int seconds, int how = 0) { return row_of(cine_selftest_row_clip, seconds | how, 25); }

// ---- a tool does not work in the clip ----

class ToolDoesNotWorkInAClip : public SelftestRow, public WithParamInterface<RowCase> {
protected:
    void SetUp() override
    {
        camera.fault = GetParam().fault;
        run(GetParam().row);
    }
};

INSTANTIATE_TEST_SUITE_P(With, ToolDoesNotWorkInAClip, Values(
    row_case("ColorsAndMarkers", clip_of(10), Fault::BOTH_MISSING_IN_CLIP, "BAD, In the clip: false color markers not there."),
    row_case("ColorsAndMarkersSwitchedOnInTheClip", clip_of(30, CINE_CLIP_LATE), Fault::BOTH_MISSING_IN_CLIP,
        "BAD, In the clip: false color markers not there."),
    row_case("ColorsAndMarkersWhenTheDiagramChanges", clip_of(30, CINE_CLIP_CHANGES), Fault::BOTH_MISSING_IN_CLIP,
        "BAD, In the clip: false color markers not there."),
    row_case("AnotherDiagramInTheClip", clip_of(30, CINE_CLIP_CHANGES), Fault::FULL_SIZE_MISSING, "BAD, In the clip, another one: diagram not there."),
    row_case("ADiagramAfterTheClip", clip_of(10), Fault::DIAGRAM_MISSING_AFTER_CLIP, "BAD, After the clip: diagram not there.")), CaseName{});

TEST_P(ToolDoesNotWorkInAClip, RowSaysWhatIsBad) { EXPECT_THAT(verdict(), StartsWith(GetParam().says)); }

TEST_P(ToolDoesNotWorkInAClip, RowIsTriedASecondTime)
{
    EXPECT_TRUE(was_tried_again());
    EXPECT_THAT(result(), StartsWith("NOT GOOD: 1 good, 1 bad"));
}

// ---- Canon ends the clip ----

class CanonEndsTheClip : public SelftestRow, public WithParamInterface<RowSituation> {
protected:
    void SetUp() override
    {
        GetParam().comes(camera);
        run(GetParam().row);
    }
};

INSTANTIATE_TEST_SUITE_P(Because, CanonEndsTheClip, Values(
    RowSituation{"TheCardIsSlow", clip_of(30),
        [](SelftestCamera &camera) {
            camera.clip_ends_after = 5000;
            camera.clip_memory = 90;
        },
        "not checked, Card too slow: Canon ended the clip."},
    RowSituation{"TheCardIsFull", clip_of(30),
        [](SelftestCamera &camera) {
            camera.clip_ends_after = 5000;
            camera.free_mb = 90;
        },
        "not checked, Canon ended the clip: the card is full."},
    RowSituation{"TheBatteryIsEmpty", clip_of(30),
        [](SelftestCamera &camera) {
            camera.clip_ends_after = 5000;
            camera.battery = 4;
        },
        "not checked, Canon ended the clip: battery empty."},
    RowSituation{"OfSomethingElse", clip_of(30),
        [](SelftestCamera &camera) {
            camera.clip_ends_after = 5000;
            camera.clip_memory = 20;
        },
        "not checked, Canon ended the clip."},
    RowSituation{"NothingButTheDiagramGivesWay", clip_of(30), [](SelftestCamera &camera) { camera.clip_goes_first = true; },
        "not checked, In the clip: The card is too slow"}), CaseName{});

TEST_P(CanonEndsTheClip, RowIsNotChecked)
{
    EXPECT_THAT(verdict(), StartsWith(GetParam().says));
    EXPECT_THAT(result(), StartsWith("GOOD: 1 good, 0 bad, 1 not checked"));
}

// ---- REC does not work ----

TEST_F(SelftestRow, ClipIsNotCheckedWhenRecDoesNothing)
{
    camera.button_is_dead(CINE_KEY_REC);

    run(clip_of(10));

    EXPECT_THAT(verdict(), StartsWith("not checked, The button REC had no effect."));
    EXPECT_EQ(camera.clips, 0);
}

class RecDoesNotEndTheClip : public SelftestRow {
protected:
    void SetUp() override
    {
        camera.on_clip_records = [this] { camera.button_is_dead(CINE_KEY_REC); };
    }
};

TEST_F(RecDoesNotEndTheClip, UserIsAskedForIt)
{
    camera.user_is_there = true;

    run(clip_of(10));

    EXPECT_THAT(verdict(), StartsWith("not checked, The button REC does not stop the clip."));
    EXPECT_THAT(result(), StartsWith("STOPPED: 1 good, 0 bad, 1 not checked"));
}

TEST_F(RecDoesNotEndTheClip, WithoutAUserTheTestEndsAllTheSame)
{
    user_has_changed_more = true;
    const int begin = clock.now;

    run(clip_of(10));

    EXPECT_LT(clock.now - begin, 15 * 60 * SECOND);
    EXPECT_EQ(cine_testkit_running, 0);
}

TEST_F(RecDoesNotEndTheClip, LogWaitsForTheEndOfTheClip)
{
    run(clip_of(10));
    task_works_for(10 * SECOND);
    EXPECT_THAT(log(), Not(HasSubstr("the clip that runs is not ended")));

    canon.button(CINE_KEY_REC);
    task_works_for(5 * SECOND);

    EXPECT_THAT(log(), HasSubstr("the clip that runs is not ended"));
}

// ---- a clip that begins late ----

TEST_F(SelftestRow, ClipThatBeginsAfterTheTestWasStoppedDoesNotRunOn)
{
    user_presses_a_button = true;
    camera.clip_comes_as_a_surprise = true;
    camera.clip_begins_after = 9 * SECOND;
    camera.on_moment = [this] {  // a button of the user right after the second REC
        if (std::count(canon.sent.begin(), canon.sent.end(), CINE_KEY_REC) == 2 && !cine_testkit_user_key_read())
            canon.button(ANY_BUTTON);
    };

    run(clip_of(10));

    EXPECT_EQ(camera.clips, 1);
    EXPECT_THAT(result(), StartsWith("STOPPED: "));
}

// ---- the user's own clips ----

TEST_F(SelftestRow, AfterRecOfTheUserNoOtherClipBegins)
{
    user_presses_a_button = true;
    camera.on_clip_records = [this] {
        clock.after(3 * SECOND, [this] {
            canon.button(CINE_KEY_REC);
            canon.button(ANY_BUTTON);
        });
    };

    run(clip_of(30));

    EXPECT_EQ(camera.clips, 1);
    EXPECT_THAT(canon.sent, Contains(CINE_KEY_REC).Times(1));
    EXPECT_THAT(result(), StartsWith("STOPPED: "));
}

class ClipOfTheUser : public SelftestRow {
protected:
    // The user ends it a minute after the test.
    void user_ends_it()
    {
        task_works_for(60 * SECOND);
        canon.button(CINE_KEY_REC);
        task_works_for(5 * SECOND);
    }
};

TEST_F(ClipOfTheUser, IsNotEndedWhenItBeginsBeforeThatOfTheTest)
{
    user_presses_a_button = true;
    camera.on_moment = [this] {
        if (cine_waveform_state.shown && !camera.clips && !camera.clip) {
            canon.button(CINE_KEY_REC);
            canon.button(ANY_BUTTON);
        }
    };

    run(clip_of(10));

    EXPECT_EQ(camera.clip, uint32_t{CINE_CLIP_RECORDS});
    EXPECT_THAT(canon.sent, Not(Contains(CINE_KEY_REC)));
    user_ends_it();
    EXPECT_THAT(result(), StartsWith("STOPPED: "));
}

TEST_F(ClipOfTheUser, IsNotTakenForThatOfTheNextRow)
{
    user_presses_a_button = true;
    const struct cine_selftest_row rows[] = {{"Conditions", cine_selftest_row_conditions, 0, 2}, long_row("Playback and menu"), clip_of(10)};
    camera.button_is_dead(CINE_KEY_PLAY);
    camera.user_is_there = true;
    camera.user_presses_instead = CINE_KEY_REC;

    cine_selftest_run("Cine self-test", "L", "", rows, 3);

    EXPECT_EQ(camera.clips, 1);
    EXPECT_THAT(canon.sent, Not(Contains(CINE_KEY_REC)));
    user_ends_it();
    EXPECT_THAT(log(), HasSubstr("\n3 Row: not checked, "));
    EXPECT_THAT(result(), StartsWith("STOPPED: "));
}

TEST_F(ClipOfTheUser, LetsNoTestBegin)
{
    camera.clip = CINE_CLIP_RECORDS;
    RECORDING = 1;

    run(clip_of(10));

    EXPECT_THAT(canon.sent, Not(Contains(CINE_KEY_REC)));
    EXPECT_EQ(camera.clip, uint32_t{CINE_CLIP_RECORDS});
    user_ends_it();
    EXPECT_THAT(log(), HasSubstr("1 Conditions: not checked, Stop the clip first."));
    EXPECT_THAT(result(), StartsWith("STOPPED: 0 good, 0 bad"));
}
