// The button of the camera that switches false color or the markers: off, and back on the displays on which they were. When
// nothing comes, the page Cine says why.
// How to run it: README.md
// FROM: cine_page.c cine_page_rows.c fake_cine_page.c fake_magic_lantern.c cine_menu_settings.c cine_memory.c cine_testkit_log.c cine_crc.c
// FROM: cine_waveform.c cine_waveform_driver.c cine_waveform_layer_driver.c cine_waveform_program.c cine_waveform_open_driver.c cine_waveform_plan.c cine_scale.c cine_trace.c
// FROM: cine_drawn.c cine_cie.c cine_false_color.c cine_level_ranges_driver.c cine_markers.c cine_markers_plan.c
#include "fake_cine_page.h"

using testing::Combine;
using testing::Values;
using testing::WithParamInterface;

constexpr int REAR = 1, FINDER = 2, BOTH = 3;  // the displays on which a tool is on, 0: none

class ButtonOfTheCamera : public CinePage {
protected:
    ButtonOfTheCamera() { setting(CINE_SET_MARKER_GRID) = MARKER_WHITE; }  // so the markers have something to show
};

// ---- off, and on again ----

struct Tool {
    const char *name;
    uint32_t setting, before;  // before: where it is kept on which displays it was
    uint32_t other_tool;
    int other_at_first;
};

static void PrintTo(const Tool &tool, std::ostream *out) { *out << tool.name; }

constexpr Tool FALSE_COLOR = {"FalseColor", CINE_SET_FALSE_COLOR, CINE_OTHER_COLOUR_BEFORE, CINE_SET_MARKERS, BOTH};
constexpr Tool MARKERS = {"Markers", CINE_SET_MARKERS, CINE_OTHER_MARKERS_BEFORE, CINE_SET_FALSE_COLOR, 0};

class SwitchedTool : public ButtonOfTheCamera, public WithParamInterface<Tool> {
protected:
    static int &tool() { return setting(GetParam().setting); }
    static void press() { cine_page_tool_switch(GetParam().setting); }
};

INSTANTIATE_TEST_SUITE_P(Is, SwitchedTool, Values(FALSE_COLOR, MARKERS), CaseName{});

TEST_P(SwitchedTool, OnBothDisplaysTheFirstTime)
{
    tool() = 0;

    press();

    EXPECT_EQ(tool(), BOTH);
}

TEST_P(SwitchedTool, OffByTheNextPress)
{
    tool() = 0;
    press();

    press();

    EXPECT_EQ(tool(), 0);
}

TEST_P(SwitchedTool, WithoutAnEffectOnTheOtherTool)
{
    press();

    EXPECT_EQ(setting(GetParam().other_tool), GetParam().other_at_first);
}

// So the new value is saved.
TEST_P(SwitchedTool, AsAChangeOfTheSettings)
{
    const uint32_t changes = cine_settings_changes;

    press();

    EXPECT_NE(cine_settings_changes, changes);
}

// The settings file can hold anything.
TEST_P(SwitchedTool, OnBothDisplaysWhenTheFileIsDamaged)
{
    tool() = 0;
    other(GetParam().before) = 8;

    press();

    EXPECT_EQ(tool(), BOTH);
}

TEST_P(SwitchedTool, WithoutRememberingADamagedValue)
{
    tool() = 9;

    pass_time(60);

    EXPECT_EQ(other(GetParam().before), BOTH);
}

class ToolOnDisplays : public ButtonOfTheCamera, public WithParamInterface<std::tuple<Tool, int>> {
protected:
    ToolOnDisplays() : which(std::get<Tool>(GetParam()).setting), displays(std::get<int>(GetParam()))
    {
        setting(which) = displays;
        tick();
    }
    const uint32_t which;
    const int displays;
};

static std::string tool_and_displays(const testing::TestParamInfo<std::tuple<Tool, int>> &info)
{
    static const std::map<int, std::string> places = {
        {REAR, "OnTheRearScreen"}, {FINDER, "InTheViewfinder"}, {BOTH, "OnBoth"}};
    return std::get<Tool>(info.param).name + places.at(std::get<int>(info.param));
}

