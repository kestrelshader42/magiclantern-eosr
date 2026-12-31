// DEBUG.LOG tells the user which diagram was requested and why it may be missing.
// Each change should appear once, even when the driver checks the same picture many times.
// How to run it: README.md
// FROM: cine_log.c door_cine_waveform_program.c cine_waveform.c cine_waveform_driver.c cine_waveform_layer_driver.c cine_waveform_open_driver.c
// FROM: cine_waveform_plan.c cine_crc.c
#include <gmock/gmock.h>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <numeric>
#include <string>
#include <vector>

#include "case_name.h"

extern "C" {
#include "cine_waveform.h"
#include "cine_menu_canon_api.h"
#include "cine_log.h"

extern const char build_version[] = "test version";
int lv = 1;
int __recording;
int __recording_custom;
volatile uint32_t pc_display;
struct cine_drawn cine_drawn;
struct cine_playback cine_playback;
struct cine_false_color cine_false_color;
struct cine_canon_histogram cine_canon_histogram;
uint32_t test_lists_crc;
}

using testing::ElementsAre;
using testing::IsEmpty;
using testing::Values;
using testing::WithParamInterface;

class LogFile {
public:
    inline static LogFile *current;
    bool enabled = true;
    std::vector<std::string> lines;

    void write(const char *who, const char *line)
    {
        EXPECT_TRUE(enabled);
        EXPECT_STREQ(who, "cine");
        EXPECT_LT(std::strlen(line), 240u);
        lines.emplace_back(line);
    }
};

enum Hook { FalseColor, Markers, MenuEntry, MenuStart };

class Camera {
public:
    inline static Camera *current;
    int now_ms = 1000;
    bool movie = true;
    bool menu_open = false;
    bool different_program = false;
    const char *memory_check = "no change seen";
    struct cine_told driver{};
    uint32_t diagram_status = CINE_FINE;
    uint32_t color_status = CINE_FINE;
    uint32_t marker_status = CINE_FINE;
    uint32_t histogram = CINE_HISTOGRAM_NONE;
    uint32_t list_address = 0;

    // door_cine_waveform_program.c supplies a known program of ten zero bytes and the real words of cine_reason_text.
    static uint32_t read(uint32_t address)
    {
        if (address == CINE_LIST_WORD)
            return current->list_address;
        if (address == CINE_LIVE_SHOWN)
            return 1;
        if (address == CINE_DIALOG_TAG)
            return 0xBAD;
        return current->different_program ? 0xFFFFFFFFu : 0u;
    }

    void use_viewfinder() { pc_display = 1; }
    void start_clip() { __recording = 3; }
    void stop_clip() { __recording = 0; }
    void close_live_view() { lv = 0; }

    void request_vectorscope()
    {
        driver.level = CINE_WANT_SHOW;
        driver.choice = CINE_VECTOR;
    }

    void request_processor_diagram(uint32_t choice)
    {
        driver.drawn = 1;
        driver.choice = choice;
    }

    void unit_draws()
    {
        cine_waveform_state.state = CINE_COUNTING;
        cine_waveform_state.maps = 1;
    }

    void opening_refused(uint32_t core, uint32_t value)
    {
        cine_opening.wanted = 1;
        cine_opening.asked = 1;
        cine_opening.answered = 1;
        cine_opening.why = CINE_BUSY;
        cine_opening.condition = 27;
        cine_opening.value = value;
        cine_opening.core = core;
    }

    void unit_opened(uint32_t request, uint32_t core)
    {
        cine_opening.wanted = 1;
        cine_opening.asked = request;
        cine_opening.answered = request;
        cine_opening.given = request;
        cine_opening.core = core;
        cine_opening.why = CINE_FINE;
    }

    void prepared_words(uint32_t first)
    {
        auto &words = cine_opening.log;
        std::iota(std::begin(words), std::end(words), first);
    }

