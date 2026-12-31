// The page on which a number is typed digit by digit: keys, dials and fingers, the arrows, OK and Cancel, for the line
// of Select Line and for the numbers of the markers.
// How to run it: README.md
// FROM: cine_menu.c cine_menu_form.c cine_menu_rows.c cine_menu_settings.c cine_menu_digits.c cine_menu_number.c
// FROM: cine_menu_number_form.c cine_dialog.c cine_dialog_table.c cine_dialog_items.c cine_markers_plan.c
// FROM: cine_waveform_plan.c fake_canon_dialog.c fake_canon_menu.c
#include "canon_menu_test.h"
#include "case_name.h"

extern "C" {
#include "cine_menu_number.h"
}

using testing::Values;
using testing::WithParamInterface;

// What Canon's functions say about a finger, and the look of the patch behind an arrow
constexpr uint32_t FINGER = 1;                                    // "b" of an event that comes from a finger
enum : uint32_t { NOTHING = 0, TAPPED = 1, TAKES_FOCUS = 2 };     // on a digit or a button
enum : uint32_t { PRESSED = 1, LET_GO = 4, HELD = 6 };            // on an arrow
constexpr uint32_t DARK = 0, USUAL = 1;

constexpr uint32_t THIRD_DIGIT = NUMBER_DIGIT + 2, FOURTH_DIGIT = NUMBER_DIGIT_4;

class NumberTest : public CanonMenuTest {
protected:
    static uint32_t digit(uint32_t item) { return canon_number(canon_top()->dialog, item, 0x000C2400); }
    // The four digits as one number.
    static uint32_t shown()
    {
        return 1000 * digit(NUMBER_DIGIT) + 100 * digit(NUMBER_DIGIT + 1) + 10 * digit(THIRD_DIGIT) +
               digit(FOURTH_DIGIT);
    }
    static std::string line_of_text(uint32_t item) { return canon_text(canon_top()->dialog, item, 0x0B); }
    static uint32_t focus() { return canon_top()->focus; }

    static void keys(const std::vector<uint32_t> &events)
    {
        for (uint32_t event : events)
            EXPECT_EQ(canon_event(event, 0, 0), USED);
    }
};

// ---- the line of Select Line. It is 540, and the first digit has the focus ----

class SelectLinePage : public NumberTest {
protected:
    void SetUp() override
    {
        NumberTest::SetUp();
        settings[CINE_SET_WAVEFORM_TYPE] = CINE_TYPE_ONE_LINE;
        open_menu();
        open({"Waveform Settings", "Select Line"});
    }
};

TEST_F(SelectLinePage, OpensWithTheLineInUse)
{
    EXPECT_EQ(page_now(), CINE_PAGE_NUMBER);
    EXPECT_STREQ(canon_title(), "Select Line");
    EXPECT_TRUE(canon_top()->shown);
    EXPECT_EQ(shown(), 540u);
    EXPECT_EQ(focus(), NUMBER_DIGIT);
}

TEST_F(SelectLinePage, SaysWhichLinesThereAre)
{
    EXPECT_EQ(line_of_text(NUMBER_RANGE), "Available Range : 0~1079");
    EXPECT_EQ(line_of_text(NUMBER_SIGN), "");
}

// Canon does not let the first digit go above it.
TEST_F(SelectLinePage, FirstDigitIsOneAtMost)
{
    EXPECT_EQ(canon_number(canon_top()->dialog, NUMBER_DIGIT, 0x000C2300), 1u);
}

TEST_F(SelectLinePage, HasAFrameForEachPlaceOfTheFocus)
{
    EXPECT_EQ(canon_top()->frames_many, 6u);
}

struct Key {
    const char *name;
    uint32_t event;
    uint32_t number, focus;          // afterwards
};

class KeyOnThirdDigit : public SelectLinePage, public WithParamInterface<Key> {};