INSTANTIATE_TEST_SUITE_P(Is, ToolOnDisplays, Combine(Values(FALSE_COLOR, MARKERS), Values(REAR, FINDER, BOTH)),
    tool_and_displays);

TEST_P(ToolOnDisplays, SwitchedOffByThePress)
{
    cine_page_tool_switch(which);

    EXPECT_EQ(setting(which), 0);
}

TEST_P(ToolOnDisplays, BackWhereItWasByTheNextPress)
{
    cine_page_tool_switch(which);
    pass_time(600);

    cine_page_tool_switch(which);

    EXPECT_EQ(setting(which), displays);
}

TEST_P(ToolOnDisplays, BackWhereItWasAfterTheMenuHasSwitchedItOff)
{
    setting(which) = 0;
    pass_time(100);

    cine_page_tool_switch(which);

    EXPECT_EQ(setting(which), displays);
}

// ---- why nothing comes ----

constexpr int UNTIL_THE_ANSWER = 500;  // ms

struct Message {
    const char *name;
    uint32_t tool, status;  // status: what the part that draws it says
    const char *text;
};

class SwitchedOnTool : public ButtonOfTheCamera {
protected:
    static void switch_on(uint32_t tool, uint32_t status)
    {
        ml_wants.markers_status = ml_wants.colours_status = status;
        setting(tool) = 0;
        cine_page_tool_switch(tool);
    }
};

class ToolThatDoesNotCome : public SwitchedOnTool, public WithParamInterface<Message> {
protected:
    ToolThatDoesNotCome() { switch_on(GetParam().tool, GetParam().status); }
};

INSTANTIATE_TEST_SUITE_P(Is, ToolThatDoesNotCome, Values(
    Message{"MarkersWithTheNextLiveView", CINE_SET_MARKERS, CINE_NEXT_LIVE_VIEW, "Comes in a moment."},
    Message{"FalseColorWithTheNextLiveView", CINE_SET_FALSE_COLOR, CINE_NEXT_LIVE_VIEW, "Comes in a moment."},
    Message{"FalseColorWithoutItsHook", CINE_SET_FALSE_COLOR, CINE_NO_PATCH, cine_reason_text(CINE_NO_PATCH)}),
    CaseName{});

TEST_P(ToolThatDoesNotCome, HasNoMessageBeforeTheDisplayCouldAnswer)
{
    pass_time(UNTIL_THE_ANSWER - 20);

    EXPECT_EQ(ml.boxes, 0u);
}

TEST_P(ToolThatDoesNotCome, HasOneMessageWithTheReason)
{
    pass_time(5000);

    EXPECT_EQ(ml.boxes, 1u);
    EXPECT_STREQ(ml.box, GetParam().text);
}

TEST_F(SwitchedOnTool, ComesAfterTheClip)
{
    __recording = 3;
    switch_on(CINE_SET_FALSE_COLOR, CINE_NEXT_LIVE_VIEW);

    pass_time(UNTIL_THE_ANSWER);

    EXPECT_STREQ(ml.box, "Comes after the clip.");
}

TEST_F(SwitchedOnTool, IsNoMarkerWhenNoneHasAColor)
{
    setting(CINE_SET_MARKER_GRID) = MARKER_OFF;
    switch_on(CINE_SET_MARKERS, CINE_FINE);

    pass_time(UNTIL_THE_ANSWER);

    EXPECT_STREQ(ml.box, "No marker has a color yet.");
}

class ToolWithoutAMessage : public SwitchedOnTool, public WithParamInterface<Message> {};

