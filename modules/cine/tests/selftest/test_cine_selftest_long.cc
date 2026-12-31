// The rows that only the long Cine self-test has: Canon's pages and buttons, the quick row, playback and the long clip. And all of its rows once.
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

constexpr int SECOND = 1000, MINUTE = 60 * SECOND;  // ms

static struct cine_selftest_row canons_pages() { return long_row("Playback and menu"); }
static struct cine_selftest_row info_pages() { return long_row("INFO, Canon's histogram"); }
static struct cine_selftest_row canon_style_menu() { return long_row("Canon-style menu"); }
static struct cine_selftest_row quick_row() { return long_row("Quick row by touch"); }
static struct cine_selftest_row held_button() { return long_row("Quick row, held button"); }
static struct cine_selftest_row panel() { return long_row("Panel in a clip"); }
static struct cine_selftest_row held_in_clip() { return long_row("Held button in a clip"); }
static struct cine_selftest_row playback() { return long_row("Diagrams in playback"); }
static struct cine_selftest_row waveform_off() { return long_row("Waveform off"); }
static struct cine_selftest_row long_clip() { return long_row("Long clip"); }

// ---- the long self-test, from its row on the page Debug ----

class LongSelftest : public SelftestRow {
protected:
    std::string small_text;  // below the picture, when the clip was 11 minutes old

    void SetUp() override
    {
        cine_selftest_menu_add();
        camera.on_moment = [this] {
            const std::string &text = camera.screen.lines[Screen::SMALL];
            if (text.find("Long clip 11:") == 0)
                small_text = text;
        };
    }
    void run_it() { reinterpret_cast<void (*)()>(menu_entries[1].priv)(); }
    std::string its_log() const { return camera.card.text("ML/LOGS/CINELONG.TXT"); }
};

TEST_F(LongSelftest, AllRowsAreGoodInTheirFirstTryWhenAllToolsWork)
{
    run_it();

    EXPECT_THAT(its_log(), HasSubstr("\nGOOD: 21 good, 0 bad, 0 not checked"));
    EXPECT_THAT(its_log(), Not(HasSubstr("Once more")));
}

TEST_F(LongSelftest, OpensOnePageOfTheCanonStyleMenu)
{
    run_it();

    EXPECT_EQ(camera.menu_pages, 1);
}

TEST_F(LongSelftest, TakesLessThan25Minutes)
{
    const int begin = clock.now;

    run_it();

    EXPECT_LT(clock.now - begin, 25 * MINUTE);
}

TEST_F(LongSelftest, LastClipHasTwelveMinutes)
{
    run_it();

    EXPECT_EQ(camera.clips, 5);
    EXPECT_NEAR(camera.longest_clip, 12 * MINUTE + 7 * SECOND, 8 * SECOND);
}

TEST_F(LongSelftest, LongClipHasALineForEachMinute)
{
    run_it();

    EXPECT_EQ(count_in(its_log(), "  minute "), 12);
    EXPECT_THAT(its_log(), HasSubstr("  minute 1: "));
    EXPECT_THAT(its_log(), HasSubstr("  minute 12: "));
    EXPECT_THAT(its_log(), HasSubstr("1000 in minute 1, 1000 in minute 12"));
}

TEST_F(LongSelftest, LongClipSaysHowToSkipIt)
{
    run_it();

    EXPECT_THAT(small_text, HasSubstr("SET: skip the rest"));
}

TEST_F(LongSelftest, MenuSaysHowLongItTakes)
{
    menu_entries[1].update();

    EXPECT_STREQ(menu_entries[1].name, "Cine self-test, long");
    EXPECT_EQ(menu_value, "23 minutes");
}

// ---- a tool does not work ----

class ToolDoesNotWork : public SelftestRow, public WithParamInterface<RowCase> {
protected:
    void SetUp() override
    {
        camera.fault = GetParam().fault;
        run(GetParam().row);
    }
};

INSTANTIATE_TEST_SUITE_P(CanonsPages, ToolDoesNotWork, Values(
    row_case("DiagramStaysInPlayback", canons_pages(), Fault::DIAGRAM_OVER_OTHER_PAGES, "BAD, PLAY: the diagram stays."),
    row_case("NoDiagramOnAPageOfInfo", info_pages(), Fault::DIAGRAM_MISSING, "BAD, Waveform: diagram not there."),
    row_case("CanonsHistogramStays", info_pages(), Fault::HISTOGRAM_STAYS, "BAD, Page 1: Canon's histogram stays."),
    row_case("CanonsHistogramIsNotBack", info_pages(), Fault::HISTOGRAM_LOST, "BAD, Page 1: Canon's histogram is not back."),
    row_case("CanonsHistogramGoesForASmallDiagram", info_pages(), Fault::HISTOGRAM_GOES, "BAD, Page 1: Canon's histogram goes."),
    row_case("CanonsHistogramIsNotThere", info_pages(), Fault::HISTOGRAM_NOWHERE, "BAD, Page 1: Canon's histogram ")), CaseName{});