INSTANTIATE_TEST_SUITE_P(Up, KeyOnThirdDigit, Values(
    Key{"CrossKey", KEY_UP, 550, THIRD_DIGIT}, Key{"Joystick", 0x815, 550, THIRD_DIGIT},
    Key{"OtherButton", 0x826, 550, THIRD_DIGIT}, Key{"MainDial", MAIN_DIAL_RIGHT, 550, THIRD_DIGIT},
    Key{"TopDial", TOP_DIAL_RIGHT, 550, THIRD_DIGIT}, Key{"RearDial", REAR_DIAL_RIGHT, 550, THIRD_DIGIT}),
    CaseName{});
INSTANTIATE_TEST_SUITE_P(Down, KeyOnThirdDigit, Values(
    Key{"CrossKey", KEY_DOWN, 530, THIRD_DIGIT}, Key{"Joystick", 0x817, 530, THIRD_DIGIT},
    Key{"OtherButton", 0x82A, 530, THIRD_DIGIT}, Key{"MainDial", MAIN_DIAL_LEFT, 530, THIRD_DIGIT},
    Key{"TopDial", TOP_DIAL_LEFT, 530, THIRD_DIGIT}, Key{"RearDial", 0x81D, 530, THIRD_DIGIT}), CaseName{});
INSTANTIATE_TEST_SUITE_P(Right, KeyOnThirdDigit, Values(
    Key{"CrossKey", KEY_RIGHT, 540, FOURTH_DIGIT}, Key{"Joystick", 0x819, 540, FOURTH_DIGIT},
    Key{"OtherButton", 0x828, 540, FOURTH_DIGIT}, Key{"Set", KEY_SET, 540, FOURTH_DIGIT},
    Key{"JoystickPressed", 0x816, 540, FOURTH_DIGIT}), CaseName{});
INSTANTIATE_TEST_SUITE_P(Left, KeyOnThirdDigit, Values(
    Key{"CrossKey", KEY_LEFT, 540, NUMBER_DIGIT + 1}, Key{"Joystick", 0x813, 540, NUMBER_DIGIT + 1},
    Key{"OtherButton", 0x82C, 540, NUMBER_DIGIT + 1}), CaseName{});

TEST_P(KeyOnThirdDigit, ChangesTheDigitOrMovesTheFocus)
{
    keys({KEY_RIGHT, KEY_RIGHT});

    keys({GetParam().event});

    EXPECT_EQ(shown(), GetParam().number);
    EXPECT_EQ(focus(), GetParam().focus);
}

TEST_F(SelectLinePage, OtherKeysAreForCanon)
{
    EXPECT_EQ(canon_event(0x830, 0, 0), FOR_CANON);

    EXPECT_EQ(page_now(), CINE_PAGE_NUMBER);
}

TEST_F(SelectLinePage, NumberAboveTheHighestBecomesTheHighest)
{
    keys({KEY_UP});

    EXPECT_EQ(shown(), 1079u);
}

TEST_F(SelectLinePage, DigitThatIsZeroDoesNotGoDown)
{
    keys({KEY_DOWN});

    EXPECT_EQ(shown(), 540u);
}

// From left to right: four digits, OK, Cancel, and around.
class SelectLineButtons : public SelectLinePage {
protected:
    static void go_to_ok() { keys({KEY_RIGHT, KEY_RIGHT, KEY_RIGHT, KEY_RIGHT}); }
    static void go_to_cancel() { keys({KEY_LEFT}); }
};

TEST_F(SelectLineButtons, StandBehindTheDigits)
{
    go_to_ok();
    EXPECT_EQ(focus(), NUMBER_OK);

    keys({KEY_RIGHT});
    EXPECT_EQ(focus(), NUMBER_CANCEL);

    keys({KEY_RIGHT});
    EXPECT_EQ(focus(), NUMBER_DIGIT);
}

TEST_F(SelectLineButtons, CancelIsLeftOfTheFirstDigitToo)
{
    go_to_cancel();

    EXPECT_EQ(focus(), NUMBER_CANCEL);
}

TEST_F(SelectLineButtons, HaveNoDigitToChange)
{
    go_to_ok();

    keys({KEY_UP});

    EXPECT_EQ(shown(), 540u);
    EXPECT_EQ(focus(), NUMBER_OK);
}

