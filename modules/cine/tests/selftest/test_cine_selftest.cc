// The rows that both Cine self-tests have, and the short one as a whole. Does a row say "bad" only when the tool did not do its work, and "not
// checked" when something else was in the way? And is the camera as before when it is over?
// How to run it: README.md
// FROM: door_cine_selftest.c door_cine_selftest_run.c door_cine_selftest_clip.c door_cine_selftest_long.c
// FROM: door_cine_testkit.c door_cine_testkit_card.c door_cine_testkit_buttons.c cine_markers_plan.c
#include "fake_selftest_camera.h"

using testing::ContainsRegex;
using testing::HasSubstr;
using testing::Range;
using testing::SizeIs;
using testing::StartsWith;
using testing::Values;
using testing::WithParamInterface;

constexpr int SECOND = 1000;  // ms

static struct cine_selftest_row open_and_close() { return row_of(cine_selftest_row_open_close, 0); }
static struct cine_selftest_row waveform() { return row_of(cine_selftest_row_diagrams, 0); }
static struct cine_selftest_row vectorscope() { return row_of(cine_selftest_row_diagrams, 1); }
static struct cine_selftest_row all_types() { return row_of(cine_selftest_row_diagrams, 2); }
static struct cine_selftest_row spot_and_line() { return row_of(cine_selftest_row_diagrams, 3); }
static struct cine_selftest_row fullscreen() { return row_of(cine_selftest_row_diagrams, 4); }
static struct cine_selftest_row histogram() { return row_of(cine_selftest_row_drawn, 0); }
static struct cine_selftest_row histogram_and_cie() { return row_of(cine_selftest_row_drawn, 1); }
static struct cine_selftest_row colors(int levels) { return row_of(cine_selftest_row_colors, levels); }
static struct cine_selftest_row markers(int sets) { return row_of(cine_selftest_row_markers, sets); }
static struct cine_selftest_row stops(int times) { return row_of(cine_selftest_row_stops, times); }

// ---- the short self-test, from its row on the page Debug ----

class ShortSelftest : public SelftestRow {
protected:
    void SetUp() override { cine_selftest_menu_add(); }

    void run_it() { reinterpret_cast<void (*)()>(menu_entries[0].priv)(); }
    std::string its_log() const { return camera.card.text("ML/LOGS/CINETEST.TXT"); }
};

TEST_F(ShortSelftest, AllRowsAreGoodWhenAllToolsWork)
{
    run_it();

    EXPECT_THAT(its_log(), HasSubstr("\nGOOD: 9 good, 0 bad, 0 not checked"));
    EXPECT_THAT(camera.screen.lines[Screen::TITLE], StartsWith("Cine self-test: GOOD"));
}

TEST_F(ShortSelftest, ScreenIsDrawnAnewAfterIt)
{
    run_it();

    EXPECT_GT(camera.redraws, 0);
}

TEST_F(ShortSelftest, TakesTwoMinutesAndOneClip)
{
    const int begin = clock.now;

    run_it();

    EXPECT_LT(clock.now - begin, 130 * SECOND);
    EXPECT_EQ(camera.clips, 1);
}

TEST_F(ShortSelftest, MenuSaysHowLongItTakes)
{
    menu_entries[0].update();

    EXPECT_STREQ(menu_entries[0].name, "Cine self-test");
    EXPECT_EQ(menu_value, "2 minutes");
}

// ---- a tool does not work ----

class ToolDoesNotWork : public SelftestRow, public WithParamInterface<RowCase> {
protected:
    void SetUp() override
    {
        camera.fault = GetParam().fault;
        camera.faulty_type = GetParam().type;
        run(GetParam().row);
    }
};

INSTANTIATE_TEST_SUITE_P(Unit, ToolDoesNotWork, Values(
    row_case("IsNotOpened", open_and_close(), Fault::OPENING_REFUSED, "BAD, reason"),
    row_case("IsNotAskedAbout", open_and_close(), Fault::OPENING_NOT_ANSWERED, "BAD, No answer in time."),
    row_case("CountsWithoutBeingAsked", open_and_close(), Fault::COUNTS_UNASKED, "BAD, The unit counted without"),
    row_case("StaysOpen", open_and_close(), Fault::UNIT_STAYS_OPEN, "BAD, The unit does not close."),
    row_case("IsNotOpenedAfterAStop", stops(1), Fault::OPENING_REFUSED, "BAD, Waveform: diagram not there.")), CaseName{});

