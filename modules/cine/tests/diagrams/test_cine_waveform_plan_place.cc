// Where a diagram can stand that the user moves: always inside the free part of the picture, in steps that the display can show, and where it was put.
// How to run it: README.md
// FROM: cine_waveform_plan.c cine_crc.c
#include <gmock/gmock.h>
#include <cstdlib>
#include <vector>
#include "case_name.h"

extern "C" {
#include "cine_waveform.h"

// Canon's chip counts the picture as wide as it is.
uint32_t cine_picture_counted_width(uint32_t width, uint32_t) { return width; }
}

using testing::IsEmpty;
using testing::Values;

constexpr uint32_t REAR = 0, FINDER = 1;
constexpr uint16_t PICTURE[][3] = CINE_SIZES;

struct Room {
    uint16_t left, right, top, bottom;
};
constexpr Room ROOMS[] = {CINE_FREE, CINE_FINDER_FREE};

struct Diagram {
    const char *name;
    uint32_t display, choice, moves;
};

class PlaceOfADiagram : public testing::TestWithParam<Diagram> {
protected:
    struct Point {
        int x, y;
        friend void PrintTo(const Point &point, std::ostream *out) { *out << point.x << ", " << point.y; }
    };

    void SetUp() override
    {
        ASSERT_EQ(cine_plan_make(GetParam().choice, PICTURE[0][0], PICTURE[0][1], GetParam().display, &plan), 1u);
        uint32_t size[2];
        cine_plan_size(&plan, size);
        width = static_cast<int>(size[0]);
        height = static_cast<int>(size[1]);
    }
    // The stored number has one byte for x and one for y, in these steps.
    int step() const { return GetParam().display == FINDER ? 8 : 4; }
    Point middle(uint32_t place) const { return {static_cast<int>(place & 0xFF) * step(), static_cast<int>(place >> 8) * step()}; }
    Point corner(uint32_t place) const { return {middle(place).x - width / 2, middle(place).y - height / 2}; }

    // The points, in the picture and around it, at which the diagram does not do what it should
    template <typename Right> std::vector<Point> points_without(Right right)
    {
        std::vector<Point> wrong;
        for (int x = -300; x <= 2000; x += 57)
            for (int y = -300; y <= 1400; y += 41)
                if (!right(cine_plan_position_near(&plan, x, y)))
                    wrong.push_back({x, y});
        return wrong;
    }
    uint32_t move(uint32_t place, uint32_t times, int right, int down) const
    {
        for (uint32_t time = 0; time < times; time++)
            place = cine_plan_position_move(&plan, place, right, down);
        return place;
    }

    struct cine_plan plan = {};
    int width = 0, height = 0;
    const Room room = ROOMS[GetParam().display];
};

constexpr uint32_t TWICE = CINE_CHOICE_MAKE(0, CINE_SIZE_TWICE, 0, 0);
INSTANTIATE_TEST_SUITE_P(OnRearScreen, PlaceOfADiagram, Values(
    Diagram{"Line", REAR, CINE_LINE, CINE_MOVES_WAVEFORM}, Diagram{"Rgb", REAR, CINE_RGB, CINE_MOVES_WAVEFORM},
    Diagram{"LineOfTwiceTheSize", REAR, CINE_LINE | TWICE, CINE_MOVES_WAVEFORM}, Diagram{"Vectorscope", REAR, CINE_VECTOR, CINE_MOVES_VECTOR}),
    CaseName{});
INSTANTIATE_TEST_SUITE_P(InViewfinder, PlaceOfADiagram, Values(
    Diagram{"Line", FINDER, CINE_LINE, CINE_MOVES_FINDER}, Diagram{"Rgb", FINDER, CINE_RGB, CINE_MOVES_FINDER},
    Diagram{"LineOfTwiceTheSize", FINDER, CINE_LINE | TWICE, CINE_MOVES_FINDER},
    Diagram{"Vectorscope", FINDER, CINE_VECTOR, CINE_MOVES_FINDER + CINE_MOVES_VECTOR}), CaseName{});

TEST_P(PlaceOfADiagram, IsKeptForEachDisplayAndKind)
{
    EXPECT_EQ(plan.moves, GetParam().moves);
}

TEST_P(PlaceOfADiagram, IsNeverTheNumberForNoPlace)
{
    EXPECT_THAT(points_without([](uint32_t place) { return place > 0 && place <= 0xFFFF; }), IsEmpty());
}

