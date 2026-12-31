// The task of the module: when the live view is stopped for a change in Canon's program and when not, what each tool gets to do in a tick, and what
// the page Cine says meanwhile. The steps of a change are in test_cine_hooks_driver.cc.
// How to run it: README.md
// FROM: door_cine_canon_api.c
#include "case_name.h"
#include "fake_running_camera.h"
#include "mock_canon_program.h"

using testing::AllOf;
using testing::ElementsAre;
using testing::Ge;
using testing::Gt;
using testing::IsEmpty;
using testing::Le;
using testing::NiceMock;
using testing::Not;
using testing::SizeIs;
using testing::Values;
using testing::WithParamInterface;

constexpr uint32_t FINE = CINE_FINE;
constexpr uint32_t ON_BOTH = 3, STANDARD = 2;  // false color: on both displays, and its levels

static const struct cine_marker_settings markers_of_the_user = {};

class Task : public CanonsProgramTest {
protected:
    NiceMock<CanonProgram> canon;

    // A live view of a movie, which came before anything was wanted.
    void SetUp() override
    {
        CanonsProgramTest::SetUp();
        lv = 1;
        cine_opening.asked = cine_opening.answered = 1;
    }

    static void runs(int seconds) { door_task_until(camera.now + seconds * 1000); }
    static void diagram(uint32_t level, uint32_t type = CINE_LINE) { cine_waveform_want(level, type, 0); }
    static void waveform_on() { diagram(CINE_WANT_SHOW); }
    static void waveform_off() { diagram(CINE_WANT_OFF); }
    static void colors_on() { cine_false_color_want(ON_BOTH, STANDARD); }
    static void markers_on() { cine_markers_want(&markers_of_the_user); }
    static void markers_off() { cine_markers_want(nullptr); }
    // A menu that the user opens for a while.
    static void menu_for(int seconds)
    {
        camera.live_view_closes();
        runs(seconds);
        camera.live_view_opens();
    }
    static bool colors_are_in() { return hook_is_in(CINE_LEVEL_HOOK, door_hook(LEVEL_UNIT)); }
    static bool markers_are_in() { return hook_is_in(CINE_FRAMES_HOOK, door_hook(DRAW_FRAMES)); }
};

// ---- nothing is wanted ----

TEST_F(Task, WithoutAWishNothingIsChanged)
{
    runs(20);

    expect_no_change();
    EXPECT_THAT(camera.stops, IsEmpty());
    EXPECT_EQ(camera.calls.view, 0u);
    EXPECT_EQ(cine_waveform_status(), uint32_t{CINE_NOT_WANTED});
}

TEST_F(Task, LooksFiveTimesInASecondForAWish)
{
    runs(1);

    EXPECT_EQ(camera.slept, 200);
}

TEST_F(Task, PageAndLogHaveTheirStepInEachTick)
{
    door_task(5);

    EXPECT_EQ(camera.calls.page, 5u);
    EXPECT_EQ(camera.calls.log, 5u);
}

// ---- the waveform is switched on ----

TEST_F(Task, WaveformWaitsForTheNextLiveView)
{
    waveform_on();

    EXPECT_EQ(cine_opening.wanted, 1u);
    EXPECT_EQ(cine_waveform_status(), uint32_t{CINE_NEXT_LIVE_VIEW});
}

TEST_F(Task, WaveformComesWithOneStopOfTheLiveView)
{
    waveform_on();

    runs(20);

    EXPECT_THAT(camera.stops, ElementsAre("waveform"));
    EXPECT_TRUE(camera.unit_is_open);
    EXPECT_EQ(lv, 1);
    EXPECT_GT(camera.calls.unit_shown, 0u);
    EXPECT_EQ(cine_waveform_status(), FINE);
}

TEST_F(Task, FalseColorAndMarkersAreMadeReadyInTheSameStop)
{
    waveform_on();

    runs(3);

    EXPECT_THAT(camera.stops, ElementsAre("waveform"));
    EXPECT_TRUE(colors_are_in());
    EXPECT_TRUE(markers_are_in());
    EXPECT_EQ(camera.calls.colors, 0u);
    EXPECT_GT(camera.calls.markers, 0u);  // they draw the marks of Spot and Select Line
}

TEST_F(Task, ReportSaysWhatWasDone)
{
    waveform_on();
    runs(3);
    struct cine_told told;

    cine_waveform_report(&told);

    EXPECT_EQ(told.changed, 1u);
    EXPECT_EQ(told.level, uint32_t{CINE_WANT_SHOW});
    EXPECT_EQ(told.stops, 1u);
    EXPECT_EQ(told.ready, 0u);
    EXPECT_EQ(told.drawn, 0u);
    EXPECT_EQ(told.change_why, FINE);
}

TEST_F(Task, ReportHasTheDiagramAndWhatIsKnownOfCanonsProgram)
{
    camera.copies_known = false;
    diagram(CINE_WANT_SHOW, CINE_RGB);
    struct cine_told told;

    cine_waveform_report(&told);

    EXPECT_EQ(told.choice, uint32_t{CINE_RGB});
    EXPECT_EQ(told.menu, 1u);
    EXPECT_EQ(told.playback, 0u);
}

TEST_F(Task, ReportSaysHowFarEachOtherChangeIs)
{
    camera.refusal = {"apply", 1};
    markers_on();
    runs(5);
    cine_menu_want(1, 1);
    struct cine_told told;

    cine_waveform_report(&told);

    EXPECT_EQ(told.wanted[CINE_HOOK_MARKERS], 1u);
    EXPECT_EQ(told.in[CINE_HOOK_MARKERS], 0u);
    EXPECT_EQ(told.why[CINE_HOOK_MARKERS], uint32_t{CINE_NO_PATCH});
    EXPECT_EQ(told.wanted[CINE_HOOK_MENU_TEXT], 1u);
    EXPECT_EQ(told.why[CINE_HOOK_MENU_TEXT], FINE);
    EXPECT_EQ(told.wanted[CINE_HOOK_COLOURS], 0u);
}

