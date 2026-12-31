// The quick row as it is written for Canon's window system: which buttons stand in it, where, with which words, and which of them are bright.
// How to run it: README.md
// FROM: cine_quick_items.c cine_menu_digits.c
#include <gmock/gmock.h>
#include <string>
#include <vector>
#include "case_name.h"

extern "C" {
#include "cine_quick.h"
}

using testing::Contains;
using testing::ElementsAre;
using testing::IsEmpty;
using testing::Not;
using testing::Values;
using testing::WithParamInterface;

using Rect = std::vector<int>;  // left, top, width, height
constexpr uint32_t REAR = 0, FINDER = 1;
constexpr uint32_t WAVEFORM = LOOK_ON, VECTORSCOPE = LOOK_ON | LOOK_VECTOR, HISTOGRAM = LOOK_ON | LOOK_HISTOGRAM, CIE = VECTORSCOPE | LOOK_CIE;
constexpr uint32_t GAIN_4X = CINE_GAIN_FOUR << LOOK_GAIN_AT;

// In the viewfinder one button has the focus.
static constexpr uint32_t focus_on(uint32_t place) { return (place + 1) << LOOK_FOCUS_AT; }

struct Button {
    std::string words;  // both lines, as "Wave- form"
    Rect at;
    uint32_t color;
    bool bar;  // the yellow one below it
};

// The row as it stands on the display
class QuickRowItems : public testing::Test {
protected:
    void draw(uint32_t display, uint32_t look, uint32_t line = 0)
    {
        items.resize(QUICK_ITEMS);
        items.resize(cine_quick_row_items_make(display, look, line, items.data()));
        for (const struct live_dialog_item &item : items)
            take(item);
        if (display == REAR)
            buttons.erase(buttons.begin());  // the symbol
    }
    static Rect rect_of(const struct live_dialog_item &item) { return {item.x, item.y, item.w, item.h}; }
    void take(const struct live_dialog_item &item)
    {
        if (item.kind == LIVE_ITEM_GROUND)
            grounds.push_back(rect_of(item));
        else if (item.kind == LIVE_ITEM_BUTTON)
            buttons.push_back({"", rect_of(item), item.colour, false});
        else if (item.kind == LIVE_ITEM_FIELD)
            buttons.back().bar = true;
        else if (item.kind == LIVE_ITEM_WORD)
            buttons.back().words += (buttons.back().words.empty() ? "" : " ") + std::string(item.word, strnlen(item.word, sizeof(item.word)));
    }
    std::vector<std::string> words() const
    {
        std::vector<std::string> all;
        for (const Button &button : buttons)
            all.push_back(button.words);
        return all;
    }
    std::vector<std::string> bright() const
    {
        std::vector<std::string> all;
        for (const Button &button : buttons)
            if (button.color == LIVE_BUTTON_CHOSEN)
                all.push_back(button.words);
        return all;
    }
    std::vector<std::string> with_bar() const
    {
        std::vector<std::string> all;
        for (const Button &button : buttons)
            if (button.bar)
                all.push_back(button.words);
        return all;
    }

    std::vector<struct live_dialog_item> items;
    std::vector<Rect> grounds;
    std::vector<Button> buttons;
};

// ---- the symbol ----

TEST_F(QuickRowItems, SymbolIsCanonsHistogramWhileTheRowIsClosed)
{
    draw(REAR, QUICK_CLOSED);

    ASSERT_EQ(items.size(), 2u);
    EXPECT_EQ(rect_of(items[0]), Rect({488, 422, 73, 54}));
    EXPECT_EQ(items[1].colour, CANON_PICTURE_HISTOGRAM);
}

TEST_F(QuickRowItems, SymbolOfAnOpenRowIsAnX)
{
    draw(REAR, QUICK_FIRST);

    EXPECT_EQ(items[1].kind, +LIVE_ITEM_PICTURE);
    EXPECT_EQ(items[1].colour, CANON_PICTURE_CLOSE);
}

TEST_F(QuickRowItems, ViewfinderHasNoSymbol)
{
    draw(FINDER, QUICK_FIRST | focus_on(1));

    EXPECT_THAT(items, testing::Each(testing::Field(&live_dialog_item::kind, testing::Ne(LIVE_ITEM_PICTURE))));
}

