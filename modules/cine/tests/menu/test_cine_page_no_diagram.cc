// A diagram that is switched on and does not come: after 10 seconds of live view the page Cine says why, once.
// How to run it: README.md
// FROM: cine_page.c cine_page_rows.c fake_cine_page.c fake_magic_lantern.c cine_menu_settings.c cine_memory.c cine_testkit_log.c cine_crc.c
// FROM: cine_waveform.c cine_waveform_driver.c cine_waveform_layer_driver.c cine_waveform_program.c cine_waveform_open_driver.c cine_waveform_plan.c cine_scale.c cine_trace.c
// FROM: cine_drawn.c cine_cie.c cine_false_color.c cine_level_ranges_driver.c cine_markers.c cine_markers_plan.c
#include "fake_cine_page.h"

using testing::Values;
using testing::WithParamInterface;

constexpr int LONG_ENOUGH = 10100, NOT_LONG_ENOUGH = 9900, VERY_LONG = 50000;  // ms
constexpr char NOT_COME[] = "No diagram: It has not come. Off and On tries again.";

class MissingDiagram : public CinePage {
protected:
    MissingDiagram()
    {
        tick();
        setting(CINE_SET_SCOPE_REAR) = 1;
        tick();
    }
};

TEST_F(MissingDiagram, IsNotTalkedAboutTooEarly)
{
    pass_time(NOT_LONG_ENOUGH);

    EXPECT_EQ(ml.boxes, 0u);
}

TEST_F(MissingDiagram, IsTalkedAboutOnce)
{
    pass_time(VERY_LONG);

    EXPECT_EQ(ml.boxes, 1u);
    EXPECT_STREQ(ml.box, NOT_COME);
}

TEST_F(MissingDiagram, IsWrittenIntoTheLog)
{
    ml_wants.status = CINE_OTHER_SIZE;

    pass_time(LONG_ENOUGH);

    EXPECT_STREQ(ml_log, "no diagram after 10 s: Not with this movie size.");
}

TEST_F(MissingDiagram, IsNoneWhenItIsSwitchedOff)
{
    setting(CINE_SET_SCOPE_REAR) = 0;

    pass_time(VERY_LONG);

    EXPECT_EQ(ml.boxes, 0u);
}

// On since the last time: the module starts later than the clock of the camera.
TEST_F(CinePage, DiagramFromTheSettingsFileHasTheWholeWait)
{
    ml.clock = 12000;
    setting(CINE_SET_SCOPE_REAR) = 1;

    pass_time(NOT_LONG_ENOUGH);

    EXPECT_EQ(ml.boxes, 0u);
}

struct Why {
    const char *name;
    uint32_t status;
    int recording;
    const char *message;
};

class ReasonForNoDiagram : public MissingDiagram, public WithParamInterface<Why> {};

INSTANTIATE_TEST_SUITE_P(Is, ReasonForNoDiagram, Values(
    Why{"MovieSize", CINE_OTHER_SIZE, 0, "No diagram: Not with this movie size."},
    Why{"LiveViewNotOpenedAnew", CINE_NEXT_LIVE_VIEW, 0, "No diagram: Open and close the menu once."},
    Why{"LiveViewNotOpenedAnewInAClip", CINE_NEXT_LIVE_VIEW, 3, "No diagram: Comes after the clip."},
    Why{"SomethingOverThePicture", CINE_COVERED, 0, "No diagram: Something stands over the picture."},
    Why{"NotKnown", CINE_FINE, 0, NOT_COME}, Why{"NotSeenByTheTask", CINE_NOT_WANTED, 0, NOT_COME}), CaseName{});

TEST_P(ReasonForNoDiagram, IsNamed)
{
    ml_wants.status = GetParam().status;
    __recording = GetParam().recording;

    pass_time(LONG_ENOUGH);

    EXPECT_STREQ(ml.box, GetParam().message);
}

// ---- a new wish ----

TEST_F(MissingDiagram, IsTalkedAboutAgainAfterOffAndOn)
{
    pass_time(LONG_ENOUGH);
    setting(CINE_SET_SCOPE_REAR) = 0;
    tick();
    setting(CINE_SET_SCOPE_REAR) = 1;

    pass_time(LONG_ENOUGH);

    EXPECT_EQ(ml.boxes, 2u);
}

