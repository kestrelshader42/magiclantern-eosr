// The changes in Canon's program: the words that are written and their order, and what is left when one step is refused. A change is whole or not
// there at all, and it is made only while a menu holds the live view off. When that is, test_cine_waveform_task.cc looks at.
// How to run it: README.md
// FROM: door_cine_canon_api.c
#include "case_name.h"
#include "fake_running_camera.h"
#include "mock_canon_program.h"

using testing::ElementsAre;
using testing::IsEmpty;
using testing::NiceMock;
using testing::Values;
using testing::WithParamInterface;

typedef std::vector<std::string> Steps;

class Hooks : public CanonsProgramTest {
protected:
    NiceMock<CanonProgram> canon;

    void SetUp() override
    {
        CanonsProgramTest::SetUp();
        camera.live_view_closes();
    }
};

// ---- when the live view is held off ----

struct Moment {
    const char *name;
    int live_view, mode, playback, clip;
    int held;
};
class LiveView : public Hooks, public WithParamInterface<Moment> {};

INSTANTIATE_TEST_SUITE_P(In, LiveView, Values(
    Moment{"AMenu", 0, 1, 0, 0, 1}, Moment{"AMovie", 1, 0, 0, 0, 0}, Moment{"NoMode", 0, 0, 0, 0, 0}, Moment{"Playback", 0, 1, 1, 0, 0},
    Moment{"AClip", 0, 1, 0, 1, 0}), CaseName{});

TEST_P(LiveView, IsHeldOffOnlyByAMenu)
{
    lv = GetParam().live_view;
    CURRENT_GUI_MODE = GetParam().mode;
    PLAY_OR_QR_MODE = GetParam().playback;
    RECORDING = GetParam().clip;

    EXPECT_EQ(cine_hooks_live_view_is_held(), GetParam().held);
}

// ---- the change for the waveform ----

TEST_F(Hooks, WaveformHasItsListsAndItsHook)
{
    EXPECT_EQ(cine_hooks_waveform_apply(), uint32_t{CINE_FINE});

    EXPECT_EQ(word_at(CINE_LIST_WORD), number_of(cine_lists));
    EXPECT_TRUE(hook_is_in(CINE_HOOK, door_hook(DISPLAY_PATH)));
    EXPECT_EQ(word_at(CINE_HOOK + 8), 0x22222222u) << "behind the hook";
}

TEST_F(Hooks, WaveformIsChangedInTheseSteps)
{
    cine_hooks_waveform_apply();

    EXPECT_THAT(camera.steps, ElementsAre("lists", "convert", "reserve", "remap", "remap", "remap", "interrupts off", "apply", "interrupts on"));
}

// Without the lists the unit has no right to write, and the jump may stand there only when the address behind it does.
TEST_F(Hooks, ListsComeFirstAndTheJumpLast)
{
    cine_hooks_waveform_apply();

    ASSERT_EQ(camera.patches.size(), 3u);
    EXPECT_EQ(number_of(camera.patches[0].addr), CINE_LIST_WORD);
    EXPECT_EQ(number_of(camera.patches[1].addr), CINE_HOOK + 4u);
    EXPECT_EQ(number_of(camera.patches[2].addr), CINE_HOOK);
}

TEST_F(Hooks, OnlyTheHookIsMarkedAsInstructions)
{
    cine_hooks_waveform_apply();

    ASSERT_EQ(camera.patches.size(), 3u);
    EXPECT_FALSE(camera.patches[0].is_instruction);
    EXPECT_TRUE(camera.patches[1].is_instruction);
    EXPECT_TRUE(camera.patches[2].is_instruction);
}

TEST_F(Hooks, HookStandsOnAWholeWord)
{
    EXPECT_EQ(door_hook_make(CINE_HOOK), 0u);
    EXPECT_EQ(door_hook_make(CINE_HOOK + 2), 1u);
}

// ---- false color and markers ----