TEST_F(SelectLineButtons, DialMovesTheFocusThere)
{
    go_to_ok();

    keys({MAIN_DIAL_RIGHT});
    EXPECT_EQ(focus(), NUMBER_CANCEL);

    keys({MAIN_DIAL_LEFT});
    EXPECT_EQ(focus(), NUMBER_OK);
}

TEST_F(SelectLineButtons, OkKeepsTheNumber)
{
    keys({KEY_UP});
    go_to_ok();

    keys({KEY_SET});

    EXPECT_EQ(page_now(), CINE_PAGE_WAVEFORM);
    EXPECT_EQ(value_of("Select Line"), "1079");
    EXPECT_EQ(cine_line_read(), 1079u);
}

TEST_F(SelectLineButtons, OkWithTheJoystickPressedKeepsTheNumber)
{
    keys({KEY_UP});
    go_to_ok();

    keys({0x816});

    EXPECT_EQ(page_now(), CINE_PAGE_WAVEFORM);
    EXPECT_EQ(cine_line_read(), 1079u);
}

TEST_F(SelectLineButtons, CancelLeavesTheOldNumber)
{
    keys({KEY_UP});
    go_to_cancel();

    keys({KEY_SET});

    EXPECT_EQ(page_now(), CINE_PAGE_WAVEFORM);
    EXPECT_EQ(cine_line_read(), 540u);
}

TEST_F(SelectLineButtons, KeyMenuLeavesTheOldNumber)
{
    keys({KEY_UP});

    canon_back();

    EXPECT_EQ(page_now(), CINE_PAGE_WAVEFORM);
    EXPECT_EQ(cine_line_read(), 540u);
}

// Canon can send SET as the number of the item with the focus.
TEST_F(SelectLineButtons, OkAsAnItemKeepsTheNumber)
{
    keys({KEY_UP, NUMBER_OK});

    EXPECT_EQ(page_now(), CINE_PAGE_WAVEFORM);
    EXPECT_EQ(cine_line_read(), 1079u);
}

TEST_F(SelectLineButtons, CancelAsAnItemLeavesTheOldNumber)
{
    keys({KEY_UP, NUMBER_CANCEL});

    EXPECT_EQ(page_now(), CINE_PAGE_WAVEFORM);
    EXPECT_EQ(cine_line_read(), 540u);
}

TEST_F(SelectLineButtons, DigitAsAnItemLeavesThePageOpen)
{
    keys({NUMBER_FIELD});

    EXPECT_EQ(page_now(), CINE_PAGE_NUMBER);
}

// So the place in the settings file stays exact.
TEST_F(SelectLineButtons, OkWithoutAChangeTouchesNoSetting)
{
    canon_back();
    others[CINE_OTHER_LINE] = -5;
    press("Select Line");
    EXPECT_EQ(shown(), 540u);

    keys({NUMBER_OK});

    EXPECT_EQ(others[CINE_OTHER_LINE], -5);
}

// ---- the arrows above and below the digit with the focus ----

struct Arrow {
    const char *name;
    std::vector<uint32_t> way;
    int x;
};

class ArrowsAtDigit : public SelectLinePage, public WithParamInterface<Arrow> {};

INSTANTIATE_TEST_SUITE_P(Number, ArrowsAtDigit, Values(
    Arrow{"One", {}, 235}, Arrow{"Two", {KEY_RIGHT}, 309}, Arrow{"Three", {KEY_RIGHT, KEY_RIGHT}, 383},
    Arrow{"Four", {KEY_RIGHT, KEY_RIGHT, KEY_RIGHT}, 457}), CaseName{});

TEST_P(ArrowsAtDigit, StandAboveAndBelowIt)
{
    keys(GetParam().way);

    EXPECT_TRUE(canon_item(NUMBER_UP_ARROW)->visible);
    EXPECT_EQ(canon_item(NUMBER_UP_ARROW)->x, GetParam().x);
    EXPECT_EQ(canon_item(NUMBER_UP_ARROW)->y, 159);
    EXPECT_EQ(canon_item(NUMBER_DOWN_ARROW)->x, GetParam().x);
    EXPECT_EQ(canon_item(NUMBER_DOWN_ARROW)->y, 307);
}