    void use_replacement_list()
    {
        prepared_words(1);
        list_address = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cine_lists));
    }

    void refuse_false_color_change(uint32_t step, int error, uint32_t address)
    {
        driver.refused = step;
        driver.error = error;
        driver.address = address;
        driver.why[FalseColor] = CINE_NO_PATCH;
    }

    void histogram_on_screen()
    {
        histogram = CINE_HISTOGRAM_SHOWN;
        cine_canon_histogram.steps = 1;
        cine_canon_histogram.must_go = 1;
        cine_canon_histogram.answer = 0x11;
    }

    void histogram_hidden()
    {
        histogram_on_screen();
        histogram = CINE_HISTOGRAM_HIDDEN;
        cine_canon_histogram.answer = 0x24;
        cine_canon_histogram.runs = 1;
        cine_canon_histogram.hidden = 1;
        cine_canon_histogram.after = CINE_HISTOGRAM_HIDDEN;
        cine_canon_histogram.away = 0x451B0000;
    }
};

static struct cine_canon canon_side()
{
    struct cine_canon canon{};
    canon.read = Camera::read;
    return canon;
}

extern "C" const struct cine_canon cine_canon = canon_side();

extern "C" {
int debug_log_enabled(void) { return LogFile::current->enabled; }
int debug_log_line(const char *who, const char *text)
{
    LogFile::current->write(who, text);
    return 1;
}

int get_ms_clock(void) { return Camera::current->now_ms; }
bool is_movie_mode(void) { return Camera::current->movie; }
int gui_menu_shown(void) { return Camera::current->menu_open; }
void cine_waveform_report(struct cine_told *to) { *to = Camera::current->driver; }
const char *cine_memory_state_text(void) { return Camera::current->memory_check; }
uint32_t cine_waveform_status(void) { return Camera::current->diagram_status; }
uint32_t cine_false_color_status(void) { return Camera::current->color_status; }
uint32_t cine_markers_status(void) { return Camera::current->marker_status; }
struct cine_histogram_words cine_canon_histogram_read(void)
{
    return {0x451B0000, 0xBAD, 0x451C0000, Camera::current->histogram};
}
}

class CineLog : public testing::Test {
protected:
    Camera camera;
    LogFile file;

    void SetUp() override
    {
        Camera::current = &camera;
        LogFile::current = &file;
    }

    void TearDown() override
    {
        Camera::current = nullptr;
        LogFile::current = nullptr;
    }

    void look_after(int ms)
    {
        camera.now_ms += ms;
        cine_log_tick();
    }

    void already_logged()
    {
        look_after(100);
        file.lines.clear();
    }
};

class Changes : public CineLog {
protected:
    void SetUp() override
    {
        CineLog::SetUp();
        already_logged();
    }
};

// The first report identifies the camera and what it can do.
TEST_F(CineLog, FirstReportNamesTheCameraAndTheAvailableFunctions)
{
    camera.driver.menu = 1;
    camera.driver.playback = 1;

    cine_log_tick();

    EXPECT_THAT(file.lines, ElementsAre(
        "EOS " CINE_CAMERA ", firmware " CINE_FIRMWARE ", Magic Lantern test version",
        "Canon's functions known: diagrams yes, menu yes, playback yes; Memory Check: no change seen",
        "movie, live view on, rear screen", "wanted: no diagram", "unit: closed, good", "diagram: off"));
}

TEST_F(CineLog, UnknownProgramNamesTheFirstDifferenceAndTheMissingFunctions)
{
    camera.different_program = true;
    camera.memory_check = "not done yet";
    camera.driver.playback = 1;

    cine_log_tick();

    EXPECT_THAT(file.lines, ElementsAre(
        "EOS " CINE_CAMERA ", firmware " CINE_FIRMWARE ", Magic Lantern test version",
        "Canon's program is NOT the known one, first at e0400002: no diagram of the camera's chip",
        "Canon's functions known: diagrams no, menu no, playback yes; Memory Check: not done yet",
        "movie, live view on, rear screen", "wanted: no diagram", "unit: closed, good", "diagram: off"));
}

TEST_F(CineLog, DisabledLogIgnoresDriverReports)
{
    file.enabled = false;

    cine_log_tick();

    EXPECT_THAT(file.lines, IsEmpty());
}

TEST_F(CineLog, DisabledLogIgnoresDirectMessages)
{
    file.enabled = false;

    cine_log_write("nothing");

    EXPECT_THAT(file.lines, IsEmpty());
}

TEST_F(CineLog, EnablingTheLogLaterStillGivesTheFullFirstReport)
{
    file.enabled = false;
    cine_log_tick();
    file.enabled = true;

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre(
        "EOS " CINE_CAMERA ", firmware " CINE_FIRMWARE ", Magic Lantern test version",
        "Canon's functions known: diagrams yes, menu no, playback no; Memory Check: no change seen",
        "movie, live view on, rear screen", "wanted: no diagram", "unit: closed, good", "diagram: off"));
}

