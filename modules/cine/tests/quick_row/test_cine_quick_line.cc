// The buttons of the quick row that move the line of Select Line, and how one that is held goes on by itself.
// How to run it: README.md
// FROM: cine_quick_line.c cine_menu_settings.c cine_markers_plan.c cine_waveform_plan.c
#include <gmock/gmock.h>
#include <vector>
#include "case_name.h"
#include "fake_cine_settings.h"

extern "C" {
#include "cine_menu.h"
#include "cine_quick.h"

// 1: a page of the Canon-style menu is open, and Canon's own task may change the settings
static uint32_t menu_is_open;
uint32_t cine_video_page_is_busy(void) { return menu_is_open; }
}

using testing::ElementsAre;
using testing::IsEmpty;
using testing::Values;
using testing::ValuesIn;
using testing::WithParamInterface;

class QuickLine : public testing::Test {
protected:
    static uint32_t line_after(uint32_t button, uint32_t from)
    {
        cine_line_choose(from);
        cine_quick_line_press(button);
        return cine_line_read();
    }
};

// ---- one press ----

struct Press {
    const char *name;
    uint32_t height, button, from, to;
};

class PressedButton : public QuickLine, public WithParamInterface<Press> {
protected:
    PressedButton() { cine_waveform_state.height = GetParam().height; }
};

INSTANTIATE_TEST_SUITE_P(In720Lines, PressedButton, Values(
    Press{"Up1", 720, QUICK_UP_1, 360, 359}, Press{"Down1", 720, QUICK_DOWN_1, 360, 361},
    Press{"Up10", 720, QUICK_UP_10, 360, 350}, Press{"Down10", 720, QUICK_DOWN_10, 360, 370},
    Press{"Middle", 720, QUICK_MIDDLE, 4, 360}, Press{"Up10NearTheFirst", 720, QUICK_UP_10, 4, 0},
    Press{"Down10NearTheLast", 720, QUICK_DOWN_10, 715, 719},
    Press{"Down1AtTheLast", 720, QUICK_DOWN_1, 719, 719}), CaseName{});
INSTANTIATE_TEST_SUITE_P(In1080Lines, PressedButton, Values(
    Press{"Up1", 1080, QUICK_UP_1, 540, 539}, Press{"Down1", 1080, QUICK_DOWN_1, 540, 541},
    Press{"Up10", 1080, QUICK_UP_10, 540, 530}, Press{"Down10", 1080, QUICK_DOWN_10, 540, 550},
    Press{"Middle", 1080, QUICK_MIDDLE, 4, 540}, Press{"Up10NearTheFirst", 1080, QUICK_UP_10, 4, 0},
    Press{"Up1AtTheFirst", 1080, QUICK_UP_1, 0, 0}, Press{"Up10ToTheFirst", 1080, QUICK_UP_10, 10, 0},
    Press{"Up10AfterTheFirst", 1080, QUICK_UP_10, 12, 2}, Press{"Down10NearTheLast", 1080, QUICK_DOWN_10, 1075, 1079},
    Press{"Down10BeforeTheLast", 1080, QUICK_DOWN_10, 1067, 1077},
    Press{"Down1AtTheLast", 1080, QUICK_DOWN_1, 1079, 1079}),
    CaseName{});
// There are only even lines, so one step is two of them.
INSTANTIATE_TEST_SUITE_P(In2160Lines, PressedButton, Values(
    Press{"Up1", 2160, QUICK_UP_1, 1080, 1078}, Press{"Down1", 2160, QUICK_DOWN_1, 1080, 1082},
    Press{"Up10", 2160, QUICK_UP_10, 1080, 1070}, Press{"Down10", 2160, QUICK_DOWN_10, 1080, 1090},
    Press{"Middle", 2160, QUICK_MIDDLE, 4, 1080}, Press{"Up1ToTheFirst", 2160, QUICK_UP_1, 2, 0},
    Press{"Down10NearTheLast", 2160, QUICK_DOWN_10, 2154, 2158},
    Press{"Down1AtTheLast", 2160, QUICK_DOWN_1, 2158, 2158}),
    CaseName{});
INSTANTIATE_TEST_SUITE_P(BeforeTheFirstPicture, PressedButton, Values(
    Press{"Down1", 0, QUICK_DOWN_1, 540, 541}, Press{"Down1AtTheLast", 0, QUICK_DOWN_1, 1079, 1079}), CaseName{});