TEST_F(SelectLineButtons, HaveNoArrows)
{
    go_to_ok();

    EXPECT_FALSE(canon_item(NUMBER_UP_ARROW)->visible);
    EXPECT_FALSE(canon_item(NUMBER_DOWN_ARROW)->visible);
    EXPECT_FALSE(canon_item(NUMBER_UP_FIELD)->visible);
    EXPECT_FALSE(canon_item(NUMBER_DOWN_FIELD)->visible);
}

// ---- fingers ----

class FingerOnNumber : public SelectLinePage {
protected:
    static uint32_t finger(uint32_t item, uint32_t canon_says)
    {
        canon.finger = canon_says;
        return canon_event(item, 1, FINGER);
    }
};

TEST_F(FingerOnNumber, HasFieldsForDigitsArrowsAndButtons)
{
    EXPECT_EQ(canon_top()->dialog->touch_kinds, 1u << 16 | 1u << 9 | 1u);
    EXPECT_EQ(canon_top()->dialog->touch_fields, 8u);
    EXPECT_TRUE(canon_item(NUMBER_FIELD)->visible);
    EXPECT_TRUE(canon_item(NUMBER_UP_FIELD)->visible);
}

TEST_F(FingerOnNumber, TakesTheFocusToItsDigit)
{
    finger(NUMBER_FIELD + 2, TAKES_FOCUS);
    EXPECT_EQ(focus(), THIRD_DIGIT);

    finger(NUMBER_FIELD_4, TAKES_FOCUS);
    EXPECT_EQ(focus(), FOURTH_DIGIT);
}

TEST_F(FingerOnNumber, LeavesTheFocusWhenCanonSaysNothing)
{
    finger(NUMBER_FIELD + 2, NOTHING);

    EXPECT_EQ(focus(), NUMBER_DIGIT);
}

struct ArrowTouch {
    const char *name;
    uint32_t item, patch, canon_says;
    uint32_t number, look;           // afterwards
};

class FingerOnArrow : public FingerOnNumber, public WithParamInterface<ArrowTouch> {};

INSTANTIATE_TEST_SUITE_P(Up, FingerOnArrow, Values(
    ArrowTouch{"Pressed", NUMBER_UP_FIELD, NUMBER_UP_PATCH, PRESSED, 541, DARK},
    ArrowTouch{"Held", NUMBER_UP_FIELD, NUMBER_UP_PATCH, HELD, 541, USUAL},
    ArrowTouch{"LetGo", NUMBER_UP_FIELD, NUMBER_UP_PATCH, LET_GO, 540, USUAL},
    ArrowTouch{"Nothing", NUMBER_UP_FIELD, NUMBER_UP_PATCH, NOTHING, 540, USUAL}), CaseName{});
INSTANTIATE_TEST_SUITE_P(Down, FingerOnArrow, Values(
    ArrowTouch{"Pressed", NUMBER_DOWN_FIELD, NUMBER_DOWN_PATCH, PRESSED, 539, DARK},
    ArrowTouch{"Held", NUMBER_DOWN_FIELD, NUMBER_DOWN_PATCH, HELD, 539, USUAL},
    ArrowTouch{"LetGo", NUMBER_DOWN_FIELD, NUMBER_DOWN_PATCH, LET_GO, 540, USUAL}), CaseName{});

TEST_P(FingerOnArrow, ChangesTheDigitWithTheFocus)
{
    finger(NUMBER_FIELD_4, TAKES_FOCUS);

    EXPECT_EQ(finger(GetParam().item, GetParam().canon_says), USED);

    EXPECT_EQ(shown(), GetParam().number);
    EXPECT_EQ(canon_item(GetParam().patch)->look, GetParam().look);
}

TEST_F(FingerOnNumber, ArrowIsAsUsualAgainAfterTheFinger)
{
    finger(NUMBER_UP_FIELD, PRESSED);

    finger(NUMBER_UP_FIELD, LET_GO);

    EXPECT_EQ(canon_item(NUMBER_UP_PATCH)->look, USUAL);
}