TEST_F(Changes, FirstReportIsNotRepeated)
{
    look_after(100);

    EXPECT_THAT(file.lines, IsEmpty());
}

// The driver looks at changes every 100 ms.
TEST_F(Changes, FiftyMillisecondsIsTooSoonToReportPhotoMode)
{
    camera.movie = false;

    look_after(50);

    EXPECT_THAT(file.lines, IsEmpty());
}

TEST_F(Changes, PhotoModeIsReportedAtOneHundredMilliseconds)
{
    camera.movie = false;
    look_after(50);

    look_after(50);

    EXPECT_THAT(file.lines, ElementsAre("photo, live view on, rear screen"));
}

TEST_F(Changes, RecordingWithTheMenuOpenNamesTheViewfinder)
{
    camera.start_clip();
    camera.menu_open = true;
    camera.use_viewfinder();

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("movie, live view on, clip, menu open, viewfinder"));
}

TEST_F(Changes, RecordingContinuesWhenLiveViewCloses)
{
    camera.start_clip();
    camera.use_viewfinder();
    camera.close_live_view();

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("movie, live view off, clip, viewfinder"));
}

TEST_F(Changes, EndOfClipReportsPeakMemoryUse)
{
    camera.start_clip();
    camera.use_viewfinder();
    camera.close_live_view();
    already_logged();
    cine_waveform_state.clip_most = 61;
    camera.stop_clip();

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("movie, live view off, viewfinder",
        "clip: over, at most 61 percent of Canon's memory for it in use"));
}

TEST_F(Changes, EndOfClipIsReportedOnlyOnce)
{
    camera.start_clip();
    already_logged();
    camera.stop_clip();
    already_logged();

    look_after(100);

    EXPECT_THAT(file.lines, IsEmpty());
}

// A missing diagram must have a reason in the same words the user sees on the page.
struct Missing {
    const char *name;
    cine_why why;
    const char *line;
    uint32_t diagram = CINE_VECTOR;
};

class MissingDiagram : public CineLog, public WithParamInterface<Missing> {
protected:
    void SetUp() override
    {
        CineLog::SetUp();
        if (GetParam().diagram == CINE_VECTOR)
            camera.request_vectorscope();
        else
            camera.request_processor_diagram(GetParam().diagram);
        already_logged();
    }
};

constexpr Missing reasons[] = {
        Missing{"SwitchedOff", CINE_NOT_WANTED, "diagram: not there: It is off."},
        Missing{"NextLiveView", CINE_NEXT_LIVE_VIEW, "diagram: not there: Starts when you close the menu."},
        Missing{"PhotoMode", CINE_PHOTO, "diagram: not there: Movie mode only."},
        Missing{"HdmiCable", CINE_CABLE, "diagram: not there: Not while an HDMI cable is in use."},
        Missing{"Heat", CINE_HOT, "diagram: not there: Canon warns of heat: starts again when it is over."},
        Missing{"CanonError", CINE_CANON_ERROR, "diagram: not there: Canon shows an error."},
        Missing{"Magnified", CINE_MAGNIFIED, "diagram: not there: Not while the picture is magnified."},
        Missing{"Covered", CINE_COVERED, "diagram: not there: Something stands over the picture."},
        Missing{"ClipFirst", CINE_CLIP_FIRST,
                "diagram: not there: The recording needs the memory: back after the clip."},
        Missing{"OtherPicture", CINE_OTHER_PICTURE, "diagram: not there: Not with this kind of live picture."},
        Missing{"OtherSize", CINE_OTHER_SIZE, "diagram: not there: Not with this movie size."},
        Missing{"HdrMovie", CINE_HDR, "diagram: not there: Not in HDR movie."},
        Missing{"NoPower", CINE_NO_POWER, "diagram: not there: This movie mode leaves the unit without power."},
        Missing{"Busy", CINE_BUSY, "diagram: not there: The camera was busy. Open and close this menu."},
        Missing{"OtherProgram", CINE_OTHER_PROGRAM, "diagram: not there: Canon's program is not the known one."},
        Missing{"PatchRefused", CINE_NO_PATCH,
                "diagram: not there: Canon's program could not be changed. Off and On tries again."},
        Missing{"NoWriteAccess", CINE_NO_RIGHT, "diagram: not there: No right to write into memory: asked again."},
        Missing{"NoStart", CINE_NO_START, "diagram: not there: The unit did not come free: tried again."},
        Missing{"NoMap", CINE_NO_MAP, "diagram: not there: The unit counts nothing: tried again."},
        Missing{"DisplayRefusal", CINE_NO_LAYER, "diagram: not there: Canon's display refused it: tried again."},
        Missing{"UncheckedMemory", CINE_MEMORY_NOT_SEEN,
                "diagram: not there: First run Memory Check on this page: it watches the memory."},
        Missing{"MemoryInUse", CINE_MEMORY_TAKEN, "diagram: not there: The camera uses the memory of the diagrams."},
        Missing{"NoReadAccess", CINE_NO_READ,
                "diagram: not there: The display has no right to read the diagram.", CINE_CIE},
        Missing{"NoHistogram", CINE_NO_COUNT,
                "diagram: not there: Canon counts no histogram at the moment.", CINE_HISTOGRAM},
        Missing{"NoPicture", CINE_NO_PICTURE,
                "diagram: not there: No live picture to count at the moment.", CINE_CIE},
        Missing{"OtherColors", CINE_OTHER_COLORS,
                "diagram: not there: Not with these colors of the movie.", CINE_CIE},
        Missing{"NoFreeMemory", CINE_NO_MEMORY, "diagram: not there: Not enough free memory.", CINE_CIE}
};
static_assert(std::size(reasons) == CINE_WHYS - 1, "Give every reason except CINE_FINE a log line");

