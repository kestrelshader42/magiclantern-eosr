// Smart Hide: Canon's own histogram goes while a diagram lies over it, and comes back when the diagram is gone or stands somewhere else.
// How to run it: README.md
// FROM: cine_canon_histogram.c cine_waveform_plan.c cine_waveform_open_driver.c cine_waveform_program.c cine_crc.c
#include "case_name.h"
#include "fake_canon_histogram.h"

extern "C" {
const struct cine_canon cine_canon = canon_with_its_histogram();
}

using testing::ElementsAre;
using testing::IsEmpty;
using testing::Values;
using testing::WithParamInterface;

constexpr uint32_t SETTINGS = 0x00690000;
constexpr uint32_t REAR = 0, FINDER = 1;
constexpr int SECOND = 50;  // ticks

// ---- it goes, and comes back ----

class SmartHide : public testing::Test {
protected:
    CanonHistogram &histogram = canons_histogram;

    void SetUp() override
    {
        words[CINE_DIALOG_TAG] = MARK;
        words[CINE_LIVE_SHOWN] = 1;
        histogram.canon_makes_its_dialog_at(HISTOGRAM_DIALOG);
        histogram.canon_shows_it();
    }

    void ticks(int many, uint32_t covered, uint32_t there, uint32_t coming)
    {
        while (many--) {
            cine_canon_histogram_tick(covered, there, coming);
            histogram.canons_task_runs();
        }
    }
    void diagram_over_it(int many) { ticks(many, 1, 1, 0); }
    void diagram_beside_it(int many) { ticks(many, 0, 1, 0); }
    void diagram_on_its_way(int many) { ticks(many, 1, 0, 1); }
    void no_diagram(int many) { ticks(many, 1, 0, 0); }
};

TEST_F(SmartHide, HistogramStaysBesideADiagram)
{
    diagram_beside_it(20);

    EXPECT_THAT(histogram.calls, IsEmpty());
}

TEST_F(SmartHide, HistogramGoesOnceForADiagram)
{
    diagram_over_it(100);

    EXPECT_FALSE(histogram.is_seen());
    EXPECT_THAT(histogram.calls, ElementsAre(CanonHistogram::HIDE));
}

// For the log and the self-test.
TEST_F(SmartHide, WhatCanonHasAnsweredIsNoted)
{
    diagram_over_it(5);

    EXPECT_EQ(cine_canon_histogram.answer, 0x24u);
    EXPECT_EQ(cine_canon_histogram.hidden, 1u);
}

TEST_F(SmartHide, HistogramGoesAlreadyWhenTheDiagramIsOnItsWay)
{
    diagram_on_its_way(2);

    EXPECT_FALSE(histogram.is_seen());
}

// One that only changes its kind does not make the histogram flash.
TEST_F(SmartHide, HistogramStaysAwayWhileTheDiagramIsGoneForAMoment)
{
    diagram_over_it(5);

    no_diagram(5);
    diagram_over_it(1);

    EXPECT_THAT(histogram.calls, ElementsAre(CanonHistogram::HIDE));
}

TEST_F(SmartHide, HistogramComesBackWithoutADiagram)
{
    diagram_over_it(5);

    no_diagram(20);

    EXPECT_TRUE(histogram.is_seen());
    EXPECT_THAT(histogram.calls, ElementsAre(CanonHistogram::HIDE, CanonHistogram::SHOW));
    EXPECT_EQ(cine_canon_histogram.away, 0u);
}

TEST_F(SmartHide, HistogramComesBackWhenTheDiagramStandsBesideIt)
{
    diagram_over_it(5);

    diagram_beside_it(20);

    EXPECT_TRUE(histogram.is_seen());
}

// As when a finger moves the diagram along the edge.
TEST_F(SmartHide, HistogramStaysAwayWhileTheDiagramGoesToAndFro)
{
    diagram_over_it(3);
    for (int i = 0; i < 20; i++) {
        diagram_beside_it(8);
        diagram_over_it(1);
    }

    EXPECT_THAT(histogram.calls, ElementsAre(CanonHistogram::HIDE));
}