INSTANTIATE_TEST_SUITE_P(CanonStyleMenu, ToolDoesNotWork, Values(
    row_case("HasNoEntry", canon_style_menu(), Fault::ENTRY_MISSING, "BAD, No entry in Canon's menu."),
    row_case("DoesNotOpen", canon_style_menu(), Fault::PAGE_MISSING, "BAD, The page did not open."),
    row_case("DoesNotStayOpen", canon_style_menu(), Fault::PAGE_GOES, "BAD, The page did not stay open.")), CaseName{});

INSTANTIATE_TEST_SUITE_P(QuickRow, ToolDoesNotWork, Values(
    row_case("HasNoSymbol", quick_row(), Fault::SYMBOL_MISSING, "BAD, The symbol does not appear"),
    row_case("DoesNotOpen", quick_row(), Fault::SYMBOL_DEAD, "BAD, The quick row does not open."),
    row_case("HasButtonsThatDoNothing", quick_row(), Fault::BUTTONS_DEAD, "BAD, The button Vector does nothing"),
    row_case("DoesNotMoveTheDiagram", quick_row(), Fault::DIAGRAM_NOT_MOVED, "BAD, The diagram does not move"),
    row_case("DoesNotPutTheDiagramBack", quick_row(), Fault::DIAGRAM_NOT_BACK, "BAD, The diagram does not come back."),
    row_case("DoesNotGo", quick_row(), Fault::ROW_STAYS, "BAD, The quick row does not go away."),
    row_case("DoesNotOpenByTheHeldButton", held_button(), Fault::HELD_BUTTON_DEAD, "BAD, Quick row by the held button: the held button does nothing.")),
    CaseName{});

INSTANTIATE_TEST_SUITE_P(InAClip, ToolDoesNotWork, Values(
    row_case("PanelDoesNotOpen", panel(), Fault::PANEL_MISSING, "BAD, The button Menu does nothing"),
    row_case("PanelChangesNothing", panel(), Fault::PANEL_LINE_DEAD, "BAD, A line of the panel changes nothing."),
    row_case("PanelDoesNotClose", panel(), Fault::PANEL_STAYS, "BAD, The panel does not close by itself."),
    row_case("HeldButtonDoesNothing", held_in_clip(), Fault::HELD_BUTTON_DEAD, "BAD, False color: the held button does nothing."),
    row_case("MarkersDoNotGo", held_in_clip(), Fault::MARKERS_STAY, "BAD, Markers: does not go."),
    row_case("FalseColorDoesNotCome", held_in_clip(), Fault::BOTH_MISSING_IN_CLIP, "BAD, False color: does not come.")), CaseName{});

INSTANTIATE_TEST_SUITE_P(Playback, ToolDoesNotWork, Values(
    row_case("HasNoDiagram", playback(), Fault::STILL_DIAGRAM_MISSING, "BAD, Waveform does not come in playback: reason"),
    row_case("DiagramStaysOverTheLiveView", playback(), Fault::STILL_DIAGRAM_STAYS, "BAD, The diagram of playback stays.")), CaseName{});

INSTANTIATE_TEST_SUITE_P(Off, ToolDoesNotWork, Values(
    row_case("UnitWorksAllTheSame", waveform_off(), Fault::UNIT_USED_WHILE_OFF, "BAD, The unit is used while it is off.")), CaseName{});

TEST_P(ToolDoesNotWork, RowSaysWhatIsBad) { EXPECT_THAT(verdict(), StartsWith(GetParam().says)); }

TEST_P(ToolDoesNotWork, RowIsTriedASecondTime)
{
    EXPECT_TRUE(was_tried_again());
    EXPECT_THAT(result(), StartsWith("NOT GOOD: 1 good, 1 bad"));
}

// ---- a button does nothing ----

struct Button {
    const char *name;
    struct cine_selftest_row row;
    int button;
    const char *says;
};

class DeadButton : public SelftestRow, public WithParamInterface<Button> {
protected:
    void SetUp() override { camera.button_is_dead(GetParam().button); }
};

