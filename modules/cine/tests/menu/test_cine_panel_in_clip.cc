// The button Menu of the quick row while a clip runs: Canon opens no menu then, so the settings come as a panel over
// the live picture. The user's fingers, dials and SET go through the real quick row; the page Cine and the menu are the
// real ones too.
// How to run it: README.md
// FROM: cine_page.c cine_page_rows.c cine_waveform.c cine_waveform_driver.c cine_waveform_layer_driver.c
// FROM: cine_waveform_program.c cine_waveform_open_driver.c cine_waveform_plan.c cine_crc.c cine_scale.c cine_trace.c
// FROM: cine_drawn.c cine_cie.c cine_false_color.c cine_level_ranges_driver.c cine_markers.c cine_markers_plan.c
// FROM: cine_menu_settings.c cine_memory.c cine_testkit_log.c cine_menu.c cine_menu_form.c cine_menu_rows.c
// FROM: cine_menu_digits.c cine_menu_number.c cine_menu_number_form.c cine_dialog.c cine_dialog_table.c
// FROM: cine_dialog_items.c cine_quick_drag.c cine_quick_hint.c cine_quick_hold.c cine_quick_items.c cine_quick_keys.c
// FROM: cine_quick_line.c cine_quick_menu.c cine_quick_row.c cine_quick_tap.c cine_quick_touch.c cine_panel.c
// FROM: cine_panel_go.c cine_panel_lines.c fake_magic_lantern.c fake_canon_dialog.c fake_canon_menu.c
#include "fake_quick_screen.h"

#define _Static_assert static_assert  // its name in C
extern "C" {
#include "cine_panel.h"
}

using testing::Contains;
using testing::IsSupersetOf;
using testing::Not;

using Words = std::vector<std::string>;

constexpr uint32_t CANONS = 0, OURS = 1;
constexpr uint32_t SECOND = 50;     // ticks

// What both displays have in common: a clip runs.
template <class Screen> class PanelInClip : public Screen {
protected:
    void SetUp() override
    {
        Screen::SetUp();
        cine_memory.state = CINE_MEMORY_NO_CHANGE;  // the diagrams have their memory
        Screen::ram(CINE_CLIP) = CINE_CLIP_RECORDS;
        Screen::wait(12);
    }
    static bool is_open()
    {
        return cine_quick_row_state.row == QUICK_PANEL && cine_quick_row_state.live.dialog && view().panel;
    }
    static union cine_panel_view view() { return {cine_quick_row_state.live.drawn[1]}; }
    // All words on the panel
    static Words seen()
    {
        Words words;
        for (const CanonItem &item : Screen::items())
            if (*canon_word(&item))
                words.push_back(canon_word(&item));
        return words;
    }
};

class PanelOnRearScreen : public PanelInClip<QuickRowOnRearScreen> {
protected:
    void SetUp() override
    {
        PanelInClip::SetUp();
        open();
        press("Menu");
        ASSERT_TRUE(is_open());
    }

    // A finger on these words, one after the other
    static void touch_words(const Words &all)
    {
        for (const std::string &words : all)
            touch_word(words);
    }
    static void touch_word(const std::string &words)
    {
        for (const CanonItem &item : items())
            if (canon_word(&item) == words) {
                tap({uint32_t(item.x + item.w / 2), uint32_t(item.y + item.h / 2)});
                return;
            }
        ADD_FAILURE() << "there is no " << words;
    }
    static uint32_t touch_close() { return tap({CINE_PANEL_LEFT + CINE_PANEL_WIDTH - 20, CINE_PANEL_TOP + 20}); }
};

TEST_F(PanelOnRearScreen, OpensInsteadOfCanonsMenu)
{
    EXPECT_THAT(seen(), IsSupersetOf({"Assistance Functions", "WFM: LCD", "WFM: VF"}));
    EXPECT_EQ(canon.posts, 0u);
}