class DiagramThatNeverComes : public SmartHide {
protected:
    void SetUp() override
    {
        SmartHide::SetUp();
        diagram_on_its_way(3 * SECOND - 1);
        ASSERT_FALSE(histogram.is_seen());
    }
};

TEST_F(DiagramThatNeverComes, GivesTheHistogramBackAfterThreeSeconds)
{
    diagram_on_its_way(3);

    EXPECT_TRUE(histogram.is_seen());
}

TEST_F(DiagramThatNeverComes, IsNotBelievedASecondTime)
{
    diagram_on_its_way(3);
    histogram.calls.clear();

    diagram_on_its_way(20 * SECOND);

    EXPECT_THAT(histogram.calls, IsEmpty());
}

TEST_F(DiagramThatNeverComes, IsBelievedAgainWhenItIsSeen)
{
    diagram_on_its_way(3);

    diagram_over_it(2);

    EXPECT_FALSE(histogram.is_seen());
}

// ---- Canon changes something itself ----

TEST_F(SmartHide, NothingIsCalledWhileAMenuIsOpen)
{
    diagram_over_it(5);
    histogram.calls.clear();
    words[CINE_LIVE_SHOWN] = 0;

    no_diagram(2 * SECOND);

    EXPECT_THAT(histogram.calls, IsEmpty());
    EXPECT_NE(cine_canon_histogram.away, 0u);
}

TEST_F(SmartHide, HistogramThatCanonShowsAfterAMenuIsCanonsAgain)
{
    diagram_over_it(5);
    histogram.calls.clear();

    histogram.canon_shows_it();
    no_diagram(12);

    EXPECT_THAT(histogram.calls, IsEmpty());
    EXPECT_EQ(cine_canon_histogram.away, 0u);
}

TEST_F(SmartHide, DialogThatCanonHasDeletedIsForgotten)
{
    diagram_over_it(5);
    histogram.calls.clear();
    words[CINE_HISTOGRAM_DIALOG] = 0;

    no_diagram(20);

    EXPECT_THAT(histogram.calls, IsEmpty());
    EXPECT_EQ(cine_canon_histogram.away, 0u);
}

TEST_F(SmartHide, NewDialogThatCanonHasHiddenItselfStaysHidden)
{
    diagram_over_it(5);
    histogram.calls.clear();

    histogram.canon_makes_its_dialog_at(HISTOGRAM_DIALOG + 0x100);
    no_diagram(30);

    EXPECT_THAT(histogram.calls, IsEmpty());
    EXPECT_EQ(cine_canon_histogram.away, 0u);
}

TEST_F(SmartHide, SomethingThatIsNoDialogIsLeftAlone)
{
    words[HISTOGRAM_DIALOG] = 1;

    diagram_over_it(20);

    EXPECT_THAT(histogram.calls, IsEmpty());
}

class PointerThatIsNone : public SmartHide, public WithParamInterface<uint32_t> {};

INSTANTIATE_TEST_SUITE_P(Value, PointerThatIsNone, Values(0, 3, 0x800, 0x7FFFFFFC, 0x80000000, 0xE0000000));

TEST_P(PointerThatIsNone, IsNoDialog)
{
    words[CINE_HISTOGRAM_DIALOG] = GetParam();

    diagram_over_it(20);

    EXPECT_EQ(cine_canon_histogram_state_read(), uint32_t{CINE_HISTOGRAM_NONE});
    EXPECT_THAT(histogram.calls, IsEmpty());
}

TEST_P(PointerThatIsNone, IsNoWindow)
{
    words[HISTOGRAM_DIALOG + 4] = GetParam();

    diagram_over_it(20);

    EXPECT_EQ(cine_canon_histogram_state_read(), uint32_t{CINE_HISTOGRAM_NONE});
    EXPECT_THAT(histogram.calls, IsEmpty());
}