struct Hook {
    const char *name;
    uint32_t which;
    uint32_t address;
    uint32_t function;  // of door_hook()
};
class OneHook : public Hooks, public WithParamInterface<Hook> {};

INSTANTIATE_TEST_SUITE_P(For, OneHook, Values(
    Hook{"FalseColor", CINE_HOOK_COLOURS, CINE_LEVEL_HOOK, LEVEL_UNIT}, Hook{"Markers", CINE_HOOK_MARKERS, CINE_FRAMES_HOOK, DRAW_FRAMES}),
    CaseName{});

TEST_P(OneHook, StandsAtItsPlace)
{
    EXPECT_EQ(cine_hooks_hook_apply(GetParam().which), uint32_t{CINE_FINE});

    EXPECT_TRUE(hook_is_in(GetParam().address, door_hook(GetParam().function)));
    expect_no_change_for_the_waveform();
}

TEST_P(OneHook, IsChangedInTheseSteps)
{
    cine_hooks_hook_apply(GetParam().which);

    EXPECT_THAT(camera.steps, ElementsAre("convert", "reserve", "remap", "remap", "interrupts off", "apply", "interrupts on"));
}

// ---- a step is refused ----

// The number of the step, the place and the error are for the log.
struct Refused {
    const char *name;
    Refusal refusal;
    uint32_t why;
    uint32_t noted;  // 0: nothing
    Steps steps;     // and none behind the refused one
};

class RefusedStep : public Hooks, public WithParamInterface<Refused> {
protected:
    void SetUp() override
    {
        Hooks::SetUp();
        camera.refusal = GetParam().refusal;
    }
    static void expect_refused(uint32_t why)
    {
        EXPECT_EQ(why, GetParam().why);
        EXPECT_THAT(camera.steps, testing::ElementsAreArray(GetParam().steps));
        EXPECT_EQ(cine_refused.step, GetParam().noted);
        EXPECT_EQ(cine_refused.error, GetParam().noted ? GetParam().refusal.error : 0);
        EXPECT_EQ(cine_refused.address != 0, GetParam().noted != 0);
        expect_no_change();
    }
};

class RefusedWaveform : public RefusedStep {};

INSTANTIATE_TEST_SUITE_P(Step, RefusedWaveform, Values(
    Refused{"Lists", {"lists", 1}, CINE_OTHER_PROGRAM, 0, {"lists"}},
    Refused{"Convert", {"convert", 1}, CINE_NO_PATCH, 0, {"lists", "convert"}},
    Refused{"Reserve", {"reserve", 1}, CINE_NO_PATCH, 1, {"lists", "convert", "reserve"}},
    Refused{"FirstPage", {"remap", 1}, CINE_NO_PATCH, 2, {"lists", "convert", "reserve", "remap"}},
    Refused{"SecondPage", {"remap", 1, 2}, CINE_NO_PATCH, 2, {"lists", "convert", "reserve", "remap", "remap"}},
    Refused{"Apply", {"apply", 1}, CINE_NO_PATCH, 3,
        {"lists", "convert", "reserve", "remap", "remap", "remap", "interrupts off", "apply", "interrupts on"}}), CaseName{});

TEST_P(RefusedWaveform, LeavesCanonsProgramAsItIs) { expect_refused(cine_hooks_waveform_apply()); }

class RefusedHook : public RefusedStep {};

INSTANTIATE_TEST_SUITE_P(Step, RefusedHook, Values(
    Refused{"Convert", {"convert", 1}, CINE_NO_PATCH, 0, {"convert"}},
    Refused{"Reserve", {"reserve", 1}, CINE_NO_PATCH, 1, {"convert", "reserve"}},
    Refused{"FirstPage", {"remap", 1}, CINE_NO_PATCH, 2, {"convert", "reserve", "remap"}},
    Refused{"SecondPage", {"remap", 1, 2}, CINE_NO_PATCH, 2, {"convert", "reserve", "remap", "remap"}},
    Refused{"Apply", {"apply", 1}, CINE_NO_PATCH, 3, {"convert", "reserve", "remap", "remap", "interrupts off", "apply", "interrupts on"}}),
    CaseName{});