TEST_F(Task, ReportSaysWhichChangesAreMade)
{
    markers_on();
    runs(5);
    struct cine_told told;

    cine_waveform_report(&told);

    EXPECT_EQ(told.in[CINE_HOOK_MARKERS], 1u);
    EXPECT_EQ(told.why[CINE_HOOK_MARKERS], FINE);
    EXPECT_EQ(told.in[CINE_HOOK_MENU_TEXT], 0u);
}

TEST_F(Task, WaveformIsNotForPhotos)
{
    camera.movie = 0;
    waveform_on();

    runs(10);
    menu_for(2);

    expect_no_change();
    EXPECT_THAT(camera.stops, IsEmpty());
    EXPECT_EQ(cine_waveform_status(), uint32_t{CINE_PHOTO});
}

TEST_F(Task, WaveformComesWhenPhotoModeIsLeft)
{
    camera.movie = 0;
    waveform_on();
    runs(10);
    camera.movie = 1;

    runs(5);

    EXPECT_EQ(cine_waveform_status(), FINE);
}

// ---- the user opens a menu: no stop of ours is needed ----

TEST_F(Task, NothingIsChangedInTheFirstHalfSecondOfAMenu)
{
    camera.live_view_closes();
    waveform_on();

    door_task(20);  // 400 ms

    expect_no_change();
}

TEST_F(Task, ChangeIsMadeInAMenuWithoutAStop)
{
    camera.live_view_closes();
    waveform_on();
    runs(1);
    camera.live_view_opens();

    runs(1);

    EXPECT_TRUE(camera.unit_is_open);
    EXPECT_THAT(camera.stops, IsEmpty());
    EXPECT_EQ(cine_waveform_status(), FINE);
}

TEST_F(Task, LiveViewThatIsBackEarlyGetsAnotherChange)
{
    camera.live_view_closes();
    camera.view_is_back_early = true;
    waveform_on();
    markers_on();

    runs(10);

    EXPECT_EQ(cine_waveform_status(), FINE);
    EXPECT_EQ(cine_markers_status(), FINE);
}

TEST_F(Task, EachChangeIsMadeOnlyOnce)
{
    waveform_on();
    markers_on();
    cine_menu_want(1, 1);
    menu_for(10);
    const std::vector<std::string> steps_of_the_first_menu = camera.steps;

    menu_for(10);

    EXPECT_THAT(steps_of_the_first_menu, Not(IsEmpty()));
    EXPECT_EQ(camera.steps, steps_of_the_first_menu);
}

// There Canon's highlight alert uses the same ranges of the display.
TEST_F(Task, NothingIsChangedInPlaybackHoweverLongItTakes)
{
    camera.picture_opens();
    waveform_on();
    colors_on();
    markers_on();
    cine_menu_want(1, 1);

    runs(60);

    expect_no_change();
    EXPECT_EQ(cine_waveform_status(), uint32_t{CINE_NEXT_LIVE_VIEW});
    EXPECT_EQ(cine_menu_status(), uint32_t{CINE_NEXT_LIVE_VIEW});
}

TEST_F(Task, ChangesAreMadeAfterPlayback)
{
    camera.picture_opens();
    waveform_on();
    colors_on();
    markers_on();
    runs(60);
    camera.picture_closes();

    runs(8);

    EXPECT_THAT(camera.stops, ElementsAre("waveform"));
    EXPECT_EQ(cine_waveform_status(), FINE);
    EXPECT_EQ(cine_false_color_status(), FINE);
    EXPECT_EQ(cine_markers_status(), FINE);
}

// ---- a stop that does not come ----

TEST_F(Task, StopThatIsAlwaysLostIsAskedForThreeTimes)
{
    camera.loses_stops = true;
    waveform_on();

    runs(60);

    EXPECT_THAT(camera.stops, ElementsAre("waveform", "waveform", "waveform"));
    EXPECT_EQ(cine_waveform_status(), uint32_t{CINE_NEXT_LIVE_VIEW});
}

TEST_F(Task, OffAndOnAfterThreeLostStopsTriesAgain)
{
    camera.loses_stops = true;
    waveform_on();
    runs(60);
    camera.loses_stops = false;
    waveform_off();
    waveform_on();

    runs(6);

    EXPECT_THAT(camera.stops, SizeIs(4));
    EXPECT_EQ(cine_waveform_status(), FINE);
}

TEST_F(Task, StopThatIsLostOnceComesAgainAfterFiveSeconds)
{
    camera.loses_stops = true;
    waveform_on();
    runs(4);
    EXPECT_THAT(camera.stops, SizeIs(1));
    camera.loses_stops = false;

    runs(4);

    EXPECT_THAT(camera.stops, SizeIs(2));
    EXPECT_EQ(cine_waveform_status(), FINE);
}

TEST_F(Task, StopThatIsRefusedDoesNotCount)
{
    camera.refuses_stops = true;
    waveform_on();
    door_task(5);
    EXPECT_THAT(camera.stops, SizeIs(5));
    camera.refuses_stops = false;

    runs(4);

    EXPECT_EQ(cine_waveform_status(), FINE);
}

// ---- the waveform is on ----

class WaveformIsOn : public Task {
protected:
    void SetUp() override
    {
        Task::SetUp();
        waveform_on();
        runs(4);
        ASSERT_EQ(cine_waveform_status(), FINE);
        camera.stops.clear();
    }
};

TEST_F(WaveformIsOn, TaskMakesFiftyStepsInASecond) { EXPECT_EQ(camera.slept, 20); }

TEST_F(WaveformIsOn, UnitGetsTheChosenDiagram)
{
    diagram(CINE_WANT_SHOW, CINE_RGB);

    runs(1);

    EXPECT_EQ(camera.given.unit_choice, uint32_t{CINE_RGB});
}

TEST_F(WaveformIsOn, OffEndsItsSteps)
{
    waveform_off();
    camera.calls = {};

    runs(2);

    EXPECT_EQ(camera.calls.unit_shown, 0u);
    EXPECT_EQ(cine_opening.wanted, 0u);
    EXPECT_EQ(cine_waveform_status(), uint32_t{CINE_NOT_WANTED});
}

TEST_F(WaveformIsOn, OnAgainNeedsNoStop)
{
    waveform_off();
    runs(2);
    diagram(CINE_WANT_SHOW, CINE_RGB);
    camera.calls = {};

    runs(2);

    EXPECT_GT(camera.calls.unit_shown, 0u);
    EXPECT_THAT(camera.stops, IsEmpty());
    EXPECT_EQ(cine_waveform_status(), FINE);
}