INSTANTIATE_TEST_SUITE_P(Is, DeadButton, Values(
    Button{"Play", canons_pages(), CINE_KEY_PLAY, "not checked, The button PLAY had no effect."},
    Button{"Menu", canons_pages(), CINE_KEY_MENU, "not checked, The button MENU had no effect."},
    Button{"Info", info_pages(), CINE_KEY_INFO, "not checked, The button INFO had no effect."},
    Button{"PlayForPlayback", playback(), CINE_KEY_PLAY, "not checked, The button PLAY had no effect."},
    Button{"MenuForTheCanonStyleMenu", canon_style_menu(), CINE_KEY_MENU, "not checked, Canon's menu did not open."},
    Button{"RecForThePanel", panel(), CINE_KEY_REC, "not checked, The button REC had no effect."},
    Button{"RecForTheHeldButton", held_in_clip(), CINE_KEY_REC, "not checked, The button REC had no effect."},
    Button{"RecForTheLongClip", long_clip(), CINE_KEY_REC, "not checked, The button REC had no effect."},
    Button{"SetForTheQuickRow", held_button(), CINE_KEY_SET, "not checked, The button SET does not arrive."},
    Button{"SetInAClip", held_in_clip(), CINE_KEY_SET, "not checked, The button SET does not arrive."}), CaseName{});

TEST_P(DeadButton, RowIsNotChecked)
{
    run(GetParam().row);

    EXPECT_THAT(verdict(), StartsWith(GetParam().says));
    EXPECT_THAT(result(), StartsWith("GOOD: 1 good, 0 bad, 1 not checked"));
}

class DeadButtonThatTheUserPresses : public DeadButton {};

INSTANTIATE_TEST_SUITE_P(Is, DeadButtonThatTheUserPresses, Values(
    Button{"Play", canons_pages(), CINE_KEY_PLAY, "good"}, Button{"Menu", canons_pages(), CINE_KEY_MENU, "good"},
    Button{"Info", info_pages(), CINE_KEY_INFO, "good"}, Button{"PlayForPlayback", playback(), CINE_KEY_PLAY, "good"}), CaseName{});

TEST_P(DeadButtonThatTheUserPresses, RowIsGood)
{
    camera.user_is_there = true;

    run(GetParam().row);

    EXPECT_THAT(verdict(), StartsWith(GetParam().says));
}

// ---- the pages of INFO ----

TEST_F(SelftestRow, QuickRowLooksForAPageThatHasItsSymbol)
{
    camera.page_without_symbol = 1;

    run(quick_row());

    EXPECT_THAT(verdict(), StartsWith("good"));
    EXPECT_EQ(camera.info_page, 1u);
}

TEST_F(SelftestRow, QuickRowIsNotCheckedWithoutAPageThatHasItsSymbol)
{
    camera.page_without_symbol = 1;
    camera.button_is_dead(CINE_KEY_INFO);

    run(quick_row());

    EXPECT_THAT(verdict(), StartsWith("not checked, The button INFO had no effect."));
}

TEST_F(SelftestRow, PageOfTheUserComesBackAfterAButtonBetweenTwoPages)
{
    user_presses_a_button = true;
    camera.on_info_page = [this] {
        if (camera.info_page == 2 && !cine_testkit_user_key_read())
            canon.button(CINE_KEY_MENU);
    };

    run(info_pages());

    EXPECT_THAT(result(), StartsWith("STOPPED: "));
    EXPECT_EQ(camera.info_page, 1u);
}

TEST_F(SelftestRow, PageOfTheUserThatDoesNotComeBackIsAFault)
{
    user_has_changed_more = true;
    camera.on_info_page = [this] { camera.button_is_dead(CINE_KEY_INFO); };  // it has worked once

    run(info_pages());

    EXPECT_THAT(result(), StartsWith("NOT GOOD: "));
    EXPECT_THAT(log(), HasSubstr("the page of INFO is another one than before: 2"));
}

// ---- something else is in the way ----

class SomethingInTheWay : public SelftestRow, public WithParamInterface<RowSituation> {};

INSTANTIATE_TEST_SUITE_P(Is, SomethingInTheWay, Values(
    RowSituation{"NoPictureOnTheCard", playback(), [](SelftestCamera &camera) { camera.pictures_on_card = 0; },
        "not checked, Waveform in playback: No photo or clip"},
    RowSituation{"SomebodyAtTheViewfinder", quick_row(), [](SelftestCamera &camera) { camera.display = 1; }, "not checked, Only on the rear screen."},
    RowSituation{"ASlowCardForThePanel", panel(),
        [](SelftestCamera &camera) {
            camera.clip_ends_after = 5000;
            camera.clip_memory = 90;
        },
        "not checked, Card too slow"},
    RowSituation{"AnEndOfTheClipForTheHeldButton", held_in_clip(), [](SelftestCamera &camera) { camera.clip_ends_after = 5000; },
        "not checked, Canon ended the clip."},
    RowSituation{"ASlowCardForTheLongClip", long_clip(),
        [](SelftestCamera &camera) {
            camera.clip_ends_after = 5000;
            camera.clip_memory = 90;
        },
        "not checked, Card too slow"},
    RowSituation{"NoRoomForALongClip", long_clip(), [](SelftestCamera &camera) { camera.free_mb = 230; }, "not checked, Not enough room on the card"}),
    CaseName{});