TEST_F(FingerOnNumber, ArrowThatIsHeldGoesOnFromStepToStep)
{
    finger(NUMBER_FIELD_4, TAKES_FOCUS);
    finger(NUMBER_UP_FIELD, PRESSED);

    finger(NUMBER_UP_FIELD, HELD);
    finger(NUMBER_UP_FIELD, HELD);

    EXPECT_EQ(shown(), 543u);
}

TEST_F(FingerOnNumber, TapOnOkKeepsTheNumber)
{
    keys({KEY_UP});

    finger(NUMBER_OK, TAPPED);

    EXPECT_EQ(page_now(), CINE_PAGE_WAVEFORM);
    EXPECT_EQ(cine_line_read(), 1079u);
}

TEST_F(FingerOnNumber, TapOnCancelLeavesTheOldNumber)
{
    keys({KEY_UP});

    finger(NUMBER_CANCEL, TAPPED);

    EXPECT_EQ(page_now(), CINE_PAGE_WAVEFORM);
    EXPECT_EQ(cine_line_read(), 540u);
}

TEST_F(FingerOnNumber, FingerThatIsOnlyOnOkLeavesThePageOpen)
{
    finger(NUMBER_OK, TAKES_FOCUS);

    EXPECT_EQ(page_now(), CINE_PAGE_NUMBER);
}

class NumberWithoutTouch : public FingerOnNumber {
protected:
    void SetUp() override
    {
        FingerOnNumber::SetUp();
        canon_back();
        canon.touch = 0;
        press("Select Line");
    }
};

TEST_F(NumberWithoutTouch, ShowsOnlyThePicturesOfTheArrows)
{
    EXPECT_EQ(canon_top()->dialog->touch_fields, 0u);
    EXPECT_FALSE(canon_item(NUMBER_FIELD)->visible);
    EXPECT_FALSE(canon_item(NUMBER_UP_FIELD)->visible);
    EXPECT_FALSE(canon_item(NUMBER_UP_PATCH)->visible);
    EXPECT_TRUE(canon_item(NUMBER_UP_ARROW)->visible);
    EXPECT_TRUE(canon_item(NUMBER_DOWN_ARROW)->visible);
}

TEST_F(NumberWithoutTouch, HasTheArrowsNearerToTheDigit)
{
    EXPECT_EQ(canon_item(NUMBER_UP_ARROW)->y, 184);
    EXPECT_EQ(canon_item(NUMBER_DOWN_ARROW)->y, 282);
}

TEST_F(NumberWithoutTouch, FingerThatComesAllTheSameDoesNothing)
{
    EXPECT_EQ(finger(NUMBER_UP_FIELD, PRESSED), USED);
    EXPECT_EQ(finger(NUMBER_FIELD + 2, TAKES_FOCUS), USED);
    EXPECT_EQ(finger(NUMBER_OK, TAPPED), USED);

    EXPECT_EQ(page_now(), CINE_PAGE_NUMBER);
    EXPECT_EQ(shown(), 540u);
    EXPECT_EQ(focus(), NUMBER_DIGIT);
}

TEST_F(SelectLinePage, LateKeyForAPageThatIsGoneIsForCanon)
{
    const cine_menu_event gone = canon_top()->event;
    canon_back();

    EXPECT_EQ(gone(KEY_UP, 0, 0), FOR_CANON);

    EXPECT_EQ(cine_line_read(), 540u);
}

// ---- the numbers of the markers ----

struct MarkerNumber {
    const char *name;
    Way way;
    const char *row;
    int size_by, place_by;           // how a user marker is given
    const char *range, *sign;
    uint32_t shown;                  // when the page opens
    std::vector<uint32_t> keys;
    const char *sign_after, *value;  // then, and in the row after OK
    uint32_t user, setting;          // where the page Cine keeps it
    int kept;
};

class MarkerNumberPage : public NumberTest, public WithParamInterface<MarkerNumber> {
protected:
    int &kept = marker_numbers[GetParam().user][GetParam().setting];