TEST_P(PressedButton, MovesTheLineWithinThePicture)
{
    EXPECT_EQ(line_after(GetParam().button, GetParam().from), GetParam().to);
}

TEST_F(QuickLine, MiddleIsTheExactMiddleOfAnyMovie)
{
    others[CINE_OTHER_LINE] = 541;

    cine_quick_line_press(QUICK_MIDDLE);

    EXPECT_EQ(others[CINE_OTHER_LINE], 540);
}

TEST_F(QuickLine, OtherButtonDoesNotMoveTheLine)
{
    EXPECT_EQ(line_after(QUICK_BACK, 100), 100u);
}

struct Button {
    const char *name;
    uint32_t button;
};

class ButtonWithOpenMenu : public QuickLine, public WithParamInterface<Button> {};

INSTANTIATE_TEST_SUITE_P(Is, ButtonWithOpenMenu, Values(
    Button{"Up10", QUICK_UP_10}, Button{"Up1", QUICK_UP_1}, Button{"Middle", QUICK_MIDDLE},
    Button{"Down1", QUICK_DOWN_1},
    Button{"Down10", QUICK_DOWN_10}), CaseName{});

TEST_P(ButtonWithOpenMenu, ChangesNothing)
{
    menu_is_open = 1;

    EXPECT_EQ(line_after(GetParam().button, 100), 100u);
}

// ---- a button that is held ----

constexpr uint32_t FINGER = 5, OTHER_FINGER = 6;  // numbers of two contacts
constexpr uint32_t PLACE = 5, OTHER_PLACE = 6;    // of two buttons of the row

class HeldButton : public QuickLine {
protected:
    // As the quick row does it in each tick of 20 ms. Returns the ticks in which the line went on by itself.
    static std::vector<uint32_t> hold(uint32_t ticks, uint32_t place = PLACE, uint32_t by = FINGER)
    {
        std::vector<uint32_t> steps;
        for (uint32_t tick = 0; tick < ticks; tick++)
            if (cine_quick_line_hold_count(place, by)) {
                cine_quick_line_repeat(QUICK_DOWN_1);
                steps.push_back(tick);
            }
        return steps;
    }
};

// Tick 0 is the one in which the button goes down: half a second, and then ten steps in a second.
TEST_F(HeldButton, GoesOnAfterHalfASecondAndThenTenTimesASecond)
{
    EXPECT_THAT(hold(41), ElementsAre(25, 30, 35, 40));
}

TEST_F(HeldButton, EachStepMovesTheLine)
{
    cine_line_choose(540);

    hold(41);

    EXPECT_EQ(cine_line_read(), 544u);
}

TEST_F(HeldButton, ReleaseAfterThatIsNoPress)
{
    hold(26);

    EXPECT_TRUE(cine_quick_line_hold_end(FINGER));
}

TEST_F(HeldButton, ReleaseIsForgottenAfterItWasAsked)
{
    hold(26);
    cine_quick_line_hold_end(FINGER);

    EXPECT_FALSE(cine_quick_line_hold_end(FINGER));
}

TEST_F(HeldButton, ShortPressIsAPress)
{
    hold(25);

    EXPECT_FALSE(cine_quick_line_hold_end(FINGER));
}

TEST_F(HeldButton, ReleaseOfAnotherFingerIsAPress)
{
    hold(26);

    EXPECT_FALSE(cine_quick_line_hold_end(OTHER_FINGER));
}

TEST_F(HeldButton, AnotherButtonBeginsAnew)
{
    hold(20);

    EXPECT_THAT(hold(25, OTHER_PLACE), IsEmpty());
}

TEST_F(HeldButton, AnotherFingerBeginsAnew)
{
    hold(20);

    EXPECT_THAT(hold(25, PLACE, OTHER_FINGER), IsEmpty());
}

TEST_F(HeldButton, NoButtonNeverGoesOn)
{
    EXPECT_THAT(hold(100, 0), IsEmpty());
}

TEST_F(HeldButton, FingerThatGoesToAnotherButtonIsAPress)
{
    hold(26);

    hold(3, OTHER_PLACE);

    EXPECT_FALSE(cine_quick_line_hold_end(FINGER));
}

// The finger slides off the button, and its release still belongs to what it has done.
TEST_F(HeldButton, FingerThatLeavesTheButtonIsNoPress)
{
    hold(26);

    hold(5, 0);

    EXPECT_TRUE(cine_quick_line_hold_end(FINGER));
}