TEST_P(RefusedHook, LeavesCanonsProgramAsItIs) { expect_refused(cine_hooks_hook_apply(CINE_HOOK_MARKERS)); }

// The other core did not come in time. The next try can be good.
class BusyCore : public RefusedStep {};

INSTANTIATE_TEST_SUITE_P(At, BusyCore, Values(
    Refused{"ThePages", {"remap", E_PATCH_CPU1_SUSPEND_FAIL}, CINE_NEXT_LIVE_VIEW, 2, {"convert", "reserve", "remap"}},
    Refused{"TheWords", {"apply", E_PATCH_CPU1_SUSPEND_FAIL}, CINE_NEXT_LIVE_VIEW, 3,
        {"convert", "reserve", "remap", "remap", "interrupts off", "apply", "interrupts on"}}), CaseName{});

TEST_P(BusyCore, MeansNotNow) { expect_refused(cine_hooks_hook_apply(CINE_HOOK_MARKERS)); }

TEST_F(Hooks, LiveViewThatIsBackEarlyMeansNotNow)
{
    camera.view_is_back_early = true;

    EXPECT_EQ(cine_hooks_waveform_apply(), uint32_t{CINE_NEXT_LIVE_VIEW});

    EXPECT_THAT(camera.steps, ElementsAre("lists", "convert", "reserve", "remap", "remap", "remap", "interrupts off", "interrupts on"));
    expect_no_change();
}

// ---- no step at all ----

struct NoChange {
    const char *name;
    void (*comes)();
    uint32_t why;
};
class NoChangeAtAll : public Hooks, public WithParamInterface<NoChange> {};

INSTANTIATE_TEST_SUITE_P(With, NoChangeAtAll, Values(
    NoChange{"TheTaskOnTheOtherCore", [] { camera.core = 1; }, CINE_NO_PATCH}, NoChange{"TheOtherCoreOff", [] { is_cpu1_ready = 0; }, CINE_NO_PATCH},
    NoChange{"AnotherProgram", [] { camera.program_known = false; }, CINE_OTHER_PROGRAM}), CaseName{});

TEST_P(NoChangeAtAll, NoStepIsMade)
{
    GetParam().comes();

    EXPECT_EQ(cine_hooks_waveform_apply(), GetParam().why);
    EXPECT_EQ(cine_hooks_hook_apply(CINE_HOOK_MARKERS), GetParam().why);
    EXPECT_EQ(cine_hooks_hook_apply(CINE_HOOK_MENU_TEXT), GetParam().why);

    EXPECT_THAT(camera.steps, IsEmpty());
}

// ---- the entry in Canon's menu: Canon's own task puts it in, through a timer ----

class MenuHook : public Hooks {
protected:
    static uint32_t apply() { return cine_hooks_hook_apply(CINE_HOOK_MENU_TEXT); }
    static bool is_in() { return hook_is_in(CANON_HOOK_MENU_TEXT, number_of(reinterpret_cast<const void *>(cine_hook_menu_text))); }
};

// A good answer of Canon's is the number of the timer: even, and not 0.
class GoodTimer : public MenuHook, public WithParamInterface<int> {};

INSTANTIATE_TEST_SUITE_P(Number, GoodTimer, Values(2, 0x24, 0x7E));

TEST_P(GoodTimer, PutsTheHookIn)
{
    camera.timer_answer = GetParam();

    EXPECT_EQ(apply(), uint32_t{CINE_FINE});

    EXPECT_TRUE(is_in());
}