INSTANTIATE_TEST_SUITE_P(Is, ToolWithoutAMessage, Values(
    Message{"FalseColorThatIsThere", CINE_SET_FALSE_COLOR, CINE_FINE, ""},
    Message{"MarkersThatAreThere", CINE_SET_MARKERS, CINE_FINE, ""},
    Message{"FalseColorOnTheOtherDisplay", CINE_SET_FALSE_COLOR, CINE_NOT_WANTED, ""},
    Message{"MarkersOnTheOtherDisplay", CINE_SET_MARKERS, CINE_NOT_WANTED, ""}), CaseName{});

TEST_P(ToolWithoutAMessage, SaysNothing)
{
    switch_on(GetParam().tool, GetParam().status);

    pass_time(5000);

    EXPECT_EQ(ml.boxes, 0u);
}

TEST_F(SwitchedOnTool, SaysNothingWhenOnlyTheOtherToolCannotCome)
{
    switch_on(CINE_SET_MARKERS, CINE_FINE);
    ml_wants.colours_status = CINE_NO_PATCH;

    pass_time(5000);

    EXPECT_EQ(ml.boxes, 0u);
}

TEST_F(SwitchedOnTool, SaysNothingWhenItIsSwitchedOffAgainAtOnce)
{
    switch_on(CINE_SET_FALSE_COLOR, CINE_NO_PATCH);
    pass_time(200);
    cine_page_tool_switch(CINE_SET_FALSE_COLOR);

    pass_time(5000);

    EXPECT_EQ(ml.boxes, 0u);
}

// ---- ready for a clip ----

// The change in Canon's program is made before a clip, so that the button works in it.
struct Job {
    const char *name;
    int switches;
    bool colors, markers;
};

class JobOfTheButton : public ButtonOfTheCamera {
protected:
    JobOfTheButton()
    {
        setting(CINE_SET_FALSE_COLOR) = setting(CINE_SET_MARKERS) = 0;
        setting(CINE_SET_QUICK_BUTTON) = CINE_BUTTON_DOF;
    }
};

class JobFromTheList : public JobOfTheButton, public WithParamInterface<Job> {};

INSTANTIATE_TEST_SUITE_P(Is, JobFromTheList, Values(
    Job{"Diagrams", CINE_SWITCHES_ALL, false, false}, Job{"DiagramOnTheRearScreen", CINE_SWITCHES_REAR, false, false},
    Job{"DiagramInTheViewfinder", CINE_SWITCHES_FINDER, false, false}, Job{"QuickBar", CINE_SWITCHES_BAR, false, false},
    Job{"FalseColor", CINE_SWITCHES_COLOUR, true, false}, Job{"Markers", CINE_SWITCHES_MARKERS, false, true}),
    CaseName{});

TEST_P(JobFromTheList, KeepsOnlyItsOwnToolReady)
{
    setting(CINE_SET_BUTTON_SWITCHES) = GetParam().switches;

    tick();

    EXPECT_EQ(ml_wants.colours, GetParam().colors ? CINE_COLOURS_READY : 0u);
    EXPECT_EQ(ml_wants.markers != nullptr, GetParam().markers);
}

TEST_F(JobOfTheButton, PassesMarkersOnAsSwitchedOff)
{
    setting(CINE_SET_BUTTON_SWITCHES) = CINE_SWITCHES_MARKERS;

    tick();

    ASSERT_NE(ml_wants.markers, nullptr);
    EXPECT_EQ(ml_wants.markers->common[MARKERS_SHOW], 0);
}

TEST_F(JobOfTheButton, KeepsNoMarkersReadyWithoutAButton)
{
    setting(CINE_SET_BUTTON_SWITCHES) = CINE_SWITCHES_MARKERS;
    setting(CINE_SET_QUICK_BUTTON) = CINE_BUTTON_OFF;

    tick();

    EXPECT_EQ(ml_wants.markers, nullptr);
}

TEST_F(JobOfTheButton, KeepsNoColorsReadyWithoutAButton)
{
    setting(CINE_SET_BUTTON_SWITCHES) = CINE_SWITCHES_COLOUR;
    setting(CINE_SET_QUICK_BUTTON) = CINE_BUTTON_OFF;

    tick();

    EXPECT_EQ(ml_wants.colours, 0u);
}