// ---- which buttons a row has ----

struct Row {
    const char *name;
    uint32_t display, look;
    std::vector<std::string> words;
};

class WordsOfTheRow : public QuickRowItems, public WithParamInterface<Row> {};

INSTANTIATE_TEST_SUITE_P(OnRearScreen, WordsOfTheRow, Values(
    Row{"First", REAR, QUICK_FIRST | WAVEFORM,
        {"WFM Off", "Wave- form", "Vector- scope", "Histo- gram", "CIE", "Marks", "Place Locked", "< Left", "Size Normal", "Menu"}},
    Row{"FirstWithoutADiagram", REAR, QUICK_FIRST, {"WFM Off", "Wave- form", "Vector- scope", "Histo- gram", "CIE", "Marks", "Menu"}},
    Row{"Waveform", REAR, QUICK_WAVEFORM | WAVEFORM, {"Back", "Line", "Line +Spot", "Select Line", "RGB", "YPbPr", "Gain 1x", "Menu"}},
    Row{"Vectorscope", REAR, QUICK_VECTOR | VECTORSCOPE, {"Back", "Normal", "Spot", "Lines", "Gain 1x", "Menu"}},
    Row{"SelectLine", REAR, QUICK_LINE_NUMBER | WAVEFORM, {"Back", "Up 10", "Up 1", "Line 1079", "Down 1", "Down 10"}}), CaseName{});
// Its one line has no room for all of them: histogram and CIE diagram stand in the row of the vectorscope, Menu only in the first row.
INSTANTIATE_TEST_SUITE_P(InViewfinder, WordsOfTheRow, Values(
    Row{"First", FINDER, QUICK_FIRST | WAVEFORM | focus_on(1),
        {"WFM Off", "Wave- form", "Vector- scope", "Marks", "Place Locked", "< Left", "Size Normal", "Menu"}},
    Row{"Waveform", FINDER, QUICK_WAVEFORM | WAVEFORM | focus_on(1), {"Back", "Line", "Line +Spot", "Select Line", "RGB", "YPbPr", "Gain 1x"}},
    Row{"Vectorscope", FINDER, QUICK_VECTOR | VECTORSCOPE | focus_on(1), {"Back", "Normal", "Spot", "Lines", "Histo- gram", "CIE", "Gain 1x"}},
    Row{"SelectLine", FINDER, QUICK_LINE_NUMBER | WAVEFORM | focus_on(1), {"Back", "Up 10", "Up 1", "Line 1079", "Down 1", "Down 10"}}), CaseName{});

TEST_P(WordsOfTheRow, AreThose)
{
    draw(GetParam().display, GetParam().look, 1079);

    EXPECT_EQ(words(), GetParam().words);
}

TEST_P(WordsOfTheRow, NoButtonStandsBehindTheLastPlace)
{
    EXPECT_EQ(cine_quick_row_button_at(GetParam().look, cine_quick_row_places_count(GetParam().look)), +QUICK_NONE);
}

struct Look {
    const char *name;
    uint32_t look, button;
};

static std::vector<uint32_t> buttons_of(uint32_t look)
{
    std::vector<uint32_t> buttons;
    for (uint32_t place = 0; place < cine_quick_row_places_count(look); place++)
        buttons.push_back(cine_quick_row_button_at(look, place));
    return buttons;
}

class ButtonInTheRow : public testing::TestWithParam<Look> {};

INSTANTIATE_TEST_SUITE_P(Is, ButtonInTheRow, Values(
    Look{"SizeOfVectorscope", QUICK_FIRST | VECTORSCOPE, QUICK_SIZE},
    Look{"SizeOfWaveformWithGain4x", QUICK_FIRST | WAVEFORM | GAIN_4X, QUICK_SIZE},
    Look{"SizeOfCieDiagram", QUICK_FIRST | CIE | GAIN_4X, QUICK_SIZE},
    Look{"SizeOfFullscreen", QUICK_FIRST | WAVEFORM | LOOK_FULL, QUICK_SIZE},
    Look{"GainOfVectorscope", QUICK_VECTOR | VECTORSCOPE, QUICK_GAIN},
    Look{"GainOfVectorscopeWithGain4x", QUICK_VECTOR | VECTORSCOPE | GAIN_4X, QUICK_GAIN},
    Look{"MenuInAClip", QUICK_FIRST | LOOK_CLIP, QUICK_MENU}), CaseName{});