TEST_F(WaveformIsOn, FalseColorAndMarkersCanBeSwitchedOnInAClip)
{
    RECORDING = 1;
    colors_on();
    markers_on();

    runs(5);

    EXPECT_GT(camera.calls.colors, 0u);
    EXPECT_EQ(camera.markers, &markers_of_the_user);
    EXPECT_EQ(cine_markers_status(), FINE);
}

struct Covered {
    const char *name;
    uint32_t hide;    // the user's choice
    uint32_t covers;  // our diagram lies over it
    bool goes;
};
class CanonsHistogram : public WaveformIsOn, public WithParamInterface<Covered> {};

INSTANTIATE_TEST_SUITE_P(When, CanonsHistogram, Values(
    Covered{"CoveredAndChosen", 1, 1, true}, Covered{"NotCovered", 1, 0, false}, Covered{"NotChosen", 0, 1, false}), CaseName{});

TEST_P(CanonsHistogram, GoesOnlyWhereTheDiagramLiesOverIt)
{
    camera.diagram_covers_histogram = GetParam().covers;
    cine_waveform_want(CINE_WANT_SHOW, CINE_LINE, GetParam().hide);
    camera.calls = {};

    runs(1);

    EXPECT_EQ(camera.calls.histogram_covered > 0, GetParam().goes);
    EXPECT_GT(camera.calls.histogram_diagram_there, 0u);
    EXPECT_GT(camera.calls.histogram_diagram_coming, 0u);
}

struct Obstacle {
    const char *name;
    void (*comes)();
    void (*goes)();
    uint32_t why;
};
class InTheWayOfTheWaveform : public WaveformIsOn, public WithParamInterface<Obstacle> {};

INSTANTIATE_TEST_SUITE_P(Is, InTheWayOfTheWaveform, Values(
    Obstacle{"NoMap", [] { cine_waveform_state.why = CINE_NO_MAP; }, [] { cine_waveform_state.why = CINE_FINE; }, CINE_NO_MAP},
    Obstacle{"PhotoMode", [] { camera.movie = 0; }, [] { camera.movie = 1; }, CINE_PHOTO},
    Obstacle{"Hdr", [] { camera.view_why_not = CINE_HDR; }, [] { camera.view_why_not = 0; }, CINE_HDR},
    Obstacle{"AMovieThatDoesNotPassTheUnit", [] { camera.other_way = 1; }, [] { camera.other_way = 0; }, CINE_OTHER_SIZE},
    Obstacle{"SomethingOverThePictureForAMoment", [] { camera.idle = 0; }, [] { camera.idle = 1; }, CINE_FINE}), CaseName{});

TEST_P(InTheWayOfTheWaveform, PageSaysIt)
{
    GetParam().comes();

    runs(1);

    EXPECT_EQ(cine_waveform_status(), GetParam().why);
}

TEST_P(InTheWayOfTheWaveform, NoStopIsMadeForIt)
{
    GetParam().comes();

    runs(20);

    EXPECT_THAT(camera.stops, IsEmpty());
}

TEST_P(InTheWayOfTheWaveform, EndsByItself)
{
    GetParam().comes();
    runs(20);
    GetParam().goes();

    runs(1);

    EXPECT_EQ(cine_waveform_status(), FINE);
}

// Another stop would change nothing.
TEST_F(WaveformIsOn, LiveViewThatWasAskedAndSaidNoIsNotStopped)
{
    cine_opening.given = 0;
    cine_opening.why = CINE_HOT;
    camera.unit_is_open = false;

    runs(20);

    EXPECT_THAT(camera.stops, IsEmpty());
    EXPECT_EQ(cine_waveform_status(), uint32_t{CINE_HOT});
}

// ---- clips ----

// Canon opens another live view for the clip, and that one got no unit.
class LiveViewOfAClip : public WaveformIsOn {
protected:
    void SetUp() override
    {
        WaveformIsOn::SetUp();
        RECORDING = 1;
        camera.live_view_opens();
        ASSERT_FALSE(camera.unit_is_open);
    }
};

TEST_F(LiveViewOfAClip, IsNotStoppedInTheClip)
{
    runs(20);

    EXPECT_THAT(camera.stops, IsEmpty());
    EXPECT_EQ(cine_waveform_status(), uint32_t{CINE_BUSY});
}

TEST_F(LiveViewOfAClip, IsStoppedOnceAfterTheClipIsWritten)
{
    runs(20);
    RECORDING = 0;
    camera.busy = 1;
    runs(3);
    EXPECT_THAT(camera.stops, IsEmpty());
    camera.busy = 0;

    runs(20);

    EXPECT_THAT(camera.stops, ElementsAre("waveform"));
    EXPECT_TRUE(camera.unit_is_open);
    EXPECT_EQ(cine_waveform_status(), FINE);
}

TEST_F(WaveformIsOn, ClipWithTheUnitOpenNeedsNoStopAfterwards)
{
    RECORDING = 1;
    runs(5);
    RECORDING = 0;

    runs(10);

    EXPECT_THAT(camera.stops, IsEmpty());
    EXPECT_EQ(cine_waveform_status(), FINE);
}

TEST_F(WaveformIsOn, ClipLongAgoIsNoReasonForAStop)
{
    RECORDING = 1;
    runs(5);
    RECORDING = 0;
    runs(10);
    cine_opening.why = CINE_BUSY;
    cine_opening.answered = cine_opening.answered + 1;
    camera.unit_is_open = false;

    runs(10);

    EXPECT_THAT(camera.stops, IsEmpty());
}

// ---- the unit only has to be ready, for a diagram that is switched on in a clip ----

class OnlyReady : public Task {
protected:
    void SetUp() override
    {
        Task::SetUp();
        diagram(CINE_WANT_OFF | CINE_READY_FOR_CLIP);
    }
};

TEST_F(OnlyReady, NeedsNoStop)
{
    runs(20);

    EXPECT_EQ(cine_opening.wanted, 1u);
    EXPECT_THAT(camera.stops, IsEmpty());
    expect_no_change();
}