INSTANTIATE_TEST_SUITE_P(Reason, MissingDiagram, testing::ValuesIn(reasons), CaseName{});

TEST_P(MissingDiagram, LogExplainsWhyTheDiagramIsMissing)
{
    camera.diagram_status = GetParam().why;

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre(GetParam().line));
}

TEST_P(MissingDiagram, SameReasonIsNotRepeated)
{
    camera.diagram_status = GetParam().why;
    already_logged();

    look_after(100);

    EXPECT_THAT(file.lines, IsEmpty());
}

// The request, the change to Canon's program and the diagram can each change separately.
TEST_F(Changes, VectorscopeWaitsForTheNextLiveView)
{
    camera.request_vectorscope();
    camera.diagram_status = CINE_NEXT_LIVE_VIEW;

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("wanted: vectorscope (3)",
        "change for the unit: waits for a stop of the live view, asked for 0 times",
        "diagram: not there: Starts when you close the menu."));
}

TEST_F(Changes, RequestToStopLiveViewIncreasesTheCount)
{
    camera.request_vectorscope();
    already_logged();
    camera.driver.stops = 1;

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("change for the unit: waits for a stop of the live view, asked for 1 times"));
}

TEST_F(Changes, UnitChangeGoesIn)
{
    camera.request_vectorscope();
    already_logged();
    camera.driver.changed = 1;

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("change for the unit: in"));
}

TEST_F(Changes, UnknownProgramPreventsTheUnitChange)
{
    camera.driver.change_why = CINE_OTHER_PROGRAM;

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("change for the unit: refused: Canon's program is not the known one."));
}

TEST_F(Changes, ReadyForAClipDoesNotRequestADiagramYet)
{
    camera.driver.ready = 1;

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("wanted: no diagram, but ready for one in a clip"));
}

TEST_F(Changes, SwitchingOffTheLastDiagramEndsTheRequest)
{
    camera.request_processor_diagram(CINE_CIE);
    already_logged();
    camera.driver.drawn = 0;

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("wanted: no diagram", "diagram: off"));
}

struct Choice {
    const char *name;
    uint32_t choice;
    const char *line;
};

class ProcessorDiagram : public Changes, public WithParamInterface<Choice> {};

INSTANTIATE_TEST_SUITE_P(Request, ProcessorDiagram,
    Values(Choice{"Histogram", CINE_HISTOGRAM, "wanted: histogram (5)"},
           Choice{"RgbHistogram", CINE_HISTOGRAM_RGB, "wanted: RGB histogram (6)"},
           Choice{"Cie", CINE_CIE, "wanted: CIE diagram (7)"},
           Choice{"Unknown", 15, "wanted: ? (f)"}), CaseName{});