TEST_P(ButtonInTheRow, IsThereOnce)
{
    EXPECT_THAT(buttons_of(GetParam().look), Contains(GetParam().button).Times(1));
}

class ButtonLeftOut : public testing::TestWithParam<Look> {};

// Fullscreen has one place. The vectorscope has one size with gain 4x, and the diagrams of the processor have no gain.
INSTANTIATE_TEST_SUITE_P(Is, ButtonLeftOut, Values(
    Look{"SizeWithoutADiagram", QUICK_FIRST, QUICK_SIZE}, Look{"SideWithoutADiagram", QUICK_FIRST, QUICK_SIDE},
    Look{"PlaceWithoutADiagram", QUICK_FIRST, QUICK_LOCK}, Look{"SideOfFullscreen", QUICK_FIRST | WAVEFORM | LOOK_FULL, QUICK_SIDE},
    Look{"PlaceOfFullscreen", QUICK_FIRST | WAVEFORM | LOOK_FULL, QUICK_LOCK},
    Look{"SizeOfVectorscopeWithGain4x", QUICK_FIRST | VECTORSCOPE | GAIN_4X, QUICK_SIZE},
    Look{"GainOfHistogram", QUICK_WAVEFORM | HISTOGRAM, QUICK_GAIN}, Look{"GainOfCieDiagram", QUICK_VECTOR | CIE, QUICK_GAIN}), CaseName{});

TEST_P(ButtonLeftOut, WhereItWouldDoNothing)
{
    EXPECT_THAT(buttons_of(GetParam().look), Not(Contains(GetParam().button)));
}

TEST_F(QuickRowItems, ButtonLeftOutKeepsItsPlaceEmpty)
{
    draw(REAR, QUICK_FIRST);

    EXPECT_EQ(buttons.back().words, "Menu");
    EXPECT_EQ(buttons.back().at, Rect({536, 314, 70, 52}));
}

// ---- where they stand ----

TEST_F(QuickRowItems, SevenButtonsStandInALineAndTheOthersAbove)
{
    draw(REAR, QUICK_FIRST | WAVEFORM);

    std::vector<Rect> places;
    for (const Button &button : buttons)
        places.push_back(button.at);
    EXPECT_THAT(places, ElementsAre(Rect{104, 368, 70, 52}, Rect{176, 368, 70, 52}, Rect{248, 368, 70, 52}, Rect{320, 368, 70, 52},
                                    Rect{392, 368, 70, 52}, Rect{464, 368, 70, 52}, Rect{536, 368, 70, 52}, Rect{392, 314, 70, 52},
                                    Rect{464, 314, 70, 52}, Rect{536, 314, 70, 52}));
}

TEST_F(QuickRowItems, EightButtonsStandInOneLineInTheViewfinder)
{
    draw(FINDER, QUICK_FIRST | WAVEFORM | focus_on(1));

    std::vector<Rect> places;
    for (const Button &button : buttons)
        places.push_back(button.at);
    EXPECT_THAT(places, ElementsAre(Rect{52, 328, 76, 52}, Rect{130, 328, 76, 52}, Rect{208, 328, 76, 52}, Rect{286, 328, 76, 52},
                                    Rect{364, 328, 76, 52}, Rect{442, 328, 76, 52}, Rect{520, 328, 76, 52}, Rect{598, 328, 76, 52}));
}

// ---- words that say what is chosen ----

struct Chosen {
    const char *name;
    uint32_t look;
    const char *words;
};

class ButtonSays : public QuickRowItems, public WithParamInterface<Chosen> {};