TEST_F(MissingDiagram, HasTheWholeWaitWhenAnotherOneIsChosen)
{
    pass_time(NOT_LONG_ENOUGH);
    setting(CINE_SET_SCOPE_KIND) = CINE_KIND_VECTOR;

    pass_time(NOT_LONG_ENOUGH);

    EXPECT_EQ(ml.boxes, 0u);
}

TEST_F(MissingDiagram, IsTalkedAboutAgainWhenAnotherOneIsChosen)
{
    pass_time(LONG_ENOUGH);
    setting(CINE_SET_SCOPE_KIND) = CINE_KIND_VECTOR;

    pass_time(LONG_ENOUGH);

    EXPECT_EQ(ml.boxes, 2u);
}

// ---- time in which no diagram can come ----

struct Pause {
    const char *name;
    void (*begin)(), (*end)();
};

class PauseOfTheLivePicture : public MissingDiagram, public WithParamInterface<Pause> {
protected:
    PauseOfTheLivePicture()
    {
        GetParam().begin();
        pass_time(VERY_LONG);
    }
};

INSTANTIATE_TEST_SUITE_P(By, PauseOfTheLivePicture, Values(
    Pause{"MagicLanternsMenu", [] { ml.menu_open = 1; }, [] { ml.menu_open = 0; }},
    Pause{"NoLiveView", [] { lv = 0; }, [] { lv = 1; }}, Pause{"PhotoMode", [] { ml.movie = 0; }, [] { ml.movie = 1; }},
    Pause{"TheOtherDisplay", [] { pc_display = 1; }, [] { pc_display = 0; }}), CaseName{});

TEST_P(PauseOfTheLivePicture, DoesNotCount)
{
    GetParam().end();

    pass_time(NOT_LONG_ENOUGH);

    EXPECT_EQ(ml.boxes, 0u);
}

TEST_P(PauseOfTheLivePicture, IsFollowedByTheWholeWait)
{
    GetParam().end();

    pass_time(LONG_ENOUGH);

    EXPECT_STREQ(ml.box, NOT_COME);
}

// ---- a diagram that was there ----

constexpr char HEAT[] = "No diagram: Canon warns of heat: starts again when it is over.";

struct Maker {
    const char *name;
    volatile uint32_t *shown;
};

class DiagramThatWasThere : public MissingDiagram, public WithParamInterface<Maker> {
protected:
    DiagramThatWasThere() { is_there(1); }
    static void is_there(uint32_t shown)
    {
        *GetParam().shown = shown;
        tick();
    }
};

INSTANTIATE_TEST_SUITE_P(MadeBy, DiagramThatWasThere, Values(
    Maker{"TheUnit", &cine_waveform_state.shown}, Maker{"TheProcessor", &cine_drawn.shown}), CaseName{});

TEST_P(DiagramThatWasThere, NeedsNoMessageWhileItStays)
{
    pass_time(VERY_LONG);

    EXPECT_EQ(ml.boxes, 0u);
}

// A window of Canon's can stay for long, and the user sees it.
TEST_P(DiagramThatWasThere, NeedsNoMessageWhenSomethingCoversIt)
{
    ml_wants.status = CINE_COVERED;
    is_there(0);

    pass_time(VERY_LONG);

    EXPECT_EQ(ml.boxes, 0u);
}

TEST_P(DiagramThatWasThere, IsTalkedAboutWhenItGoesForAnotherReason)
{
    ml_wants.status = CINE_HOT;
    is_there(0);

    pass_time(LONG_ENOUGH);

    EXPECT_STREQ(ml.box, HEAT);
}

TEST_P(DiagramThatWasThere, IsTalkedAboutEachTimeItGoes)
{
    ml_wants.status = CINE_HOT;
    is_there(0);
    pass_time(LONG_ENOUGH);
    is_there(1);
    is_there(0);

    pass_time(LONG_ENOUGH);

    EXPECT_EQ(ml.boxes, 2u);
}