TEST_P(ProcessorDiagram, RequestNamesTheDiagramEvenWithTheUnitOff)
{
    camera.request_processor_diagram(GetParam().choice);

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre(GetParam().line, "diagram: starts or changes"));
}

TEST_P(ProcessorDiagram, UnchangedRequestIsNotRepeated)
{
    camera.request_processor_diagram(GetParam().choice);
    already_logged();

    look_after(100);

    EXPECT_THAT(file.lines, IsEmpty());
}

class UnitDiagram : public Changes, public WithParamInterface<Choice> {};

INSTANTIATE_TEST_SUITE_P(Request, UnitDiagram,
    Values(Choice{"Waveform", CINE_LINE, "wanted: waveform (0)"}, Choice{"Rgb", CINE_RGB, "wanted: RGB (1)"},
           Choice{"YPbPr", CINE_YPBPR, "wanted: YPbPr (2)"}, Choice{"OneLine", CINE_SELECT, "wanted: one line (4)"}), CaseName{});

TEST_P(UnitDiagram, RequestNamesTheDiagram)
{
    camera.driver.level = CINE_WANT_SHOW;
    camera.driver.choice = GetParam().choice;

    look_after(100);

    EXPECT_THAT(file.lines, testing::Contains(GetParam().line));
}

// Canon's live view may open before the unit can join it.
TEST_F(Changes, UnfinishedOpeningDoesNotReportPartialResults)
{
    camera.opening_refused(0, 0x1A80);
    cine_opening.answered = 0;

    look_after(100);

    EXPECT_THAT(file.lines, IsEmpty());
}

TEST_F(Changes, NewOpeningDoesNotReuseThePreviousAnswer)
{
    camera.opening_refused(0, 0x1A80);
    cine_opening.asked = 2;

    look_after(100);

    EXPECT_THAT(file.lines, IsEmpty());
}

TEST_F(Changes, RefusalOnCoreZeroNamesTheConditionAndValue)
{
    camera.opening_refused(0, 0x1A80);

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("live view: unit not opened: The camera was busy. Open and close this menu."
                                       " Condition 27, value 1a80, core 0"));
}

TEST_F(Changes, SameRefusalOnNextLiveViewIsNotRepeated)
{
    camera.opening_refused(0, 0x1A80);
    already_logged();
    cine_opening.asked = 2;
    cine_opening.answered = 2;

    look_after(100);

    EXPECT_THAT(file.lines, IsEmpty());
}

TEST_F(Changes, ChangedValueAndCoreAreReportedEvenForTheSameRefusal)
{
    camera.opening_refused(0, 0x1A80);
    already_logged();
    camera.opening_refused(1, 0x1A84);

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("live view: unit not opened: The camera was busy. Open and close this menu."
                                       " Condition 27, value 1a84, core 1"));
}

TEST_F(Changes, SuccessfulOpeningReplacesTheRefusal)
{
    camera.opening_refused(1, 0x1A84);
    already_logged();
    camera.unit_opened(3, 1);

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("live view: the unit opens with it, core 1"));
}

TEST_F(Changes, OriginalListShowsEveryPreparedWordAtFullWidth)
{
    camera.opening_refused(1, 0x1A84);
    already_logged();
    camera.prepared_words(0xF0000000u);

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre(
        "live view: list no, words f0000000 f0000001 f0000002 f0000003 f0000004 f0000005 f0000006"
        " f0000007 f0000008 f0000009 f000000a f000000b f000000c f000000d f000000e f000000f"
        " f0000010 f0000011 f0000012"));
}

TEST_F(Changes, ReplacementListShowsEveryPreparedWordInHex)
{
    camera.opening_refused(1, 0x1A84);
    already_logged();
    camera.use_replacement_list();

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("live view: list yes, words 1 2 3 4 5 6 7 8 9 a b c d e f 10 11 12 13"));
}

// The unit's progress matters only when it changes what the user sees.
struct Unit {
    const char *name;
    uint32_t state;
    uint32_t maps;
    const char *line;
};