TEST_F(OnlyReady, UnitOpensAfterAMenuAndShowsNothing)
{
    menu_for(1);

    runs(1);

    EXPECT_TRUE(camera.unit_is_open);
    EXPECT_EQ(camera.calls.unit_shown, 0u);
    EXPECT_EQ(camera.calls.playback_wanted, 0u);
}

TEST_F(OnlyReady, DiagramComesInAClip)
{
    menu_for(1);
    RECORDING = 1;
    diagram(CINE_WANT_SHOW | CINE_READY_FOR_CLIP);

    runs(5);

    EXPECT_GT(camera.calls.unit_shown, 0u);
    EXPECT_EQ(cine_waveform_status(), FINE);
}

TEST_F(OnlyReady, UnitStaysOpenWhenTheDiagramIsSwitchedOff)
{
    menu_for(1);
    diagram(CINE_WANT_SHOW | CINE_READY_FOR_CLIP);
    runs(5);
    diagram(CINE_WANT_OFF | CINE_READY_FOR_CLIP);
    camera.calls = {};

    runs(10);

    EXPECT_EQ(camera.calls.unit_shown, 0u);
    EXPECT_EQ(cine_opening.wanted, 1u);
    EXPECT_TRUE(camera.unit_is_open);
}

TEST_F(OnlyReady, StaysReadyWhileTheProcessorDraws)
{
    diagram(CINE_WANT_SHOW | CINE_READY_FOR_CLIP, CINE_HISTOGRAM);

    runs(10);

    EXPECT_EQ(cine_opening.wanted, 1u);
    EXPECT_GT(camera.calls.drawn_shown, 0u);
    EXPECT_THAT(camera.stops, IsEmpty());
}

TEST_F(OnlyReady, OffIsOff)
{
    waveform_off();

    menu_for(3);

    EXPECT_EQ(cine_opening.wanted, 0u);
    expect_no_change();
}

TEST_F(OnlyReady, DiagramThatIsWantedNowGetsItsStop)
{
    diagram(CINE_WANT_SHOW | CINE_READY_FOR_CLIP);
    EXPECT_EQ(cine_waveform_status(), uint32_t{CINE_NEXT_LIVE_VIEW});

    runs(5);

    EXPECT_THAT(camera.stops, ElementsAre("waveform"));
    EXPECT_EQ(cine_waveform_status(), FINE);
}

// What a live view said while nothing was wanted is old.
TEST_F(OnlyReady, DiagramGetsItsStopAlsoWhenTheLastLiveViewSaidNo)
{
    camera.live_view_closes();
    runs(1);
    camera.busy = 1;
    camera.live_view_opens();
    camera.busy = 0;
    runs(20);
    EXPECT_THAT(camera.stops, IsEmpty());
    diagram(CINE_WANT_SHOW | CINE_READY_FOR_CLIP);

    runs(5);

    EXPECT_THAT(camera.stops, ElementsAre("waveform"));
    EXPECT_EQ(cine_waveform_status(), FINE);
}

// ---- Magic Lantern refuses a change ----

struct Refused {
    const char *name;
    void (*comes)();
    uint32_t why;
};
static void nothing_is_refused()
{
    camera.refusal = {};
    camera.core = 0;
    is_cpu1_ready = 1;
}

static const auto REFUSALS_OF_ALL = Values(
    Refused{"Convert", [] { camera.refusal = {"convert", 1}; }, CINE_NO_PATCH}, Refused{"Reserve", [] { camera.refusal = {"reserve", 1}; }, CINE_NO_PATCH},
    Refused{"Page", [] { camera.refusal = {"remap", 1}; }, CINE_NO_PATCH}, Refused{"Apply", [] { camera.refusal = {"apply", 1}; }, CINE_NO_PATCH},
    Refused{"WrongCore", [] { camera.core = 1; }, CINE_NO_PATCH}, Refused{"OtherCoreOff", [] { is_cpu1_ready = 0; }, CINE_NO_PATCH});

class RefusedWaveform : public Task, public WithParamInterface<Refused> {
protected:
    void SetUp() override
    {
        Task::SetUp();
        GetParam().comes();
        waveform_on();
        runs(30);
        nothing_is_refused();
    }
};

INSTANTIATE_TEST_SUITE_P(By, RefusedWaveform, REFUSALS_OF_ALL, CaseName{});
INSTANTIATE_TEST_SUITE_P(ByLists, RefusedWaveform, Values(Refused{"Lists", [] { camera.refusal = {"lists", 1}; }, CINE_OTHER_PROGRAM}), CaseName{});

TEST_P(RefusedWaveform, LeavesEverythingAsItIs)
{
    expect_no_change();
    EXPECT_EQ(lv, 1);
    EXPECT_EQ(camera.calls.unit, 0u);
    EXPECT_EQ(cine_waveform_status(), GetParam().why);
}

TEST_P(RefusedWaveform, IsNotTriedAgainByItself)
{
    runs(10);

    EXPECT_THAT(camera.stops, ElementsAre("waveform"));
    expect_no_change();
}

TEST_P(RefusedWaveform, IsTriedAgainAfterOffAndOn)
{
    waveform_off();
    waveform_on();

    runs(5);

    EXPECT_EQ(cine_waveform_status(), FINE);
}

TEST_P(RefusedWaveform, FalseColorAndMarkersStillWork)
{
    colors_on();
    markers_on();

    runs(3);

    EXPECT_EQ(cine_false_color_status(), FINE);
    EXPECT_EQ(cine_markers_status(), FINE);
    expect_no_change_for_the_waveform();
}

class RefusedMarkers : public Task, public WithParamInterface<Refused> {
protected:
    void SetUp() override
    {
        Task::SetUp();
        GetParam().comes();
        markers_on();
        runs(20);
        nothing_is_refused();
    }
};

INSTANTIATE_TEST_SUITE_P(By, RefusedMarkers, REFUSALS_OF_ALL, CaseName{});

TEST_P(RefusedMarkers, LeaveEverythingAsItIs)
{
    runs(10);

    expect_no_change();
    EXPECT_THAT(camera.stops, ElementsAre("markers"));
    EXPECT_EQ(camera.calls.markers, 0u);
    EXPECT_EQ(cine_markers_status(), GetParam().why);
}