    // Everything that a number needs is chosen, for all three markers.
    void SetUp() override
    {
        NumberTest::SetUp();
        settings[CINE_SET_MARKER_ASPECT] = MARKER_RED;
        settings[CINE_SET_MARKER_RATIO] = MARKER_CUSTOM;
        for (uint32_t list : {0, 1, 2}) {
            settings[list * CINE_SET_OF_USER + CINE_SET_USER_SIZE] = GetParam().size_by;
            settings[list * CINE_SET_OF_USER + CINE_SET_USER_PLACE] = GetParam().place_by;
            settings[list * CINE_SET_OF_USER + CINE_SET_USER_RATIO] = MARKER_CUSTOM;
        }
        open_menu();
        open(GetParam().way);
        press(GetParam().row);
    }
};

static const std::vector<uint32_t> LAST_UP = {KEY_LEFT, KEY_LEFT, KEY_LEFT, KEY_UP};
static const std::vector<uint32_t> SECOND_UP = {KEY_RIGHT, KEY_UP}, SECOND_DOWN = {KEY_RIGHT, KEY_DOWN};
static const Way FRAMES = {EXTENDED, "Markers", "Frames and Masks"};
static Way user_page(const char *marker, const char *page)
{
    Way way = {EXTENDED, "Markers", "User Markers", marker};
    if (page)
        way.push_back(page);
    return way;
}

constexpr char HUNDREDTHS[] = "Available Range : 0.01~9.99";
INSTANTIATE_TEST_SUITE_P(AspectMarker, MarkerNumberPage, Values(
    MarkerNumber{"Wide", FRAMES, "Custom Ratio W", 0, 0, HUNDREDTHS, ".", 100, SECOND_UP, ".", "2.00",
        MARKER_USERS, MARKERS_WIDE, 200},
    MarkerNumber{"High", FRAMES, "Custom Ratio H", 0, 0, HUNDREDTHS, ".", 100, LAST_UP, ".", "1.01",
        MARKER_USERS, MARKERS_HIGH, 101}), CaseName{});
INSTANTIATE_TEST_SUITE_P(FirstMarker, MarkerNumberPage, Values(
    MarkerNumber{"Width", user_page("User Marker 1", "Size"), "Width", MARKER_PIXEL, 0,
        "Available Range : 2~2048", "", 100, LAST_UP, "", "102", 0, MARKER_WIDTH, 102},
    MarkerNumber{"Height", user_page("User Marker 1", "Size"), "Height", MARKER_PIXEL, 0,
        "Available Range : 2~1080", "", 100, LAST_UP, "", "102", 0, MARKER_HEIGHT, 102},
    MarkerNumber{"Magnification", user_page("User Marker 1", "Size"), "Magnification", MARKER_AREA_MAGNIFIED, 0,
        "Available Range : 50~150", "", 95, LAST_UP, "", "96", 0, MARKER_MAGNIFICATION, 96},
    MarkerNumber{"RatioWide", user_page("User Marker 1", nullptr), "Custom Ratio W", MARKER_AREA_RATIO, 0,
        HUNDREDTHS, ".", 100, SECOND_UP, ".", "2.00", 0, MARKER_WIDE, 200},
    MarkerNumber{"CenterX", user_page("User Marker 1", "Position"), "Horizontal", 0, MARKER_CENTER,
        "Available Range : -1024~1024", "", 0, SECOND_DOWN, "-", "-100", 0, MARKER_X, -100},
    MarkerNumber{"CenterY", user_page("User Marker 1", "Position"), "Vertical", 0, MARKER_CENTER,
        "Available Range : -540~540", "", 0, SECOND_UP, "", "100", 0, MARKER_Y, 100},
    MarkerNumber{"Left", user_page("User Marker 1", "Position"), "Horizontal", 0, MARKER_UPPER_LEFT,
        "Available Range : 0~2048", "", 0, SECOND_UP, "", "100", 0, MARKER_LEFT, 100},
    MarkerNumber{"Top", user_page("User Marker 1", "Position"), "Vertical", 0, MARKER_UPPER_LEFT,
        "Available Range : 0~1080", "", 0, SECOND_UP, "", "100", 0, MARKER_TOP, 100}), CaseName{});