class UnitState : public CineLog, public WithParamInterface<Unit> {
protected:
    void SetUp() override
    {
        CineLog::SetUp();
        cine_waveform_state.state = CINE_SETTLING;
        already_logged();
        cine_waveform_state.state = GetParam().state;
        cine_waveform_state.maps = GetParam().maps;
    }
};

INSTANTIATE_TEST_SUITE_P(AfterOpening, UnitState,
    Values(Unit{"Drawing", CINE_COUNTING, 1, "unit: open, draws, good"},
           Unit{"Lost", CINE_LOST, 1, "unit: lost, draws, good"},
           Unit{"Unknown", 99, 1, "unit: ?, draws, good"},
           Unit{"Closed", CINE_CLOSED, 1, "unit: closed, good"}), CaseName{});

TEST_P(UnitState, ReportNamesTheStateAndWhetherItDraws)
{
    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre(GetParam().line));
}

TEST_P(UnitState, UnchangedUnitIsNotReportedAgain)
{
    already_logged();

    look_after(100);

    EXPECT_THAT(file.lines, IsEmpty());
}

TEST_F(Changes, OpeningBeforeTheFirstMapIsNormal)
{
    cine_waveform_state.state = CINE_SETTLING;

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("unit: opens, nothing drawn yet, good"));
}

TEST_F(Changes, NextPictureDoesNotRepeatTheOpenState)
{
    camera.unit_draws();
    already_logged();
    cine_waveform_state.state = CINE_READY;

    look_after(100);

    EXPECT_THAT(file.lines, IsEmpty());
}

TEST_F(Changes, ClipCanHavePriorityOverDrawing)
{
    camera.unit_draws();
    cine_waveform_state.clip_first = 1;

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("unit: open, draws, good, the clip has the memory"));
}

TEST_F(Changes, MissingMapExplainsWhyCountingStopped)
{
    camera.unit_draws();
    cine_waveform_state.why = CINE_NO_MAP;

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("unit: open, draws, The unit counts nothing: tried again."));
}

TEST_F(Changes, UnitOnWrongCoreIsReported)
{
    camera.unit_draws();
    cine_waveform_state.elsewhere = 1;

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("unit: open, draws, good, on the WRONG CORE"));
}

TEST_F(Changes, TwoIndicationsOfTheWrongCoreGiveOnlyOneWarning)
{
    camera.unit_draws();
    cine_waveform_state.elsewhere = 1;
    already_logged();
    cine_waveform_state.elsewhere = 0;
    cine_waveform_state.away = 1;

    look_after(100);

    EXPECT_THAT(file.lines, IsEmpty());
}

// Either the camera's unit or the processor can supply a diagram.
TEST_F(Changes, UnitShowsTheRequestedDiagram)
{
    camera.request_vectorscope();
    already_logged();
    cine_waveform_state.shown = 1;

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("diagram: there"));
}

TEST_F(Changes, ProcessorShowsTheRequestedDiagram)
{
    camera.request_processor_diagram(CINE_CIE);
    already_logged();
    cine_drawn.shown = 1;

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("diagram: there"));
}

TEST_F(Changes, BriefGapWhileChangingSizeIsNotAnError)
{
    camera.request_vectorscope();
    cine_waveform_state.shown = 1;
    already_logged();
    cine_waveform_state.shown = 0;

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("diagram: starts or changes"));
}

TEST_F(Changes, PlaybackWithoutAPictureExplainsTheMissingDiagram)
{
    cine_playback.wanted = 1;
    cine_playback.why = CINE_NO_PICTURE;

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("playback: diagram not there, No live picture to count at the moment."));
}

TEST_F(Changes, PlaybackDiagramAppearsWhenAPictureArrives)
{
    cine_playback.wanted = 1;
    cine_playback.why = CINE_NO_PICTURE;
    already_logged();
    cine_playback.shown = 1;
    cine_playback.why = CINE_FINE;

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("playback: diagram there, good"));
}

// False color, markers and the two menu changes each have their own lines.
TEST_F(Changes, FalseColorWaitsForLiveViewToStop)
{
    camera.driver.wanted[FalseColor] = 1;
    camera.color_status = CINE_NEXT_LIVE_VIEW;

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("change for false color: waits for a stop of the live view",
        "false color: not there, Starts when you close the menu."));
}

