// The line in the viewfinder that says which button opens the quick row: when it comes and goes, and what it says.
// How to run it: README.md
// FROM: cine_quick_hint.c cine_menu_settings.c
#include <gmock/gmock.h>
#include <algorithm>
#include "case_name.h"
#include "fake_cine_settings.h"

extern "C" {
#include "cine_menu.h"
#include "cine_quick.h"
}

using testing::Values;
using testing::WithParamInterface;

constexpr uint32_t SECOND = 50;  // in ticks

// The hint is on, and the depth-of-field button opens the row.
class QuickHint : public testing::Test {
protected:
    QuickHint()
    {
        settings[CINE_SET_QUICK_HINT] = 1;
        settings[CINE_SET_QUICK_BUTTON] = CINE_BUTTON_DOF;
        settings[CINE_SET_BUTTON_SWITCHES] = CINE_SWITCHES_BAR;
    }
    // The eye is at the viewfinder. Returns in how many of these ticks the hint is there.
    static uint32_t look(uint32_t ticks)
    {
        uint32_t there = 0;
        for (uint32_t tick = 0; tick < ticks; tick++) {
            cine_quick_hint_tick(1);
            there += cine_quick_hint_state.on;
        }
        return there;
    }
    static void look_away() { cine_quick_hint_tick(0); }
    static void look_often(uint32_t times, uint32_t ticks)
    {
        for (uint32_t time = 0; time < times; time++) {
            look(ticks);
            look_away();
        }
    }
};

// ---- when it comes and goes ----

TEST_F(QuickHint, NothingInTheFirstSecond)
{
    EXPECT_EQ(look(SECOND - 1), 0u);
}

TEST_F(QuickHint, ComesAfterASecond)
{
    look(SECOND - 1);

    EXPECT_EQ(look(1), 1u);
}

TEST_F(QuickHint, StaysForThreeSeconds)
{
    EXPECT_EQ(look(20 * SECOND), 3 * SECOND);
}

TEST_F(QuickHint, GoesAtOnceWithTheEye)
{
    look(SECOND + 10);

    look_away();

    EXPECT_EQ(cine_quick_hint_state.on, 0u);
}

TEST_F(QuickHint, ComesAtTheFifthLookToo)
{
    look_often(4, 10 * SECOND);

    EXPECT_EQ(look(10 * SECOND), 3 * SECOND);
}

TEST_F(QuickHint, ComesNoMoreAfterFiveLooks)
{
    look_often(5, 10 * SECOND);

    EXPECT_EQ(look(10 * SECOND), 0u);
}

TEST_F(QuickHint, ShortLooksDoNotCount)
{
    look_often(20, SECOND - 1);

    EXPECT_EQ(look(10 * SECOND), 3 * SECOND);
}

// ---- when there is nothing to say ----

struct Setting {
    const char *name;
    uint32_t setting;
    int value;
};

class NoHint : public QuickHint, public WithParamInterface<Setting> {};

INSTANTIATE_TEST_SUITE_P(When, NoHint, Values(
    Setting{"ItIsOff", CINE_SET_QUICK_HINT, 0}, Setting{"NoButtonIsChosen", CINE_SET_QUICK_BUTTON, CINE_BUTTON_OFF},
    Setting{"TheButtonSwitchesTheDiagram", CINE_SET_BUTTON_SWITCHES, CINE_SWITCHES_FINDER}), CaseName{});

TEST_P(NoHint, Comes)
{
    settings[GetParam().setting] = GetParam().value;

    EXPECT_EQ(look(10 * SECOND), 0u);
}

TEST_P(NoHint, GoesAtOnce)
{
    look(SECOND + 10);

    settings[GetParam().setting] = GetParam().value;

    EXPECT_EQ(look(1), 0u);
}

TEST_P(NoHint, BeginsAnewAfterwards)
{
    look_often(5, 10 * SECOND);
    const int before = settings[GetParam().setting];
    settings[GetParam().setting] = GetParam().value;
    look(1);

    settings[GetParam().setting] = before;

    EXPECT_EQ(look(10 * SECOND), 3 * SECOND);
}

// ---- what it says ----

struct Words {
    const char *name;
    uint32_t button;
    const char *words;
};

class WordsOfTheHint : public testing::TestWithParam<Words> {
protected:
    struct live_dialog_item items[QUICK_ITEMS] = {};
};

INSTANTIATE_TEST_SUITE_P(For, WordsOfTheHint, Values(
    Words{"DepthOfField", CINE_BUTTON_DOF, "Hold the DOF button: scopes"}, Words{"Set", CINE_BUTTON_SET, "Hold SET: scopes"},
    Words{"Magnify", CINE_BUTTON_MAGNIFY, "Hold Magnify: scopes"}), CaseName{});

TEST_P(WordsOfTheHint, NameTheButton)
{
    cine_quick_hint_items_make(GetParam().button, items);

    EXPECT_STREQ(items[1].text, GetParam().words);
}

TEST_P(WordsOfTheHint, StandOnABlackGround)
{
    ASSERT_EQ(cine_quick_hint_items_make(GetParam().button, items), 2u);

    EXPECT_EQ(items[0].kind, +LIVE_ITEM_GROUND);
    EXPECT_EQ(items[1].kind, +LIVE_ITEM_TEXT);
}

// A letter of 16 points is at most 12 steps wide.
TEST_P(WordsOfTheHint, FitOnTheGround)
{
    cine_quick_hint_items_make(GetParam().button, items);

    EXPECT_LE(strlen(items[1].text) * 12, items[0].w);
    EXPECT_LE(strlen(items[1].text), LIVE_TEXT_LETTERS);
}

TEST_P(WordsOfTheHint, StandInTheMiddleOfTheViewfinder)
{
    cine_quick_hint_items_make(GetParam().button, items);

    EXPECT_EQ(items[0].x + items[0].w / 2, 360);
    EXPECT_EQ(items[1].y + items[1].h / 2, items[0].y + items[0].h / 2);
}