INSTANTIATE_TEST_SUITE_P(SecondMarker, MarkerNumberPage, Values(
    MarkerNumber{"Width", user_page("User Marker 2", "Size"), "Width", MARKER_PIXEL, 0,
        "Available Range : 2~2048", "", 100, LAST_UP, "", "102", 1, MARKER_WIDTH, 102},
    MarkerNumber{"CenterX", user_page("User Marker 2", "Position"), "Horizontal", 0, MARKER_CENTER,
        "Available Range : -1024~1024", "", 0, SECOND_DOWN, "-", "-100", 1, MARKER_X, -100},
    MarkerNumber{"Left", user_page("User Marker 2", "Position"), "Horizontal", 0, MARKER_UPPER_LEFT,
        "Available Range : 0~2048", "", 0, SECOND_UP, "", "100", 1, MARKER_LEFT, 100}), CaseName{});
INSTANTIATE_TEST_SUITE_P(ThirdMarker, MarkerNumberPage, Values(
    MarkerNumber{"Width", user_page("User Marker 3", "Size"), "Width", MARKER_PIXEL, 0,
        "Available Range : 2~2048", "", 1000, LAST_UP, "", "1002", 2, MARKER_WIDTH, 1002},
    MarkerNumber{"CenterX", user_page("User Marker 3", "Position"), "Horizontal", 0, MARKER_CENTER,
        "Available Range : -1024~1024", "", 0, SECOND_DOWN, "-", "-100", 2, MARKER_X, -100},
    MarkerNumber{"Left", user_page("User Marker 3", "Position"), "Horizontal", 0, MARKER_UPPER_LEFT,
        "Available Range : 0~2048", "", 0, SECOND_UP, "", "100", 2, MARKER_LEFT, 100}), CaseName{});

TEST_P(MarkerNumberPage, OpensWithItsNameAndItsRange)
{
    EXPECT_EQ(page_now(), CINE_PAGE_NUMBER);
    EXPECT_STREQ(canon_title(), GetParam().row);
    EXPECT_EQ(line_of_text(NUMBER_RANGE), GetParam().range);
    EXPECT_EQ(shown(), GetParam().shown);
    EXPECT_EQ(line_of_text(NUMBER_SIGN), GetParam().sign);
}

TEST_P(MarkerNumberPage, ShowsTheSignOfTheNewNumber)
{
    keys(GetParam().keys);

    EXPECT_EQ(line_of_text(NUMBER_SIGN), GetParam().sign_after);
}

TEST_P(MarkerNumberPage, OkKeepsTheNumberOfThisMarkerOnly)
{
    keys(GetParam().keys);

    keys({NUMBER_OK});

    EXPECT_EQ(value_of(GetParam().row), GetParam().value);
    EXPECT_EQ(kept, GetParam().kept);
    EXPECT_EQ(cine_settings_changes, 1u);
}

TEST_P(MarkerNumberPage, CancelLeavesTheOldNumber)
{
    const int before = kept;
    keys(GetParam().keys);

    keys({NUMBER_CANCEL});

    EXPECT_EQ(kept, before);
}

struct SignPlace {
    const char *name;
    Way way;
    const char *row;
    int x;
};

class SignOfNumber : public NumberTest, public WithParamInterface<SignPlace> {};

INSTANTIATE_TEST_SUITE_P(Is, SignOfNumber, Values(
    SignPlace{"MinusBeforeTheDigits", user_page("User Marker 1", "Position"), "Horizontal", 200},
    SignPlace{"PointBetweenTheDigits", FRAMES, "Custom Ratio W", 348}), CaseName{});

TEST_P(SignOfNumber, StandsAtItsPlace)
{
    settings[CINE_SET_MARKER_ASPECT] = MARKER_RED;
    settings[CINE_SET_MARKER_RATIO] = MARKER_CUSTOM;
    open_menu();
    open(GetParam().way);

    press(GetParam().row);

    EXPECT_EQ(canon_item(NUMBER_SIGN)->x, GetParam().x);
    EXPECT_EQ(canon_item(NUMBER_SIGN)->y, 220);
}