TEST_F(Changes, RefusedFalseColorChangeNamesTheStepErrorAndAddress)
{
    camera.driver.wanted[FalseColor] = 1;
    camera.color_status = CINE_NEXT_LIVE_VIEW;
    already_logged();
    camera.refuse_false_color_change(3, 8, 0xE0654320);

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre(
        "change for false color: refused: Canon's program could not be changed. Off and On tries again."
        " (step 3, error 8, at e0654320)"));
}

TEST_F(Changes, FalseColorAppearsAfterItsChangeGoesIn)
{
    camera.driver.wanted[FalseColor] = 1;
    camera.driver.in[FalseColor] = 1;
    cine_false_color.shown = 1;

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("change for false color: in", "false color: there, good"));
}

TEST_F(Changes, MarkersAreAvailableAfterTheirChangeGoesIn)
{
    camera.driver.wanted[Markers] = 1;
    camera.driver.in[Markers] = 1;

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre("change for markers: in", "markers: good"));
}

struct MenuChange {
    const char *name;
    Hook hook;
    const char *line;
};

class MenuHook : public Changes, public WithParamInterface<MenuChange> {};

INSTANTIATE_TEST_SUITE_P(Installed, MenuHook,
    Values(MenuChange{"Entry", MenuEntry, "change for entry in Canon's menu: in"},
           MenuChange{"Start", MenuStart, "change for start of the Canon-style menu: in"}), CaseName{});

TEST_P(MenuHook, LogNamesTheInstalledChange)
{
    camera.driver.in[GetParam().hook] = 1;

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre(GetParam().line));
}

TEST_P(MenuHook, InstalledChangeIsNotRepeated)
{
    camera.driver.in[GetParam().hook] = 1;
    already_logged();

    look_after(100);

    EXPECT_THAT(file.lines, IsEmpty());
}

// The histogram line distinguishes Canon's display from what Cine asked it to do.
TEST_F(Changes, HistogramIsStillVisibleAfterTheTimerRefuses)
{
    camera.histogram_on_screen();

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre(
        "Canon's histogram: on the screen, to go yes, hidden by us no; live view shown 1, asked 0, answer 11,"
        " ran 0, hid 0, then not there; dialog 451b0000: bad of bad, window 451c0000"));
}

TEST_F(Changes, MoreChecksOfTheSameHistogramAreSilent)
{
    camera.histogram_on_screen();
    already_logged();
    cine_canon_histogram.steps = 1000;

    look_after(100);

    EXPECT_THAT(file.lines, IsEmpty());
}

TEST_F(Changes, CineHidesTheHistogram)
{
    camera.histogram_hidden();

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre(
        "Canon's histogram: hidden, to go yes, hidden by us yes; live view shown 1, asked 0, answer 24,"
        " ran 1, hid 1, then hidden; dialog 451b0000: bad of bad, window 451c0000"));
}

TEST_F(Changes, HistogramNoLongerPresentIsNotClaimedAsHiddenByCine)
{
    camera.histogram_hidden();
    already_logged();
    camera.histogram = CINE_HISTOGRAM_NONE;
    cine_canon_histogram.must_go = 0;
    cine_canon_histogram.runs = 0;
    cine_canon_histogram.hidden = 0;
    cine_canon_histogram.away = 0;

    look_after(100);

    EXPECT_THAT(file.lines, ElementsAre(
        "Canon's histogram: not there, to go no, hidden by us no; live view shown 1, asked 0, answer 24,"
        " ran 0, hid 0, then hidden; dialog 451b0000: bad of bad, window 451c0000"));
}

// After each of these changes the next picture must be silent.
struct Report {
    const char *name;
    void (*prepare)(Camera &camera);
};

class UnchangedReport : public Changes, public WithParamInterface<Report> {};