TEST_P(RefusedMarkers, AreTriedAgainAfterOffAndOn)
{
    markers_off();
    markers_on();

    runs(5);

    EXPECT_EQ(cine_markers_status(), FINE);
}

// Its wish is a new one for them too.
TEST_P(RefusedMarkers, AreTriedAgainWithTheWaveform)
{
    waveform_on();

    runs(5);

    EXPECT_EQ(cine_waveform_status(), FINE);
    EXPECT_EQ(cine_markers_status(), FINE);
    EXPECT_GT(camera.calls.markers, 0u);
}

TEST_F(Task, ReportHasTheStepThatWasRefused)
{
    camera.refusal = {"apply", 9};
    waveform_on();
    runs(3);
    struct cine_told told;

    cine_waveform_report(&told);

    EXPECT_EQ(told.changed, 0u);
    EXPECT_EQ(told.change_why, uint32_t{CINE_NO_PATCH});
    EXPECT_EQ(told.refused, 3u);
    EXPECT_EQ(told.error, 9);
    EXPECT_NE(told.address, 0u);
}

// The other core does not come in time, twice. The wish stays.
class BusyCore : public Task, public WithParamInterface<const char *> {};

INSTANTIATE_TEST_SUITE_P(In, BusyCore, Values("remap", "apply"));

TEST_P(BusyCore, ThirdTryIsMadeInTheSameStop)
{
    camera.refusal = {GetParam(), E_PATCH_CPU1_SUSPEND_FAIL, 1, 2};
    markers_on();

    runs(10);

    EXPECT_THAT(camera.stops, ElementsAre("markers"));
    EXPECT_EQ(cine_markers_status(), FINE);
}

// ---- another program of Canon's ----

class AnotherProgram : public Task {
protected:
    void SetUp() override
    {
        Task::SetUp();
        camera.program_known = false;
    }
};

TEST_F(AnotherProgram, HasNoWaveform)
{
    waveform_on();

    runs(5);

    expect_no_change();
    EXPECT_EQ(cine_waveform_status(), uint32_t{CINE_OTHER_PROGRAM});
}

TEST_F(AnotherProgram, HasNoDrawnDiagram)
{
    diagram(CINE_WANT_SHOW, CINE_HISTOGRAM);

    runs(5);

    EXPECT_EQ(camera.calls.drawn, 0u);
    EXPECT_EQ(cine_waveform_status(), uint32_t{CINE_OTHER_PROGRAM});
}

TEST_F(AnotherProgram, HasNoEntryInCanonsMenu)
{
    cine_menu_want(1, 1);

    menu_for(3);

    expect_no_change();
    EXPECT_EQ(camera.calls.row, 0u);
    EXPECT_EQ(cine_menu_status(), uint32_t{CINE_OTHER_PROGRAM});
}

// ---- the diagrams that the processor draws ----

class DrawnDiagram : public Task {
protected:
    void SetUp() override
    {
        Task::SetUp();
        diagram(CINE_WANT_SHOW, CINE_HISTOGRAM);
    }
};

TEST_F(DrawnDiagram, NeedsNoChangeAndNoStop)
{
    runs(3);

    EXPECT_GT(camera.calls.drawn_shown, 0u);
    EXPECT_EQ(camera.calls.unit, 0u);
    EXPECT_EQ(cine_opening.wanted, 0u);
    EXPECT_THAT(camera.stops, IsEmpty());
    expect_no_change();
    EXPECT_EQ(cine_waveform_status(), FINE);
}

TEST_F(DrawnDiagram, IsTheChosenOneAlsoInPlayback)
{
    diagram(CINE_WANT_SHOW, CINE_CIE);

    runs(1);

    EXPECT_EQ(camera.given.drawn_choice, uint32_t{CINE_CIE});
    EXPECT_EQ(camera.given.playback_choice, uint32_t{CINE_CIE});
}

TEST_F(DrawnDiagram, CoversCanonsHistogramToo)
{
    cine_waveform_want(CINE_WANT_SHOW, CINE_HISTOGRAM, 1);

    runs(3);

    EXPECT_GT(camera.calls.histogram_covered, 0u);
    EXPECT_GT(camera.calls.histogram_diagram_coming, 0u);
}

class InTheWayOfADrawnDiagram : public DrawnDiagram, public WithParamInterface<Obstacle> {};

INSTANTIATE_TEST_SUITE_P(Is, InTheWayOfADrawnDiagram, Values(
    Obstacle{"NoCount", [] { cine_drawn.why = CINE_NO_COUNT; }, [] { cine_drawn.why = 0; }, CINE_NO_COUNT},
    Obstacle{"ACable", [] { camera.view_why_not = CINE_CABLE; }, [] { camera.view_why_not = 0; }, CINE_CABLE},
    Obstacle{"PhotoMode", [] { camera.movie = 0; }, [] { camera.movie = 1; }, CINE_PHOTO},
    Obstacle{"NoLiveView", [] { lv = 0; }, [] { lv = 1; }, CINE_FINE}), CaseName{});

TEST_P(InTheWayOfADrawnDiagram, PageSaysIt)
{
    GetParam().comes();

    runs(1);

    EXPECT_EQ(cine_waveform_status(), GetParam().why);
}

TEST_P(InTheWayOfADrawnDiagram, EndsByItself)
{
    GetParam().comes();
    runs(20);
    GetParam().goes();

    runs(1);

    EXPECT_EQ(cine_waveform_status(), FINE);
}

TEST_F(DrawnDiagram, HasOneMoreStepToTakeItOff)
{
    runs(1);
    camera.after(500, [] {
        waveform_off();
        camera.calls = {};
    });

    runs(3);

    EXPECT_GT(camera.calls.drawn, 0u);
    EXPECT_LT(camera.calls.drawn, 4u);
    EXPECT_EQ(camera.calls.drawn_shown, 0u);
    EXPECT_EQ(camera.slept, 200);
}

TEST_F(DrawnDiagram, MemoryForItsCountsGoesBackAfterIt)
{
    cine_canon.counts(1);
    camera.after(500, waveform_off);

    runs(3);

    EXPECT_EQ(camera.memory_in_use, 0);
}