TEST_F(MenuHook, StartOfThePageHasItsOwnPlace)
{
    EXPECT_EQ(cine_hooks_hook_apply(CINE_HOOK_MENU_START), uint32_t{CINE_FINE});

    EXPECT_TRUE(hook_is_in(CANON_HOOK_MENU_START, number_of(reinterpret_cast<const void *>(cine_hook_menu_start))));
}

TEST_F(MenuHook, SlowPartIsDoneBeforeCanonsTaskHasIt)
{
    apply();

    EXPECT_THAT(camera.steps,
        ElementsAre("convert", "reserve", "remap", "remap", "timer", "reserve", "remap", "remap", "interrupts off", "apply", "interrupts on"));
}

class RefusedMenuHook : public RefusedStep {};

INSTANTIATE_TEST_SUITE_P(Step, RefusedMenuHook, Values(
    Refused{"Convert", {"convert", 1}, CINE_NO_PATCH, 0, {"convert"}},
    Refused{"Reserve", {"reserve", 1}, CINE_NO_PATCH, 4, {"convert", "reserve"}},
    Refused{"FirstPage", {"remap", 1}, CINE_NO_PATCH, 5, {"convert", "reserve", "remap"}},
    Refused{"SecondPage", {"remap", 1, 2}, CINE_NO_PATCH, 5, {"convert", "reserve", "remap", "remap"}},
    Refused{"BusyCore", {"remap", E_PATCH_CPU1_SUSPEND_FAIL}, CINE_NEXT_LIVE_VIEW, 5, {"convert", "reserve", "remap"}},
    Refused{"ReserveInCanonsTask", {"reserve", 1, 2}, CINE_NO_PATCH, 1, {"convert", "reserve", "remap", "remap", "timer", "reserve"}},
    Refused{"ApplyInCanonsTask", {"apply", 1}, CINE_NO_PATCH, 3,
        {"convert", "reserve", "remap", "remap", "timer", "reserve", "remap", "remap", "interrupts off", "apply", "interrupts on"}}), CaseName{});

TEST_P(RefusedMenuHook, LeavesCanonsProgramAsItIs) { expect_refused(cine_hooks_hook_apply(CINE_HOOK_MENU_TEXT)); }

TEST_F(MenuHook, OddAnswerOfCanonsMeansNotNow)
{
    camera.timer_answer = 0x17;
    EXPECT_EQ(apply(), uint32_t{CINE_NEXT_LIVE_VIEW});
    expect_no_change();
    camera.timer_answer = 0x24;

    EXPECT_EQ(apply(), uint32_t{CINE_FINE});
}

TEST_F(MenuHook, TimerThatIsLateIsNotAskedForTwice)
{
    camera.timer_is_late = true;

    EXPECT_EQ(apply(), uint32_t{CINE_NEXT_LIVE_VIEW});
    EXPECT_EQ(apply(), uint32_t{CINE_NEXT_LIVE_VIEW});

    EXPECT_EQ(camera.steps_named("timer"), 1);
    expect_no_change();
}

TEST_F(MenuHook, TimerThatIsLateStillPutsTheHookIn)
{
    camera.timer_is_late = true;
    apply();
    camera.timer_is_late = false;

    EXPECT_EQ(apply(), uint32_t{CINE_FINE});

    EXPECT_TRUE(is_in());
}

TEST_F(MenuHook, NothingIsChangedWhenTheTimerComesAfterTheMenu)
{
    camera.timer_is_late = true;
    apply();
    camera.live_view_opens();
    camera.timer_is_late = false;

    msleep(20);

    expect_no_change();
}

TEST_F(MenuHook, TimerThatComesASecondTimeDoesNothing)
{
    apply();
    camera.steps.clear();

    camera.last_timer(0, nullptr);

    EXPECT_THAT(camera.steps, IsEmpty());
}

TEST_F(MenuHook, CanonsTaskOnTheOtherCoreIsNoPlaceForIt)
{
    camera.timer_core = 1;

    EXPECT_EQ(apply(), uint32_t{CINE_NO_PATCH});

    expect_no_change();
}