INSTANTIATE_TEST_SUITE_P(That, ButtonSays, Values(
    Chosen{"PlaceIsLocked", QUICK_FIRST | WAVEFORM, "Place Locked"}, Chosen{"PlaceIsFree", QUICK_FIRST | WAVEFORM | LOOK_FREE, "Place Free"},
    Chosen{"DiagramWouldGoToTheLeft", QUICK_FIRST | WAVEFORM, "< Left"},
    Chosen{"DiagramWouldGoToTheRight", QUICK_FIRST | WAVEFORM | LOOK_LEFT, "Right >"},
    Chosen{"SizeIsNormal", QUICK_FIRST | WAVEFORM, "Size Normal"},
    Chosen{"SizeIsTwice", QUICK_FIRST | WAVEFORM | CINE_TWICE << LOOK_SIZE_AT, "Size 2x"},
    Chosen{"SizeIsFullscreen", QUICK_FIRST | WAVEFORM | LOOK_FULL | CINE_FULLSCREEN << LOOK_SIZE_AT, "Full- screen"},
    Chosen{"GainIsNone", QUICK_WAVEFORM | WAVEFORM, "Gain 1x"},
    Chosen{"GainIsTwo", QUICK_WAVEFORM | WAVEFORM | CINE_GAIN_TWO << LOOK_GAIN_AT, "Gain 2x"},
    Chosen{"GainIsFour", QUICK_WAVEFORM | WAVEFORM | GAIN_4X, "Gain 4x"}), CaseName{});

TEST_P(ButtonSays, WhatIsChosen)
{
    draw(REAR, GetParam().look);

    EXPECT_THAT(words(), Contains(GetParam().words));
}

struct Line {
    const char *name;
    uint32_t line;
    const char *words;
};

class NumberOfTheLine : public QuickRowItems, public WithParamInterface<Line> {};

INSTANTIATE_TEST_SUITE_P(With, NumberOfTheLine, Values(
    Line{"NoLineAbove", 0, "Line 0"}, Line{"TwoDigits", 99, "Line 99"}, Line{"ThreeDigits", 540, "Line 540"},
    Line{"TheLastOfAMovieInEightK", 4318, "Line 4318"}), CaseName{});

TEST_P(NumberOfTheLine, StandsInTheMiddle)
{
    draw(REAR, QUICK_LINE_NUMBER | WAVEFORM, GetParam().line);

    EXPECT_EQ(words()[3], GetParam().words);
}

// ---- what is on ----

struct On {
    const char *name;
    uint32_t look;
    std::vector<std::string> on;
};

class WhatIsOn : public QuickRowItems, public WithParamInterface<On> {};

INSTANTIATE_TEST_SUITE_P(InTheFirstRow, WhatIsOn, Values(
    On{"NoDiagram", QUICK_FIRST, {"WFM Off"}}, On{"NoDiagramButAChosenOne", QUICK_FIRST | LOOK_VECTOR, {"WFM Off"}},
    On{"Waveform", QUICK_FIRST | WAVEFORM, {"Wave- form"}}, On{"Vectorscope", QUICK_FIRST | VECTORSCOPE, {"Vector- scope"}},
    On{"Markers", QUICK_FIRST | LOOK_MARKS, {"WFM Off", "Marks"}},
    On{"FreePlace", QUICK_FIRST | WAVEFORM | LOOK_FREE, {"Wave- form", "Place Free"}}), CaseName{});
INSTANTIATE_TEST_SUITE_P(OfTheWaveform, WhatIsOn, Values(
    On{"Line", QUICK_WAVEFORM | WAVEFORM | CINE_TYPE_LINE << LOOK_TYPE_AT, {"Line"}},
    On{"Spot", QUICK_WAVEFORM | WAVEFORM | CINE_TYPE_SPOT << LOOK_TYPE_AT, {"Line +Spot"}},
    On{"SelectLine", QUICK_WAVEFORM | WAVEFORM | CINE_TYPE_ONE_LINE << LOOK_TYPE_AT, {"Select Line"}},
    On{"Rgb", QUICK_WAVEFORM | WAVEFORM | CINE_TYPE_RGB << LOOK_TYPE_AT, {"RGB"}},
    On{"Ypbpr", QUICK_WAVEFORM | WAVEFORM | CINE_TYPE_YPBPR << LOOK_TYPE_AT, {"YPbPr"}}), CaseName{});
INSTANTIATE_TEST_SUITE_P(OfTheVectorscope, WhatIsOn, Values(
    On{"Normal", QUICK_VECTOR | VECTORSCOPE, {"Normal"}}, On{"Spot", QUICK_VECTOR | VECTORSCOPE | LOOK_SPOT, {"Spot"}},
    On{"Lines", QUICK_VECTOR | VECTORSCOPE | LOOK_LINES, {"Normal", "Lines"}}), CaseName{});