// A place is rounded to its step.
TEST_P(PlaceOfADiagram, IsInsideTheFreePartOfThePicture)
{
    const auto is_inside = [this](uint32_t place) {
        const Point at = corner(place);
        return at.x >= room.left - 4 && at.x + width <= room.right && at.y + step() >= room.top && at.y + height <= room.bottom + step();
    };

    EXPECT_THAT(points_without(is_inside), IsEmpty());
}

TEST_P(PlaceOfADiagram, StaysTheSameWhenItIsPutThereOnceMore)
{
    const auto stays = [this](uint32_t place) { return cine_plan_position_near(&plan, middle(place).x, middle(place).y) == place; };

    EXPECT_THAT(points_without(stays), IsEmpty());
}

TEST_P(PlaceOfADiagram, HasChangedWhenItIsNotTheUsualOne)
{
    const auto is_noticed = [this](uint32_t place) {
        const Point at = corner(place);
        const bool other = at.x != static_cast<int>(plan.home[0]) || at.y != static_cast<int>(plan.home[1]);
        cine_position[plan.moves] = place;
        return (cine_plan_position_has_changed(&plan) != 0) == other;
    };

    EXPECT_THAT(points_without(is_noticed), IsEmpty());
}

TEST_P(PlaceOfADiagram, IsTheUsualOneWhenNobodyHasMovedIt)
{
    EXPECT_EQ(plan.layer[CINE_LAYER_X], plan.home[0]);
    EXPECT_EQ(cine_plan_position_has_changed(&plan), 0u);
}

TEST_P(PlaceOfADiagram, EndsInTheLowerRightCorner)
{
    const uint32_t place = move(0, 100, 1, 1);

    EXPECT_GT(middle(place).x + width / 2, room.right - 16);
    EXPECT_GT(middle(place).y + height / 2, room.bottom - 16);
    EXPECT_EQ(move(place, 1, 1, 1), place);
}

TEST_P(PlaceOfADiagram, EndsInTheUpperLeftCorner)
{
    const uint32_t place = move(0, 100, -1, -1);

    EXPECT_EQ(middle(place).x, room.left + width / 2);
    EXPECT_EQ(middle(place).y, room.top + height / 2);
}

// The display wants whole steps from the edge of the free part.
class PlaceInViewfinder : public PlaceOfADiagram {};

INSTANTIATE_TEST_SUITE_P(Of, PlaceInViewfinder, Values(
    Diagram{"Line", FINDER, CINE_LINE, 0}, Diagram{"Rgb", FINDER, CINE_RGB, 0}, Diagram{"LineOfTwiceTheSize", FINDER, CINE_LINE | TWICE, 0},
    Diagram{"Vectorscope", FINDER, CINE_VECTOR, 0}), CaseName{});

TEST_P(PlaceInViewfinder, IsAWholeStepFromTheEdge)
{
    const auto is_whole = [this](uint32_t place) { return (corner(place).x - room.left) % 16 == 0 && corner(place).y % 8 == 0; };

    EXPECT_THAT(points_without(is_whole), IsEmpty());
}

class OneStep : public PlaceOfADiagram {};

INSTANTIATE_TEST_SUITE_P(On, OneStep, Values(
    Diagram{"RearScreen", REAR, CINE_LINE, 0}, Diagram{"Viewfinder", FINDER, CINE_LINE, 0}), CaseName{});

TEST_P(OneStep, ToTheSideIsSixteenPoints)
{
    const uint32_t from = move(0, 100, 1, 1), to = move(from, 1, -1, 0);

    EXPECT_EQ(middle(from).x - middle(to).x, 16);
    EXPECT_EQ(middle(from).y, middle(to).y);
}

TEST_P(OneStep, UpIsSixteenPoints)
{
    const uint32_t from = move(0, 100, 1, 1), to = move(from, 1, 0, -1);

    EXPECT_EQ(middle(from).x, middle(to).x);
    EXPECT_EQ(middle(from).y - middle(to).y, 16);
}

class FullscreenDiagram : public PlaceOfADiagram {};

INSTANTIATE_TEST_SUITE_P(On, FullscreenDiagram, Values(
    Diagram{"RearScreen", REAR, CINE_LINE | CINE_CHOICE_MAKE(0, CINE_SIZE_FULL, 0, 0), 0},
    Diagram{"Viewfinder", FINDER, CINE_LINE | CINE_CHOICE_MAKE(0, CINE_SIZE_FULL, 0, 0), 0}), CaseName{});

TEST_P(FullscreenDiagram, HasOnePlace)
{
    EXPECT_EQ(plan.moves, +CINE_MOVES_NOT);
}