TEST_F(SmartHide, WordsForTheLogSayWhatIsThere)
{
    diagram_over_it(5);

    const struct cine_histogram_words read = cine_canon_histogram_read();

    EXPECT_EQ(read.dialog, HISTOGRAM_DIALOG);
    EXPECT_EQ(read.mark, MARK);
    EXPECT_EQ(read.window, HISTOGRAM_WINDOW);
    EXPECT_EQ(read.state, uint32_t{CINE_HISTOGRAM_HIDDEN});
}

// ---- the request to Canon's task ----

TEST_F(SmartHide, RequestWithoutAFreeTimerIsRepeatedAfterASecond)
{
    histogram.no_free_timer = true;
    diagram_over_it(1);
    histogram.no_free_timer = false;

    diagram_over_it(SECOND - 1);
    EXPECT_TRUE(histogram.is_seen());
    diagram_over_it(1);

    EXPECT_FALSE(histogram.is_seen());
}

TEST_F(SmartHide, RequestThatIsLostIsRepeatedAfterFiveSeconds)
{
    cine_canon_histogram_tick(1, 1, 0);
    histogram.waiting = nullptr;

    diagram_over_it(5 * SECOND);
    EXPECT_TRUE(histogram.is_seen());
    diagram_over_it(2);

    EXPECT_FALSE(histogram.is_seen());
}

TEST_F(SmartHide, RequestThatIsNoLongerWantedDoesNothing)
{
    cine_canon_histogram_tick(1, 1, 0);
    cine_canon_histogram_tick(0, 0, 0);

    histogram.canons_task_runs();

    EXPECT_THAT(histogram.calls, IsEmpty());
}

// ---- does a diagram lie over it? ----

// Canon's histogram is large, small, or small with red, green and blue, which is higher.
enum { NONE, LARGE = 1, SMALL = 2, SMALL_RGB = 4, ALL = 7 };

class Place : public testing::Test {
protected:
    void SetUp() override { words[CINE_CANON_SETTINGS] = SETTINGS; }

    // Which of Canon's three histograms this diagram would cover.
    static int covers(uint32_t choice)
    {
        return covers_with(0, 0, choice) * LARGE | covers_with(1, 0, choice) * SMALL | covers_with(1, 1, choice) * SMALL_RGB;
    }

private:
    static int covers_with(uint32_t small, uint32_t rgb, uint32_t choice)
    {
        words[SETTINGS + CINE_CANON_SETTINGS_HISTOGRAM_SIZE] = small;
        words[SETTINGS + CINE_CANON_SETTINGS_HISTOGRAM] = rgb;
        return cine_canon_histogram_is_covered(choice);
    }
};

struct Diagram {
    const char *name;
    uint32_t display;
    uint32_t type, size, left;
    int on_large_displays;  // rear screen with 1024 points in a line, viewfinder with 1600
    int on_small_displays;  // 900 and 1280
};

class DiagramAtItsPlace : public Place, public WithParamInterface<Diagram> {};

INSTANTIATE_TEST_SUITE_P(OnRear, DiagramAtItsPlace, Values(
    Diagram{"Line", REAR, CINE_LINE, 0, 0, NONE, NONE}, Diagram{"LineLeft", REAR, CINE_LINE, 0, 1, NONE, NONE},
    Diagram{"LargeLine", REAR, CINE_LINE, 1, 0, LARGE, LARGE}, Diagram{"LargeLineLeft", REAR, CINE_LINE, 1, 1, LARGE, LARGE},
    Diagram{"FullLine", REAR, CINE_LINE, 2, 0, ALL, ALL}, Diagram{"LargeRgbLeft", REAR, CINE_RGB, 1, 1, NONE, LARGE},
    Diagram{"LargeYPbPr", REAR, CINE_YPBPR, 1, 0, LARGE, LARGE}, Diagram{"Vectorscope", REAR, CINE_VECTOR, 0, 0, LARGE, LARGE},
    Diagram{"VectorscopeLeft", REAR, CINE_VECTOR, 0, 1, NONE, NONE}, Diagram{"LargeCie", REAR, CINE_CIE, 1, 0, ALL, ALL},
    Diagram{"LargeCieLeft", REAR, CINE_CIE, 1, 1, LARGE, ALL}), CaseName{});