TEST_P(SomethingInTheWay, RowIsNotChecked)
{
    GetParam().comes(camera);

    run(GetParam().row);

    EXPECT_THAT(verdict(), StartsWith(GetParam().says));
    EXPECT_THAT(result(), StartsWith("GOOD: 1 good, 0 bad, 1 not checked"));
}

// Canon's own histogram is on this page of playback, so another one is shown meanwhile.
TEST_F(SelftestRow, PageOfPlaybackComesBack)
{
    camera.playback_page = 2;

    run(playback());

    EXPECT_THAT(verdict(), StartsWith("good"));
    EXPECT_EQ(camera.playback_page, 2u);
}

// ---- the long clip ----

struct Late {
    const char *name;
    Fault fault;
    const char *says;
};

class LongClipWithAFault : public SelftestRow, public WithParamInterface<Late> {};

INSTANTIATE_TEST_SUITE_P(Is, LongClipWithAFault, Values(
    Late{"DiagramGoesAfterThreeMinutes", Fault::DIAGRAM_MISSING_LATE_IN_CLIP, "BAD, Long clip 3:"},
    Late{"DiagramIsNotBackAfterIt", Fault::DIAGRAM_MISSING_AFTER_CLIP, "BAD, After the clip: diagram not there."}), CaseName{});

TEST_P(LongClipWithAFault, IsBadAndNotRecordedASecondTime)
{
    camera.fault = GetParam().fault;

    run(long_clip());

    EXPECT_THAT(verdict(), StartsWith(GetParam().says));
    EXPECT_FALSE(was_tried_again());
    EXPECT_THAT(result(), StartsWith("NOT GOOD: 1 good, 1 bad"));
    EXPECT_THAT(camera.screen.lines[Screen::LAST], HasSubstr("Bad: 2."));
}

class SetInTheLongClip : public SelftestRow {
protected:
    void set_is_pressed()
    {
        canon.button(CINE_KEY_SET);
        canon.button(CINE_KEY_SET + 1);
    }
};

TEST_F(SetInTheLongClip, SkipsTheRest)
{
    camera.on_clip_records = [this] { clock.after(MINUTE, [this] { set_is_pressed(); }); };

    run(long_clip());

    EXPECT_THAT(verdict(), StartsWith("good"));
    EXPECT_THAT(log(), HasSubstr("60 s of 374 s, ended by SET"));
    EXPECT_EQ(count_in(log(), "  minute "), 1);
}

TEST_F(SetInTheLongClip, DoesNotReachCanon)
{
    camera.on_clip_records = [this] { clock.after(MINUTE, [this] { set_is_pressed(); }); };

    run(long_clip());

    EXPECT_THAT(camera.received_in_long_clip, Not(Contains(CINE_KEY_SET)));
}

TEST_F(SetInTheLongClip, DoesNotCountBeforeTheClip)
{
    camera.on_clip_begins = [this] { set_is_pressed(); };

    run(long_clip());

    EXPECT_THAT(verdict(), StartsWith("good"));
    EXPECT_THAT(log(), Not(HasSubstr("ended by SET")));
}

TEST_F(SelftestRow, LongClipIsAsLongAsTheCardHasRoom)
{
    camera.free_mb = 1700;

    run(long_clip());

    EXPECT_THAT(verdict(), StartsWith("good"));
    EXPECT_THAT(log(), HasSubstr("144 s are planned, 625 MB in a minute, room for 1500 MB"));
    EXPECT_NEAR(camera.longest_clip, 142 * SECOND, 8 * SECOND);
}

TEST_F(SelftestRow, LongClipEndsWhileThereIsStillRoom)
{
    camera.free_mb = 1700;
    camera.mb_per_second = 20;  // more than was planned

    run(long_clip());

    EXPECT_THAT(verdict(), StartsWith("good"));
    EXPECT_THAT(log(), HasSubstr(", no more room\n"));
    EXPECT_NEAR(camera.longest_clip, 82 * SECOND, 12 * SECOND);
}