TEST_F(WaveformIsOn, UnitStaysOpenWhileTheProcessorDraws)
{
    diagram(CINE_WANT_SHOW, CINE_CIE);
    camera.calls = {};

    runs(1);

    EXPECT_EQ(cine_opening.wanted, 1u);
    EXPECT_EQ(camera.calls.unit_shown, 0u);
    EXPECT_GT(camera.calls.drawn_shown, 0u);
}

TEST_F(WaveformIsOn, WaveformIsBackAfterADrawnDiagramWithoutAStop)
{
    diagram(CINE_WANT_SHOW, CINE_CIE);
    runs(1);
    waveform_on();
    camera.calls = {};

    runs(1);

    EXPECT_GT(camera.calls.unit_shown, 0u);
    EXPECT_THAT(camera.stops, IsEmpty());
}

// ---- memory that Canon uses ----

class MemoryInUse : public Task, public WithParamInterface<uint32_t> {
protected:
    void SetUp() override
    {
        Task::SetUp();
        camera.memory_why_not = CINE_MEMORY_TAKEN;
    }
};

INSTANTIATE_TEST_SUITE_P(Type, MemoryInUse, Values(CINE_LINE, CINE_HISTOGRAM));

TEST_P(MemoryInUse, HasNoDiagram)
{
    diagram(CINE_WANT_SHOW | CINE_READY_FOR_CLIP, GetParam());

    runs(3);
    menu_for(3);

    expect_no_change();
    EXPECT_EQ(camera.calls.drawn, 0u);
    EXPECT_EQ(cine_opening.wanted, 0u);
    EXPECT_EQ(cine_waveform_status(), uint32_t{CINE_MEMORY_TAKEN});
}

TEST_P(MemoryInUse, DiagramComesWhenItIsFree)
{
    diagram(CINE_WANT_SHOW, GetParam());
    runs(3);
    camera.memory_why_not = 0;
    diagram(CINE_WANT_SHOW, GetParam());

    runs(5);

    EXPECT_GT(camera.calls.drawn_shown + camera.calls.unit_shown, 0u);
    EXPECT_EQ(cine_waveform_status(), FINE);
}

// ---- playback ----

TEST_F(DrawnDiagram, IsWantedInPlaybackToo)
{
    camera.live_view_closes();

    runs(1);

    EXPECT_GT(camera.calls.playback_wanted, 0u);
}

TEST_F(DrawnDiagram, IsNotOverMagicLanternsMenuInPlayback)
{
    camera.live_view_closes();
    camera.ml_menu = 1;

    runs(1);

    EXPECT_GT(camera.calls.playback, 0u);
    EXPECT_EQ(camera.calls.playback_wanted, 0u);
}

TEST_F(DrawnDiagram, OffEndsTheStepsOfPlayback)
{
    camera.live_view_closes();
    runs(1);
    waveform_off();
    camera.calls = {};

    runs(1);

    EXPECT_EQ(camera.calls.playback, 0u);
}

TEST_F(Task, DiagramOfPlaybackIsTakenOffAlsoWhenNoneIsWanted)
{
    cine_playback.shown = 1;

    runs(1);

    EXPECT_GT(camera.calls.playback, 0u);
    EXPECT_EQ(camera.calls.playback_wanted, 0u);
    EXPECT_EQ(camera.slept, 20);
}

TEST_F(DrawnDiagram, PlaybackHasNoneWithoutCanonsCopy)
{
    camera.copies_known = false;

    runs(1);

    EXPECT_EQ(camera.calls.playback, 0u);
    EXPECT_GT(camera.calls.drawn_shown, 0u);
}

// ---- false color and markers ----

TEST_F(Task, FalseColorAndMarkersHaveNothingInTheirWayWhenTheyAreOff)
{
    EXPECT_EQ(cine_false_color_status(), FINE);
    EXPECT_EQ(cine_markers_status(), FINE);
}

TEST_F(Task, FalseColorAndMarkersTakeOneStopTogether)
{
    colors_on();
    markers_on();
    EXPECT_EQ(cine_false_color_status(), uint32_t{CINE_NEXT_LIVE_VIEW});
    EXPECT_EQ(cine_markers_status(), uint32_t{CINE_NEXT_LIVE_VIEW});

    runs(3);

    EXPECT_THAT(camera.stops, ElementsAre("markers"));
    EXPECT_TRUE(colors_are_in());
    EXPECT_TRUE(markers_are_in());
    expect_no_change_for_the_waveform();
}

class ColorsAndMarkersAreOn : public Task {
protected:
    void SetUp() override
    {
        Task::SetUp();
        colors_on();
        markers_on();
        runs(3);
        camera.stops.clear();
    }
};

TEST_F(ColorsAndMarkersAreOn, HaveTheirSteps)
{
    EXPECT_GT(camera.calls.colors, 0u);
    EXPECT_EQ(camera.given.color_levels, STANDARD);
    EXPECT_EQ(camera.markers, &markers_of_the_user);
    EXPECT_EQ(cine_false_color_status(), FINE);
    EXPECT_EQ(cine_markers_status(), FINE);
}

TEST_F(ColorsAndMarkersAreOn, OffKeepsTheHooksAndPaintsNothing)
{
    cine_false_color_want(0, STANDARD);
    markers_off();
    camera.calls = {};

    runs(1);

    const struct cine_marker_settings none = {};
    EXPECT_TRUE(colors_are_in());
    EXPECT_EQ(camera.calls.colors, 0u);
    EXPECT_GT(camera.calls.markers, 0u);  // so that they can clean up
    EXPECT_EQ(memcmp(camera.markers, &none, sizeof(none)), 0);
}

TEST_F(ColorsAndMarkersAreOn, OnAgainNeedsNoStop)
{
    markers_off();
    runs(1);
    markers_on();

    runs(10);

    EXPECT_THAT(camera.stops, IsEmpty());
    EXPECT_EQ(camera.markers, &markers_of_the_user);
}

TEST_F(ColorsAndMarkersAreOn, PageSaysWhatIsInTheWayOfFalseColor)
{
    cine_false_color.why = CINE_OTHER_PICTURE;

    EXPECT_EQ(cine_false_color_status(), uint32_t{CINE_OTHER_PICTURE});
}

