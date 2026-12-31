// Numbers that the user sets digit by digit in the Canon-style menu: their text, and one step up or down in a digit.
// How to run it: README.md
// FROM: cine_menu_digits.c
#include "case_name.h"

extern "C" {
#include "cine_menu_digits.h"
}

using testing::Values;
using testing::WithParamInterface;

enum Digit : uint32_t { THOUSANDS, HUNDREDS, TENS, ONES };

// ---- one digit of a number ----

TEST(Digits, AreCountedFromTheThousands)
{
    EXPECT_EQ(cine_video_number_digit(4096, THOUSANDS), 4u);
    EXPECT_EQ(cine_video_number_digit(4096, HUNDREDS), 0u);
    EXPECT_EQ(cine_video_number_digit(4096, TENS), 9u);
    EXPECT_EQ(cine_video_number_digit(4096, ONES), 6u);
}

// ---- the text ----

struct PlainNumber {
    const char *name;
    uint32_t number;
    const char *text;
    uint32_t letters;
};

class PlainText : public testing::TestWithParam<PlainNumber> {};

INSTANTIATE_TEST_SUITE_P(Of, PlainText, Values(
    PlainNumber{"Zero", 0, "0", 1}, PlainNumber{"OneDigit", 7, "7", 1}, PlainNumber{"ZeroAtTheEnd", 540, "540", 3},
    PlainNumber{"ZeroInTheMiddle", 1080, "1080", 4}, PlainNumber{"FourNines", 9999, "9999", 4}), CaseName{});

TEST_P(PlainText, HasNoZerosInFront)
{
    char text[CINE_DIGITS + 1];

    EXPECT_EQ(cine_video_number_text(GetParam().number, text), GetParam().letters);
    EXPECT_STREQ(text, GetParam().text);
}

struct SignedNumber {
    const char *name;
    int32_t number;
    uint32_t point;
    const char *text;
    uint32_t letters;
};

class NumberText : public testing::TestWithParam<SignedNumber> {};

INSTANTIATE_TEST_SUITE_P(Of, NumberText, Values(
    SignedNumber{"Zero", 0, 0, "0", 1}, SignedNumber{"Positive", 1024, 0, "1024", 4},
    SignedNumber{"Negative", -120, 0, "-120", 4}, SignedNumber{"LongestNegative", -1024, 0, "-1024", 5},
    SignedNumber{"Ratio", 239, 1, "2.39", 4}, SignedNumber{"SmallestRatio", 1, 1, "0.01", 4},
    SignedNumber{"RatioFromTenOn", 1000, 1, "10.00", 5},
    SignedNumber{"LongestOfAll", -9999, 1, "-99.99", 6}), CaseName{});

TEST_P(NumberText, HasItsSignAndItsPoint)
{
    char text[CINE_NUMBER_BYTES];

    EXPECT_EQ(cine_video_number_words(GetParam().number, GetParam().point, text), GetParam().letters);
    EXPECT_STREQ(text, GetParam().text);
}

// ---- one step ----

constexpr cine_number LINES = {.lowest = 0, .highest = 1079, .step = 1, .point = 0};
constexpr cine_number EVEN_LINES = {.lowest = 0, .highest = 2158, .step = 2, .point = 0};
constexpr cine_number PLACES = {.lowest = -500, .highest = 500, .step = 1, .point = 0};

struct Step {
    const char *name;
    cine_number range;
    int32_t from;
    uint32_t digit;
    int32_t to;
};

class StepUp : public testing::TestWithParam<Step> {};
class StepDown : public testing::TestWithParam<Step> {};

INSTANTIATE_TEST_SUITE_P(Goes, StepUp, Values(
    Step{"OneMore", LINES, 540, ONES, 541}, Step{"IntoTheDigitBefore", LINES, 199, ONES, 200},
    Step{"HundredMore", LINES, 540, HUNDREDS, 640}, Step{"TwoMoreWithEvenLines", EVEN_LINES, 540, ONES, 542},
    Step{"TenMoreWithEvenLines", EVEN_LINES, 540, TENS, 550}, Step{"TowardsZero", PLACES, -157, TENS, -147},
    Step{"OverZero", PLACES, -5, TENS, 5}), CaseName{});
INSTANTIATE_TEST_SUITE_P(EndsAtTheHighest, StepUp, Values(
    Step{"FromTheThousands", LINES, 540, THOUSANDS, 1079}, Step{"FromTheHundreds", LINES, 999, HUNDREDS, 1079},
    Step{"FromTheNumberBeforeIt", LINES, 1078, ONES, 1079},
    Step{"FromBetweenEvenLines", EVEN_LINES, 2157, ONES, 2158}), CaseName{});
INSTANTIATE_TEST_SUITE_P(Stays, StepUp, Values(
    Step{"WithTheHighestThousand", LINES, 1040, THOUSANDS, 1040},
    Step{"WithTheHighestHundred", LINES, 1000, HUNDREDS, 1000},
    Step{"WithTheHighestNumber", LINES, 1079, ONES, 1079}), CaseName{});

TEST_P(StepUp, AddsToThisDigit)
{
    EXPECT_EQ(cine_video_number_step(&GetParam().range, GetParam().from, GetParam().digit, 1), GetParam().to);
}

INSTANTIATE_TEST_SUITE_P(Goes, StepDown, Values(
    Step{"OneLess", LINES, 540, ONES, 539}, Step{"IntoTheDigitBefore", LINES, 200, ONES, 199},
    Step{"ThousandLess", LINES, 1040, THOUSANDS, 40}, Step{"HundredLess", LINES, 100, HUNDREDS, 0},
    Step{"TwoLessWithEvenLines", EVEN_LINES, 540, ONES, 538}, Step{"AwayFromZero", PLACES, -157, HUNDREDS, -257},
    Step{"UnderZero", PLACES, 5, ONES, 4}), CaseName{});
INSTANTIATE_TEST_SUITE_P(EndsAtTheLowest, StepDown, Values(
    Step{"FromTheHundreds", PLACES, -457, HUNDREDS, -500},
    Step{"FromBetweenEvenLines", EVEN_LINES, 1, ONES, 0}), CaseName{});
INSTANTIATE_TEST_SUITE_P(Stays, StepDown, Values(
    Step{"WithoutAThousand", LINES, 540, THOUSANDS, 540}, Step{"WithoutAHundred", LINES, 95, HUNDREDS, 95},
    Step{"WithTheLowestNumber", LINES, 0, ONES, 0},
    Step{"WithTheLowestNegativeNumber", PLACES, -500, ONES, -500}), CaseName{});

TEST_P(StepDown, TakesFromThisDigit)
{
    EXPECT_EQ(cine_video_number_step(&GetParam().range, GetParam().from, GetParam().digit, 0), GetParam().to);
}