INSTANTIATE_TEST_SUITE_P(Diagram, ToolDoesNotWork, Values(
    row_case("DoesNotCome", waveform(), Fault::DIAGRAM_MISSING, "BAD, Waveform: diagram not there."),
    row_case("GoesAway", vectorscope(), Fault::DIAGRAM_GOES_AWAY, "BAD, Vectorscope: diagram went away."),
    row_case("GetsNoNewMaps", all_types(), Fault::NO_NEW_MAPS, "BAD, RGB, right, 2x: only ", CINE_RGB),
    row_case("OnlyOneTypeIsMissing", fullscreen(), Fault::DIAGRAM_MISSING, "BAD, Vectorscope, full: diagram", CINE_VECTOR),
    row_case("SpotHasNoMark", spot_and_line(), Fault::MARK_MISSING, "BAD, Line+Spot: no orange mark"),
    row_case("CountsAnotherLine", spot_and_line(), Fault::OTHER_LINE, "BAD, Select Line: it counts line 101"),
    row_case("HistogramDoesNotCome", histogram(), Fault::DIAGRAM_MISSING, "BAD, Histogram: diagram not there.", CINE_HISTOGRAM),
    row_case("CieDiagramDoesNotCome", histogram_and_cie(), Fault::DIAGRAM_MISSING, "BAD, CIE diagram: diagram", CINE_CIE)), CaseName{});

INSTANTIATE_TEST_SUITE_P(FalseColor, ToolDoesNotWork, Values(
    row_case("DoesNotCome", colors(1), Fault::COLORS_MISSING, "BAD, Levels Auto: false color not there."),
    row_case("DoesNotGo", colors(4), Fault::COLORS_STAY, "BAD, The colors do not go away.")), CaseName{});

INSTANTIATE_TEST_SUITE_P(Markers, ToolDoesNotWork, Values(
    row_case("DoNotCome", markers(1), Fault::MARKERS_MISSING, "BAD, Center, lines, grid: markers not there."),
    row_case("DoNotGo", markers(3), Fault::MARKERS_STAY, "BAD, The markers do not go away."),
    row_case("AreNotDrawnByCanon", markers(3), Fault::MARKERS_NOT_DRAWN, "BAD, Center, lines, grid: Canon does not draw them."),
    row_case("AreNotDrawnAnew", markers(3), Fault::ONLY_FIRST_MARKERS_DRAWN, "BAD, Mask 75%, safe area: Canon does not draw them.")), CaseName{});

TEST_P(ToolDoesNotWork, RowSaysWhatIsBad) { EXPECT_THAT(verdict(), StartsWith(GetParam().says)); }

TEST_P(ToolDoesNotWork, ResultIsNotGood)
{
    EXPECT_THAT(result(), StartsWith("NOT GOOD: 1 good, 1 bad"));
    EXPECT_THAT(camera.screen.lines[Screen::LAST], HasSubstr("Bad: 2."));
}

// Only what was bad twice is bad.
TEST_P(ToolDoesNotWork, RowIsTriedASecondTime) { EXPECT_TRUE(was_tried_again()); }

// ---- something else is in the way ----

class SomethingInTheWay : public SelftestRow, public WithParamInterface<RowSituation> {
protected:
    void SetUp() override
    {
        GetParam().comes(camera);
        run(GetParam().row);
    }
};

INSTANTIATE_TEST_SUITE_P(Is, SomethingInTheWay, Values(
    RowSituation{"AMovieModeWithoutPowerForTheUnit", open_and_close(), [](SelftestCamera &camera) { camera.fault = Fault::UNIT_WITHOUT_POWER; },
        "not checked, reason"},
    RowSituation{"ALiveViewThatCannotBeStopped", stops(1), [](SelftestCamera &camera) { camera.refuses_stop = true; },
        "not checked, The live view could not be stopped."},
    RowSituation{"SomethingOverThePicture", all_types(), [](SelftestCamera &camera) { camera.clock.after(8000, [&camera] { camera.idle = false; }); },
        "not checked, "},
    RowSituation{"APictureThatStandsStill", histogram_and_cie(), [](SelftestCamera &camera) { camera.fault = Fault::NO_NEW_MAPS; },
        "not checked, Histogram: always the same."},
    RowSituation{"APictureTooDarkToCount", histogram(),
        [](SelftestCamera &camera) {
            camera.fault = Fault::DIAGRAM_MISSING;
            camera.faulty_type = CINE_HISTOGRAM;
            cine_drawn.why = CINE_NO_COUNT;
            cine_drawn.table = 1;
        },
        "not checked, Histogram: The picture is too dark and still to count."},
    RowSituation{"SomebodyAtTheViewfinder", waveform(),
        [](SelftestCamera &camera) {
            camera.fault = Fault::DIAGRAM_MISSING;
            camera.viewfinder_until = INT_MAX;
        },
        "not checked, The display changes."},
    RowSituation{"SomebodyAtTheViewfinderInTheSecondTry", waveform(),
        [](SelftestCamera &camera) {
            camera.fault = Fault::DIAGRAM_MISSING;
            camera.clock.after(30000, [&camera] { camera.viewfinder_until = INT_MAX; });  // in the second try
        },
        "not checked, Only once: Waveform: diagram not there."}), CaseName{});

TEST_P(SomethingInTheWay, RowIsNotChecked) { EXPECT_THAT(verdict(), StartsWith(GetParam().says)); }