INSTANTIATE_TEST_SUITE_P(OnFinder, DiagramAtItsPlace, Values(
    Diagram{"Line", FINDER, CINE_LINE, 0, 0, NONE, LARGE}, Diagram{"LineLeft", FINDER, CINE_LINE, 0, 1, NONE, NONE},
    Diagram{"LargeLine", FINDER, CINE_LINE, 1, 0, LARGE, LARGE}, Diagram{"LargeLineLeft", FINDER, CINE_LINE, 1, 1, NONE, NONE},
    Diagram{"FullLine", FINDER, CINE_LINE, 2, 0, LARGE | SMALL_RGB, ALL}, Diagram{"FullRgb", FINDER, CINE_RGB, 2, 0, LARGE, ALL},
    Diagram{"Vectorscope", FINDER, CINE_VECTOR, 0, 0, LARGE, LARGE}, Diagram{"LargeVectorscope", FINDER, CINE_VECTOR, 1, 0, LARGE | SMALL_RGB, ALL},
    Diagram{"LargeCieLeft", FINDER, CINE_CIE, 1, 1, NONE, NONE}, Diagram{"FullVectorscope", FINDER, CINE_VECTOR, 2, 0, LARGE, LARGE}), CaseName{});

TEST_P(DiagramAtItsPlace, CoversTheseOfCanons)
{
    const Diagram &diagram = GetParam();
    words[CINE_DISPLAY] = diagram.display;

    const int covered = covers(CINE_CHOICE_MAKE(diagram.type, diagram.size, 0, diagram.left));

    EXPECT_EQ(covered, CINE_REAR_WIDTH == 1024 ? diagram.on_large_displays : diagram.on_small_displays);
}

constexpr uint32_t LARGE_LINE = CINE_CHOICE_MAKE(CINE_LINE, 1, 0, 0);

TEST_F(Place, DiagramThatIsNotOnThisDisplayCoversNothing)
{
    EXPECT_EQ(covers(LARGE_LINE | CINE_NOT_REAR), NONE);
    EXPECT_EQ(covers(LARGE_LINE | CINE_NOT_FINDER), LARGE);
}

TEST_F(Place, DiagramOfTheRearScreenCoversNothingInTheViewfinder)
{
    words[CINE_DISPLAY] = FINDER;

    EXPECT_EQ(covers(LARGE_LINE | CINE_NOT_FINDER), NONE);
    EXPECT_EQ(covers(LARGE_LINE | CINE_NOT_REAR), LARGE);
}

TEST_F(Place, SettingsThatCannotBeReadCountAsTheLargeOne)
{
    words[CINE_CANON_SETTINGS] = 3;

    EXPECT_EQ(covers(LARGE_LINE), ALL);
}

TEST_F(Place, DiagramWithoutAPlanCoversIt) { EXPECT_EQ(covers(CINE_CHOICE_MAKE(15, 0, 0, 0)), ALL); }

struct Posture {
    const char *name;
    uint32_t display;
    uint32_t posture;
    bool left_covers;   // a vectorscope at the left side
    bool right_covers;
};

class CameraIsHeld : public Place, public WithParamInterface<Posture> {};

// Upright, Canon turns its histogram in the viewfinder, and on the one side it stands at the left.
INSTANTIATE_TEST_SUITE_P(As, CameraIsHeld, Values(
    Posture{"Level", FINDER, 0, false, true}, Posture{"UprightOnItsOneSide", FINDER, 1, true, false},
    Posture{"UprightOnTheOther", FINDER, 2, false, true}, Posture{"UpsideDown", FINDER, 3, false, true},
    Posture{"UprightWithTheRearScreen", REAR, 1, false, true}), CaseName{});