TEST_F(PanelOnRearScreen, TapOnAShortListTakesTheNextValue)
{
    touch_word("WFM: LCD");
    EXPECT_EQ(setting(CINE_SET_SCOPE_REAR), 1);

    touch_word("WFM: LCD");
    EXPECT_EQ(setting(CINE_SET_SCOPE_REAR), 0);
}

TEST_F(PanelOnRearScreen, TapOnAValueOfALongListTakesItAndShowsItInTheRow)
{
    touch_word("WFM Function");
    EXPECT_THAT(seen(), Contains("CIE Diagram"));

    touch_word("Histogram");

    EXPECT_EQ(setting(CINE_SET_SCOPE_KIND), CINE_KIND_HISTOGRAM);
    EXPECT_THAT(seen(), IsSupersetOf({"Assistance Functions", "WFM Function", "Histogram"}));
}

TEST_F(PanelOnRearScreen, BackLeavesAListWithoutAChange)
{
    touch_words({"WFM Function", "Back"});

    EXPECT_THAT(seen(), IsSupersetOf({"Assistance Functions", "Waveform Monitor"}));
}

TEST_F(PanelOnRearScreen, ArrowsTurnToTheLinesThatAreNotSeen)
{
    EXPECT_THAT(seen(), Not(Contains("Extended Settings")));

    touch_word("Dn");
    EXPECT_THAT(seen(), Contains("Extended Settings"));
    EXPECT_THAT(seen(), Not(Contains("WFM: LCD")));

    touch_word("Up");
    EXPECT_THAT(seen(), Contains("WFM: LCD"));
}

TEST_F(PanelOnRearScreen, ValueOnAPageBehindAPageIsChanged)
{
    touch_words({"Dn", "Extended Settings", "Trace and Lines", "Attack"});

    EXPECT_EQ(setting(CINE_SET_TRACE_ATTACK), 1);
}

TEST_F(PanelOnRearScreen, BackGoesThroughThePagesToTheRowsThatOpenedThem)
{
    touch_words({"Dn", "Extended Settings", "Trace and Lines"});

    touch_word("Back");
    EXPECT_EQ(view().page, CINE_PAGE_EXTENDED);
    EXPECT_EQ(view().focus, 1u);

    touch_word("Back");
    EXPECT_EQ(view().page, CINE_PAGE_FIRST);
    EXPECT_EQ(view().focus, 6u);
}

TEST_F(PanelOnRearScreen, GrayRowSaysForTwoSecondsWhy)
{
    touch_words({"Dn", "Extended Settings", "Dn", "Markers", "Center Marker"});

    touch_word("Center Marker Type");
    EXPECT_THAT(seen(), Not(Contains("Center Marker Type")));
    EXPECT_THAT(seen(), IsSupersetOf({"Set Center Marker to a color to use this", "function."}));

    wait(2 * SECOND);
    EXPECT_THAT(seen(), Contains("Center Marker Type"));
    EXPECT_EQ(setting(CINE_SET_MARKER_CENTER_TYPE), 0);
}

TEST_F(PanelOnRearScreen, RowOfADiagramSaysThatItsMemoryIsInUse)
{
    cine_memory.state = CINE_MEMORY_USED;
    wait(1);

    touch_word("WFM: LCD");

    EXPECT_THAT(seen(), IsSupersetOf({"The camera uses the memory of the", "diagrams."}));
    EXPECT_EQ(setting(CINE_SET_SCOPE_REAR), 0);
}

TEST_F(PanelOnRearScreen, SelectLineOpensItsOwnRow)
{
    touch_words({"Waveform Settings", "Type", "Select Line", "Dn", "Select Line"});

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_LINE_NUMBER);
    EXPECT_THAT(buttons(), Contains("Line 540"));
}

TEST_F(PanelOnRearScreen, ResetPositionPutsTheDiagramsBackAndGoes)
{
    cine_position_choose(0, CINE_PLACE(400u, 200u));
    cine_position_choose(1, CINE_PLACE(400u, 200u));
    wait(12);
    touch_words({"Dn", "Extended Settings", "Button and Touch", "Dn"});

    touch_word("Reset Position");

    EXPECT_EQ(cine_position_read(0), 0u);
    EXPECT_EQ(cine_position_read(1), 0u);
    EXPECT_THAT(seen(), Not(Contains("Reset Position")));
    EXPECT_THAT(seen(), Contains("Viewfinder Hint"));
}