TEST_F(ColorsAndMarkersAreOn, WithoutALiveViewNothingIsInTheWayOfFalseColor)
{
    cine_false_color.why = CINE_OTHER_PICTURE;
    lv = 0;

    EXPECT_EQ(cine_false_color_status(), FINE);
}

TEST_F(ColorsAndMarkersAreOn, FalseColorIsNotForPhotos)
{
    camera.movie = 0;

    EXPECT_EQ(cine_false_color_status(), uint32_t{CINE_PHOTO});
}

struct Photos {
    const char *name;
    uint32_t show;
    int stops;
    uint32_t why;
};
class FalseColorInPhotoMode : public Task, public WithParamInterface<Photos> {};

INSTANTIATE_TEST_SUITE_P(Of, FalseColorInPhotoMode, Values(
    Photos{"MoviesOnly", ON_BOTH, 0, CINE_PHOTO}, Photos{"AButtonThatDoesNothingThere", CINE_COLOURS_READY, 0, CINE_PHOTO},
    Photos{"PhotosToo", ON_BOTH | CINE_IN_PHOTOS, 1, CINE_FINE}, Photos{"OffButForPhotosToo", CINE_IN_PHOTOS, 0, CINE_FINE}), CaseName{});

TEST_P(FalseColorInPhotoMode, HasAStopOnlyWhenItIsForPhotosToo)
{
    camera.movie = 0;
    cine_false_color_want(GetParam().show, STANDARD);

    runs(10);

    EXPECT_THAT(camera.stops, SizeIs(GetParam().stops));
    EXPECT_EQ(cine_false_color_status(), GetParam().why);
}

// A button can switch false color on, also in a clip, which allows no change.
TEST_F(Task, FalseColorIsMadeReadyForItsButton)
{
    cine_false_color_want(CINE_COLOURS_READY, STANDARD);

    runs(5);

    EXPECT_TRUE(colors_are_in());
    EXPECT_EQ(camera.calls.colors, 0u);  // and paints nothing
}

TEST_F(Task, ButtonSwitchesFalseColorOnInAClip)
{
    cine_false_color_want(CINE_COLOURS_READY, STANDARD);
    runs(5);
    RECORDING = 1;
    cine_false_color_want(ON_BOTH | CINE_COLOURS_READY, STANDARD);

    runs(1);

    EXPECT_GT(camera.calls.colors, 0u);
    EXPECT_EQ(cine_false_color_status(), FINE);
}

TEST_F(Task, MarkersWaitUntilTheClipIsWritten)
{
    RECORDING = 1;
    markers_on();
    runs(10);
    RECORDING = 0;
    camera.busy = 1;
    runs(5);
    EXPECT_THAT(camera.stops, IsEmpty());
    camera.busy = 0;

    runs(3);

    EXPECT_THAT(camera.stops, ElementsAre("markers"));
    EXPECT_EQ(cine_markers_status(), FINE);
}

TEST_F(Task, LostStopOfTheMarkersIsAskedForThreeTimes)
{
    camera.loses_stops = true;
    markers_on();

    runs(60);

    EXPECT_THAT(camera.stops, ElementsAre("markers", "markers", "markers"));
    EXPECT_EQ(cine_markers_status(), uint32_t{CINE_NEXT_LIVE_VIEW});
}

TEST_F(Task, LostStopOfTheMarkersComesAgainAfterFiveSeconds)
{
    camera.loses_stops = true;
    markers_on();

    runs(4);
    EXPECT_THAT(camera.stops, SizeIs(1));
    runs(4);
    EXPECT_THAT(camera.stops, SizeIs(2));
}

TEST_F(Task, OffAndOnAfterThreeLostStopsOfTheMarkersTriesAgain)
{
    camera.loses_stops = true;
    markers_on();
    runs(60);
    camera.loses_stops = false;
    markers_off();
    markers_on();

    runs(3);

    EXPECT_EQ(cine_markers_status(), FINE);
}

// ---- the entry in Canon's menu, and the quick row ----

class EntryInCanonsMenu : public Task {
protected:
    void SetUp() override
    {
        Task::SetUp();
        cine_menu_want(1, 1);
    }
};

TEST_F(EntryInCanonsMenu, IsNoReasonToStopTheLiveView)
{
    runs(5);

    EXPECT_THAT(camera.stops, IsEmpty());
    expect_no_change();
    EXPECT_EQ(cine_menu_is_hooked(), 0u);
    EXPECT_EQ(cine_menu_status(), uint32_t{CINE_NEXT_LIVE_VIEW});
}

TEST_F(EntryInCanonsMenu, ComesWithTheFirstMenu)
{
    menu_for(3);

    EXPECT_EQ(cine_menu_is_hooked(), 1u);
    EXPECT_EQ(cine_menu_status(), FINE);
}

TEST_F(EntryInCanonsMenu, ComesInTheFirstMenuAfterPlayback)
{
    camera.picture_opens();
    runs(60);
    PLAY_OR_QR_MODE = 0;

    runs(3);

    EXPECT_EQ(cine_menu_is_hooked(), 1u);
}

struct Late {
    const char *name;
    void (*comes)();
    void (*goes)();
};
class EntryHasToWait : public EntryInCanonsMenu, public WithParamInterface<Late> {
protected:
    void SetUp() override
    {
        EntryInCanonsMenu::SetUp();
        GetParam().comes();
        camera.live_view_closes();
        runs(5);
    }
};

INSTANTIATE_TEST_SUITE_P(For, EntryHasToWait, Values(
    Late{"ATimerThatCanonRefuses", [] { camera.timer_answer = 0x17; }, [] { camera.timer_answer = 0x24; }},
    Late{"FreeTimers", [] { camera.free_timers = 8; }, [] { camera.free_timers = 9; }},
    Late{"ALateTimer", [] { camera.timer_is_late = true; }, [] { camera.timer_is_late = false; }},
    Late{"TheOtherCore", [] { camera.refusal = {"apply", E_PATCH_CPU1_SUSPEND_FAIL}; }, [] { camera.refusal = {}; }},
    Late{"TheOtherCoreAtThePages", [] { camera.refusal = {"remap", E_PATCH_CPU1_SUSPEND_FAIL}; }, [] { camera.refusal = {}; }}), CaseName{});