TEST_P(SomethingInTheWay, ResultStaysGood) { EXPECT_THAT(result(), StartsWith("GOOD: 1 good, 0 bad, 1 not checked")); }

TEST_F(SelftestRow, SecondTryIsGoodAfterSomebodyWasAtTheViewfinder)
{
    camera.viewfinder_until = clock.now + 20 * SECOND;

    run(waveform());

    EXPECT_THAT(verdict(), StartsWith("good"));
}

// ---- stops of the live view ----

TEST_F(SelftestRow, HalfOfTheMapsIsSeenOverAllStops)
{
    camera.fault = Fault::HALF_OF_THE_MAPS;
    camera.picture_ms = 33;

    run(stops(20));

    EXPECT_THAT(verdict(), StartsWith("BAD, After the stops only "));
}

// With 30 pictures in a second a look can begin anywhere between two of them.
class MomentOfTheFirstPicture : public SelftestRow, public WithParamInterface<int> {};

INSTANTIATE_TEST_SUITE_P(Ms, MomentOfTheFirstPicture, Range(0, 33, 4));

TEST_P(MomentOfTheFirstPicture, TwentyStopsAreGood)
{
    camera.picture_ms = 33;
    clock.now += GetParam();

    run(stops(20));

    EXPECT_THAT(verdict(), StartsWith("good"));
}

// ---- the whole test ends ----

TEST_F(ShortSelftest, ButtonOfTheUserEndsIt)
{
    user_presses_a_button = true;
    clock.after(7 * SECOND, [this] { canon.button(ANY_BUTTON); });

    run_it();

    EXPECT_THAT(its_log(), HasSubstr("\n2 Unit opens and closes: not checked, A button was pressed."));
    EXPECT_THAT(its_log(), HasSubstr("\nSTOPPED: 1 good, 0 bad, 8 not checked"));
}

TEST_F(ShortSelftest, HeatEndsIt)
{
    clock.after(9 * SECOND, [this] { canon.words[CINE_HEAT] = 1; });

    run_it();

    EXPECT_THAT(its_log(), HasSubstr("not checked, The camera is too warm."));
    EXPECT_THAT(its_log(), HasSubstr("\nSTOPPED: "));
}

TEST_F(ShortSelftest, LiveViewThatStandsStillIsAFault)
{
    camera.live_picture_stands_still = true;

    run_it();

    EXPECT_THAT(its_log(), HasSubstr("BAD, The live view stands still."));
    EXPECT_THAT(its_log(), HasSubstr("\nNOT GOOD: "));
}

// These two belong to no row.
TEST_F(ShortSelftest, MapsOnTheWrongCoreAreAFault)
{
    camera.fault = Fault::WRONG_CORE;

    run_it();

    EXPECT_THAT(its_log(), HasSubstr("\nNOT GOOD: 9 good, 0 bad"));
    EXPECT_THAT(its_log(), ContainsRegex("wrong core [1-9]"));
}

TEST_F(ShortSelftest, SettingThatIsNotBackIsAFault)
{
    user_has_changed_more = true;
    clock.after(20 * SECOND, [this] { camera.settings[3] = 55; });

    run_it();

    EXPECT_THAT(its_log(), HasSubstr("settings NOT back"));
    EXPECT_THAT(its_log(), HasSubstr("\nNOT GOOD: 9 good, 0 bad"));
}

struct Start {
    const char *name;
    void (*comes)(SelftestCamera &camera);
    const char *says;
};

class CannotBegin : public ShortSelftest, public WithParamInterface<Start> {
protected:
    void SetUp() override
    {
        ShortSelftest::SetUp();
        GetParam().comes(camera);
        run_it();
    }
};

INSTANTIATE_TEST_SUITE_P(With, CannotBegin, Values(
    Start{"PhotoMode", [](SelftestCamera &camera) { camera.movie = false; }, "Switch to movie mode first."},
    Start{"TheMemoryOfTheMapsInUse", [](SelftestCamera &camera) { camera.canon.words[CINE_MEMORY_SET] = CINE_MEMORY_NOT_SEEN; }, "reason"}), CaseName{});

TEST_P(CannotBegin, FirstRowSaysWhy)
{
    EXPECT_THAT(its_log(), HasSubstr(std::string("\n1 Conditions: not checked, ") + GetParam().says));
}

TEST_P(CannotBegin, NothingIsTested)
{
    EXPECT_THAT(its_log(), HasSubstr("\nSTOPPED: 0 good, 0 bad, 9 not checked"));
    EXPECT_EQ(camera.clips, 0);
}

// ---- the card ----

TEST_F(ShortSelftest, CardThatTakesNoLogIsReportedInTheResult)
{
    camera.card.refuses = true;

    run_it();
    EXPECT_THAT(camera.screen.lines[Screen::LAST], HasSubstr("The card takes no log"));
    task_works_for(40 * SECOND);

    EXPECT_THAT(camera.notices, SizeIs(1));
}