TEST_F(PanelOnRearScreen, ShowsAValueThatIsChangedSomewhereElse)
{
    cine_setting_choose(CINE_SET_SCOPE_KIND, CINE_KIND_VECTOR);
    wait(12);

    EXPECT_THAT(seen(), Contains("Vectorscope"));
}

// ---- when it closes ----

TEST_F(PanelOnRearScreen, FingerBesideItIsCanons)
{
    EXPECT_EQ(tap({700, 440}), CANONS);

    EXPECT_TRUE(is_open());
}

TEST_F(PanelOnRearScreen, XClosesItAndGivesItsPlaceBackToCanon)
{
    EXPECT_EQ(touch_close(), OURS);
    EXPECT_EQ(cine_quick_row_state.row, +QUICK_CLOSED);

    EXPECT_EQ(tap({60, 200}), CANONS);
}

TEST_F(PanelOnRearScreen, XClosesItAlsoWhileAClipBegins)
{
    ram(CINE_CLIP) = 1;

    touch_close();

    EXPECT_EQ(cine_quick_row_state.row, +QUICK_CLOSED);
}

TEST_F(PanelOnRearScreen, GoesOnWorkingWhenTheClipHasEnded)
{
    ram(CINE_CLIP) = 0;

    touch_word("WFM: LCD");

    EXPECT_EQ(setting(CINE_SET_SCOPE_REAR), 1);
}

TEST_F(PanelOnRearScreen, ClosesEightSecondsAfterTheLastFinger)
{
    wait(6 * SECOND);
    touch_word("WFM: LCD");

    wait(380);
    EXPECT_TRUE(is_open());

    wait(40);
    EXPECT_EQ(cine_quick_row_state.row, +QUICK_CLOSED);
}

TEST_F(PanelOnRearScreen, ComesBackAfterAShortTimeWithoutTheLivePicture)
{
    canon.movie = 0;
    wait(20);
    EXPECT_FALSE(row_is_on_screen());

    canon.movie = 1;
    wait(12);
    EXPECT_TRUE(is_open());
}

TEST_F(PanelOnRearScreen, StaysClosedAfterALongerTimeWithoutTheLivePicture)
{
    canon.movie = 0;
    wait(40);
    EXPECT_EQ(cine_quick_row_state.row, +QUICK_CLOSED);

    canon.movie = 1;
    wait(20);
    EXPECT_FALSE(is_open());
}

// ---- the viewfinder ----

class PanelInViewfinder : public PanelInClip<QuickRowInViewfinder> {
protected:
    void SetUp() override
    {
        PanelInClip::SetUp();
        open();
        choose(QUICK_MENU);
        ASSERT_TRUE(is_open());
    }
    static void turn(uint32_t event)
    {
        turn_dial(event);
        wait(5);
    }
};

TEST_F(PanelInViewfinder, OpensInsteadOfCanonsMenu)
{
    EXPECT_THAT(seen(), Contains("Assistance Functions"));
    EXPECT_EQ(canon.posts, 0u);
}

TEST_F(PanelInViewfinder, SetTakesTheNextValueOfTheRowWithTheFocus)
{
    press_set();
    EXPECT_EQ(setting(CINE_SET_SCOPE_REAR), 1);
    EXPECT_EQ(setting(CINE_SET_SCOPE_FINDER), 0);

    press_set();
    EXPECT_EQ(setting(CINE_SET_SCOPE_REAR), 0);
}

TEST_F(PanelInViewfinder, DialMovesTheFocus)
{
    turn(LIVE_DIAL_FIRST);
    EXPECT_EQ(view().focus, 1u);

    turn(LIVE_DIAL_FIRST + 1);
    EXPECT_EQ(view().focus, 0u);
}