static const Report reports[] = {
    {"PhotoMode", [](Camera &camera) { camera.movie = false; }},
    {"RecordingWithMenu", [](Camera &camera) {
        camera.start_clip();
        camera.use_viewfinder();
        camera.menu_open = true;
    }},
    {"RecordingWithoutLiveView", [](Camera &camera) {
        camera.start_clip();
        camera.use_viewfinder();
        camera.close_live_view();
    }},
    {"LiveViewStopRequested", [](Camera &camera) {
        camera.request_vectorscope();
        camera.driver.stops = 1;
    }},
    {"UnitChangeInstalled", [](Camera &camera) { camera.driver.changed = 1; }},
    {"UnitChangeRefused", [](Camera &camera) { camera.driver.change_why = CINE_OTHER_PROGRAM; }},
    {"ReadyForClip", [](Camera &camera) { camera.driver.ready = 1; }},
    {"OpeningRefused", [](Camera &camera) { camera.opening_refused(1, 0x1A84); }},
    {"OpeningWithReplacementList", [](Camera &camera) {
        camera.unit_opened(1, 1);
        camera.use_replacement_list();
    }},
    {"Settling", [](Camera &) { cine_waveform_state.state = CINE_SETTLING; }},
    {"ClipFirst", [](Camera &camera) {
        camera.unit_draws();
        cine_waveform_state.clip_first = 1;
    }},
    {"NoMap", [](Camera &camera) {
        camera.unit_draws();
        cine_waveform_state.why = CINE_NO_MAP;
    }},
    {"WrongCore", [](Camera &camera) {
        camera.unit_draws();
        cine_waveform_state.elsewhere = 1;
    }},
    {"DiagramChanging", [](Camera &camera) { camera.request_vectorscope(); }},
    {"UnitDiagram", [](Camera &camera) {
        camera.request_vectorscope();
        cine_waveform_state.shown = 1;
    }},
    {"ProcessorDiagram", [](Camera &camera) {
        camera.request_processor_diagram(CINE_CIE);
        cine_drawn.shown = 1;
    }},
    {"PlaybackWaiting", [](Camera &) {
        cine_playback.wanted = 1;
        cine_playback.why = CINE_NO_PICTURE;
    }},
    {"PlaybackShown", [](Camera &) { cine_playback.shown = 1; }},
    {"FalseColorRefused", [](Camera &camera) {
        camera.driver.wanted[FalseColor] = 1;
        camera.refuse_false_color_change(3, 8, 0xE0654320);
    }},
    {"MarkersInstalled", [](Camera &camera) {
        camera.driver.wanted[Markers] = 1;
        camera.driver.in[Markers] = 1;
    }},
    {"HistogramHidden", [](Camera &camera) { camera.histogram_hidden(); }},
};

INSTANTIATE_TEST_SUITE_P(AlreadyWritten, UnchangedReport, testing::ValuesIn(reports), CaseName{});

TEST_P(UnchangedReport, NextPictureDoesNotRepeatTheReport)
{
    GetParam().prepare(camera);
    look_after(100);
    ASSERT_THAT(file.lines, testing::Not(IsEmpty()));
    file.lines.clear();

    look_after(100);

    EXPECT_THAT(file.lines, IsEmpty());
}

// A minute with too many changes needs one fresh report when logging resumes.
static void flood_log()
{
    for (int i = 0; i < 1000; ++i)
        cine_log_write("line %d", i);
}

TEST_F(CineLog, TwoHundredMessagesAreFollowedByOneLimitWarning)
{
    flood_log();

    ASSERT_EQ(file.lines.size(), 201u);
    EXPECT_EQ(file.lines.front(), "line 0");
    EXPECT_EQ(file.lines[199], "line 199");
    EXPECT_EQ(file.lines.back(), "too many lines: the next ones come in a minute at most");
}

class FullLog : public CineLog {
protected:
    void SetUp() override
    {
        CineLog::SetUp();
        camera.use_viewfinder();
        camera.close_live_view();
        camera.driver.in[MenuEntry] = 1;
        camera.driver.in[MenuStart] = 1;
        already_logged();
        flood_log();
        file.lines.clear();
        camera.movie = false;
    }
};

TEST_F(FullLog, ChangesStaySilentForTheRestOfTheMinute)
{
    look_after(50000);

    EXPECT_THAT(file.lines, IsEmpty());
}

TEST_F(FullLog, NextMinuteReportsTheCurrentStateIncludingMissedChanges)
{
    already_logged();

    look_after(60000);

    EXPECT_THAT(file.lines, ElementsAre("photo, live view off, viewfinder", "wanted: no diagram",
        "change for entry in Canon's menu: in", "change for start of the Canon-style menu: in",
        "unit: closed, good", "diagram: off"));
}

TEST_F(FullLog, AQuietMinuteDoesNotTriggerAnotherReport)
{
    look_after(60000);
    file.lines.clear();

    look_after(60000);

    EXPECT_THAT(file.lines, IsEmpty());
}