TEST_P(EntryHasToWait, NothingIsChangedMeanwhile)
{
    expect_no_change();
    EXPECT_EQ(cine_menu_is_hooked(), 0u);
    EXPECT_EQ(cine_menu_status(), uint32_t{CINE_NEXT_LIVE_VIEW});
}

TEST_P(EntryHasToWait, ComesInTheSameMenu)
{
    GetParam().goes();

    runs(5);

    EXPECT_EQ(cine_menu_is_hooked(), 1u);
    EXPECT_EQ(cine_menu_status(), FINE);
}

TEST_F(EntryInCanonsMenu, CanonIsAskedForATimerTwiceInASecondAtMost)
{
    camera.timer_answer = 0x17;
    camera.live_view_closes();

    runs(4);

    EXPECT_THAT(camera.steps_named("timer"), AllOf(Ge(3), Le(8)));
}

TEST_F(EntryInCanonsMenu, ComesInTheNextMenuWhenTheFirstWasTooShort)
{
    camera.timer_is_late = true;
    menu_for(1);
    camera.timer_is_late = false;
    runs(1);
    expect_no_change();

    menu_for(5);

    EXPECT_EQ(cine_menu_is_hooked(), 1u);
}

class RefusedEntry : public EntryInCanonsMenu, public WithParamInterface<Refused> {
protected:
    void SetUp() override
    {
        EntryInCanonsMenu::SetUp();
        GetParam().comes();
        camera.live_view_closes();
        runs(5);
        nothing_is_refused();
    }
};

INSTANTIATE_TEST_SUITE_P(By, RefusedEntry, REFUSALS_OF_ALL, CaseName{});

TEST_P(RefusedEntry, LeavesEverythingAsItIs)
{
    runs(5);

    expect_no_change();
    EXPECT_EQ(cine_menu_is_hooked(), 0u);
    EXPECT_EQ(cine_menu_status(), GetParam().why);
}

TEST_P(RefusedEntry, IsTriedAgainAfterOffAndOn)
{
    cine_menu_want(0, 1);
    cine_menu_want(1, 1);

    runs(5);

    EXPECT_EQ(cine_menu_is_hooked(), 1u);
}

TEST_F(Task, AnotherMenuOfCanonsHasNoEntryAndNoRow)
{
    camera.menu_known = false;
    cine_menu_want(1, 1);

    menu_for(3);

    expect_no_change();
    EXPECT_EQ(camera.calls.menu, 0u);
    EXPECT_EQ(camera.calls.row, 0u);
    EXPECT_EQ(cine_menu_status(), uint32_t{CINE_OTHER_PROGRAM});
}

TEST_F(EntryInCanonsMenu, PageAndQuickRowHaveTheirSteps)
{
    runs(1);

    EXPECT_GT(camera.calls.menu, 0u);
    EXPECT_GT(camera.calls.row, 0u);
    EXPECT_EQ(camera.slept, 20);
}

TEST_F(Task, QuickRowNeedsNoEntryInCanonsMenu)
{
    cine_menu_want(0, 1);

    menu_for(3);

    EXPECT_GT(camera.calls.row, 0u);
    expect_no_change();
}

class WithoutTheRow : public Task {
protected:
    void SetUp() override
    {
        Task::SetUp();
        cine_menu_want(1, 0);
    }
};

TEST_F(WithoutTheRow, ThereAreNoStepsAndNoEntry)
{
    menu_for(3);

    EXPECT_EQ(camera.calls.row, 0u);
    expect_no_change();
}

// Canon has not got its key back yet.
TEST_F(WithoutTheRow, KeyThatIsHeldIsStillLetGo)
{
    camera.key_is_held = 1;

    runs(1);

    EXPECT_GT(camera.calls.row, 0u);
    EXPECT_EQ(camera.slept, 20);
}

// ---- the start of the task ----

static struct {
    std::string name;
    uint32_t priority;
    uint32_t *stack;
    uint32_t bytes;
    const void *function;
    uint32_t answer = 0x2468;
} started;

extern "C" uint32_t task_create_with_stack(const char *name, uint32_t priority, void *stack, uint32_t bytes, void *function, void *)
{
    started.name = name;
    started.priority = priority;
    started.stack = static_cast<uint32_t *>(stack);
    started.bytes = bytes;
    started.function = function;
    return started.answer;
}

TEST(Start, TaskGetsAStackOfOurs)
{
    cine_waveform_start();

    EXPECT_EQ(started.name, "cinewf_task");
    EXPECT_EQ(started.function, door_task_itself());
    EXPECT_GT(started.priority, 0u);
    ASSERT_NE(started.stack, nullptr);
    EXPECT_GE(started.bytes, 0x1000u);
    EXPECT_EQ(started.bytes % 8, 0u);
    EXPECT_EQ(uintptr_t(started.stack) % 8, 0u);
}

struct Answer {
    const char *name;
    uint32_t canons;
    uint32_t good;
};
class AnswerToTheStart : public testing::TestWithParam<Answer> {};

INSTANTIATE_TEST_SUITE_P(Is, AnswerToTheStart, Values(
    Answer{"ANumber", 0x2468, 1}, Answer{"TheSmallestNumber", 2, 1}, Answer{"ALargeNumber", 0xFFFFFFFE, 1}, Answer{"None", 0, 0}, Answer{"One", 1, 0},
    Answer{"AnOddOne", 0x11, 0}, Answer{"MinusOne", 0xFFFFFFFF, 0}), CaseName{});

TEST_P(AnswerToTheStart, IsGoodWhenItIsEvenAndNotZero)
{
    started.answer = GetParam().canons;

    EXPECT_EQ(cine_waveform_start(), GetParam().good);
}

class StackLeft : public testing::TestWithParam<uint32_t> {};

INSTANTIATE_TEST_SUITE_P(Words, StackLeft, Values(0, 1, 1000));

TEST_P(StackLeft, IsWhatNobodyHasWrittenTo)
{
    cine_waveform_start();
    EXPECT_EQ(cine_waveform_stack_left(), started.bytes);

    started.stack[GetParam()] = 1;

    EXPECT_EQ(cine_waveform_stack_left(), 4 * GetParam());
}