TEST_P(WhatIsOn, IsBrightOnTheRearScreen)
{
    draw(REAR, GetParam().look);

    EXPECT_EQ(bright(), GetParam().on);
    EXPECT_THAT(with_bar(), IsEmpty());
}

TEST_P(WhatIsOn, HasABarInTheViewfinder)
{
    draw(FINDER, GetParam().look | focus_on(0));

    EXPECT_EQ(with_bar(), GetParam().on);
}

// The colour says there which button SET presses.
TEST_P(WhatIsOn, OnlyTheFocusIsBrightInTheViewfinder)
{
    draw(FINDER, GetParam().look | focus_on(2));

    EXPECT_THAT(bright(), ElementsAre(words()[2]));
}

struct Counted {
    const char *name;
    uint32_t look;
    const char *button;
};

class DiagramOfTheProcessor : public QuickRowItems, public WithParamInterface<Counted> {};

INSTANTIATE_TEST_SUITE_P(Is, DiagramOfTheProcessor, Values(Counted{"Histogram", HISTOGRAM, "Histo- gram"}, Counted{"CieDiagram", CIE, "CIE"}),
    CaseName{});

TEST_P(DiagramOfTheProcessor, HasAButtonOfItsOwnOnTheRearScreen)
{
    draw(REAR, QUICK_FIRST | GetParam().look);

    EXPECT_THAT(bright(), ElementsAre(GetParam().button));
}

TEST_P(DiagramOfTheProcessor, BelongsToTheVectorscopeInTheFirstRowOfTheViewfinder)
{
    draw(FINDER, QUICK_FIRST | GetParam().look | focus_on(0));

    EXPECT_THAT(with_bar(), ElementsAre("Vector- scope"));
}

TEST_P(DiagramOfTheProcessor, IsTheOnlyTypeInTheRowOfTheVectorscope)
{
    draw(FINDER, QUICK_VECTOR | GetParam().look | focus_on(0));

    EXPECT_THAT(with_bar(), ElementsAre(GetParam().button));
}

// ---- a ground, where a diagram can lie under the row ----

struct Ground {
    const char *name;
    uint32_t display, look;
    std::vector<Rect> grounds;
};

class GroundOfTheRow : public QuickRowItems, public WithParamInterface<Ground> {};

INSTANTIATE_TEST_SUITE_P(Of, GroundOfTheRow, Values(
    Ground{"BothLines", REAR, QUICK_FIRST | WAVEFORM | LOOK_SOLID, {{488, 422, 73, 54}, {104, 368, 504, 52}, {392, 314, 216, 52}}},
    Ground{"OneLine", REAR, QUICK_VECTOR | VECTORSCOPE | LOOK_SOLID, {{488, 422, 73, 54}, {176, 368, 432, 52}}},
    Ground{"Viewfinder", FINDER, QUICK_FIRST | WAVEFORM | LOOK_SOLID | focus_on(1), {{52, 328, 624, 57}}},
    Ground{"NoRow", REAR, QUICK_CLOSED | WAVEFORM | LOOK_SOLID, {}}, Ground{"RowBesideTheDiagram", REAR, QUICK_FIRST | WAVEFORM, {}}),
    CaseName{});

TEST_P(GroundOfTheRow, CoversAllButtons)
{
    draw(GetParam().display, GetParam().look);

    EXPECT_EQ(grounds, GetParam().grounds);
}

TEST_F(QuickRowItems, ButtonsOnAGroundAreNotTransparent)
{
    draw(REAR, QUICK_VECTOR | VECTORSCOPE | LOOK_SOLID);

    std::vector<uint32_t> colors;
    for (const Button &button : buttons)
        colors.push_back(button.color);
    EXPECT_THAT(colors, ElementsAre(LIVE_BUTTON_SOLID, LIVE_BUTTON_CHOSEN, LIVE_BUTTON_SOLID, LIVE_BUTTON_SOLID, LIVE_BUTTON_SOLID, LIVE_BUTTON_SOLID));
}