TEST_P(CameraIsHeld, HistogramStandsAtThisSide)
{
    const uint32_t size = GetParam().display == FINDER ? CINE_SIZE_TWICE : CINE_SIZE_NORMAL;
    words[CINE_DISPLAY] = GetParam().display;
    words[CINE_POSTURE] = GetParam().posture;

    EXPECT_EQ(cine_canon_histogram_is_covered(CINE_CHOICE_MAKE(CINE_VECTOR, size, 0, 1)), GetParam().left_covers);
    EXPECT_EQ(cine_canon_histogram_is_covered(CINE_CHOICE_MAKE(CINE_VECTOR, size, 0, 0)), GetParam().right_covers);
}

// ---- a diagram that was moved ----

class Moved : public Place {
protected:
    static void diagram_goes_to(uint32_t type, uint32_t display, uint32_t x, uint32_t top)
    {
        constexpr uint16_t SIZES[][3] = CINE_SIZES;
        struct cine_plan plan;
        ASSERT_EQ(cine_plan_make(type, SIZES[0][0], SIZES[0][1], display, &plan), 1u);
        cine_position[plan.moves] = cine_plan_position_near(&plan, x, top + 64);
    }
    static void line_goes_to(uint32_t display, uint32_t x, uint32_t top) { diagram_goes_to(CINE_LINE, display, x, top); }
};

struct Edge {
    const char *name;
    int lower_edge;  // of 480 parts of the rear screen
    int above, below;
};

class LowerEdge : public Moved, public WithParamInterface<Edge> {
protected:
    static constexpr int A_ROW = 4;  // points
    static void line_goes_to_the_edge_and(int rows)
    {
        line_goes_to(REAR, CINE_REAR_WIDTH * 3 / 4, (GetParam().lower_edge * CINE_REAR_HEIGHT + 479) / 480 + rows);
    }
};

INSTANTIATE_TEST_SUITE_P(OfTheHistogram, LowerEdge, Values(
    Edge{"Small", 94, ALL, LARGE | SMALL_RGB}, Edge{"SmallRgb", 130, LARGE | SMALL_RGB, LARGE}, Edge{"Large", 180, LARGE, NONE}), CaseName{});

TEST_P(LowerEdge, DiagramThatBeginsARowAboveItCovers)
{
    line_goes_to_the_edge_and(-A_ROW);

    EXPECT_EQ(covers(CINE_LINE), GetParam().above);
}

TEST_P(LowerEdge, DiagramThatBeginsARowBelowItDoesNot)
{
    line_goes_to_the_edge_and(A_ROW);

    EXPECT_EQ(covers(CINE_LINE), GetParam().below);
}

// Our histogram has the kind that Canon's setting says. With three colors it is narrower, and here it ends beside Canon's.
TEST_F(Moved, OurHistogramIsAsWideAsItsKind)
{
    diagram_goes_to(CINE_HISTOGRAM, REAR, CINE_REAR_WIDTH * 13 / 32, 16);

    words[SETTINGS + CINE_CANON_SETTINGS_HISTOGRAM] = 0;
    EXPECT_EQ(cine_canon_histogram_is_covered(CINE_HISTOGRAM), 1u);
    words[SETTINGS + CINE_CANON_SETTINGS_HISTOGRAM] = 1;
    EXPECT_EQ(cine_canon_histogram_is_covered(CINE_HISTOGRAM), 0u);
}

TEST_F(Moved, LeftOfItADiagramDoesNot)
{
    line_goes_to(REAR, 60, 40);

    EXPECT_EQ(covers(CINE_LINE), NONE);
}

TEST_F(Moved, EachDisplayHasAPlaceOfItsOwn)
{
    line_goes_to(REAR, 60, 40);
    line_goes_to(FINDER, CINE_FINDER_WIDTH * 3 / 4, 136);

    words[CINE_DISPLAY] = FINDER;

    EXPECT_EQ(covers(CINE_LINE), ALL);
}
