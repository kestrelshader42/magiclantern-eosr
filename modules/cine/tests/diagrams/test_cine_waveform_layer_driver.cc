// The layer of the display on which every diagram stands: its colors, a new map, and off. Canon can refuse the first two. Then the diagram
// must not count as shown.
// How to run it: README.md
// FROM: cine_waveform_layer_driver.c cine_waveform_plan.c cine_waveform_open_driver.c cine_waveform_program.c cine_waveform.c cine_crc.c
#include "mock_waveform_unit.h"

extern "C" {
const struct cine_canon cine_canon = canon_with_the_unit();
struct cine_waveform_state cine_waveform_state;
struct cine_drawn cine_drawn;
}

using testing::_;
using testing::DoAll;
using testing::InSequence;
using testing::Return;
using testing::SaveArg;
using testing::StrictMock;

constexpr uint32_t REAR = 0, FINDER = 1;
constexpr uint32_t LAYER = 0x20;
constexpr uint32_t US = 0x3E6;  // our number among those who hide a layer

class Layer : public testing::Test {
protected:
    StrictMock<WaveformUnit> unit;
    struct cine_plan plan = {};

    void SetUp() override { ASSERT_EQ(cine_plan_make(CINE_CHOICE_MAKE(CINE_LINE, 0, 0, 0), WIDTH, HEIGHT, FINDER, &plan), 1u); }
};

TEST_F(Layer, IsPreparedWithTheColorsAndTheOpacityOfThePlan)
{
    EXPECT_CALL(unit, colour(plan.colour)).WillOnce(Return(0));
    EXPECT_CALL(unit, opacity(FINDER, 153)).WillOnce(Return(0));

    EXPECT_EQ(cine_layer_prepare(FINDER, &plan), 0u);
}

TEST_F(Layer, RefusedColorsAreSaid)
{
    EXPECT_CALL(unit, colour(_)).WillOnce(Return(1));

    EXPECT_NE(cine_layer_prepare(FINDER, &plan), 0u);
}

TEST_F(Layer, RefusedOpacityIsSaid)
{
    EXPECT_CALL(unit, colour(_)).WillOnce(Return(0));
    EXPECT_CALL(unit, opacity(_, _)).WillOnce(Return(1));

    EXPECT_NE(cine_layer_prepare(FINDER, &plan), 0u);
}

TEST_F(Layer, GetsTheAddressOfTheMap)
{
    EXPECT_CALL(unit, show(plan.layer)).WillOnce(Return(0));

    EXPECT_EQ(cine_layer_show(&plan, 2), 0u);

    EXPECT_EQ(plan.layer[CINE_LAYER_LOW], CINE_MAPS + 2u * 0x1E000);
    EXPECT_EQ(plan.layer[CINE_LAYER_HIGH], 2u);
    EXPECT_EQ(cine_waveform_state.last[FINDER], 2u);
}

TEST_F(Layer, StandsWhereTheUserHasMovedIt)
{
    cine_position[CINE_MOVES_FINDER + CINE_MOVES_WAVEFORM] = cine_plan_position_near(&plan, 640, 400);
    uint32_t to[2];
    cine_plan_corner(&plan, to);
    EXPECT_CALL(unit, show(_)).WillOnce(Return(0));

    cine_layer_show(&plan, 0);

    EXPECT_NE(to[0], plan.home[0]);
    EXPECT_EQ(plan.layer[CINE_LAYER_X], to[0]);
    EXPECT_EQ(plan.layer[CINE_LAYER_Y], to[1]);
}

// The other way round the old map is seen for a moment.
TEST_F(Layer, IsSeenAgainOnlyAfterItsNewMap)
{
    cine_waveform_state.hidden[FINDER] = 1;
    InSequence order;
    EXPECT_CALL(unit, show(_)).WillOnce(Return(0));
    EXPECT_CALL(unit, unhide(FINDER, US, LAYER));

    cine_layer_show(&plan, 1);

    EXPECT_EQ(cine_waveform_state.hidden[FINDER], 0u);
}

TEST_F(Layer, StaysHiddenWhenCanonRefusesTheMap)
{
    cine_waveform_state.hidden[FINDER] = 1;
    cine_waveform_state.last[FINDER] = 3;
    EXPECT_CALL(unit, show(_)).WillOnce(Return(1));

    EXPECT_EQ(cine_layer_show(&plan, 1), 1u);

    EXPECT_EQ(cine_waveform_state.hidden[FINDER], 1u);
    EXPECT_EQ(cine_waveform_state.last[FINDER], 3u);
}

TEST_F(Layer, IsHiddenOnItsDisplayOnly)
{
    EXPECT_CALL(unit, hide(REAR, US, LAYER));

    cine_layer_hide(REAR);

    EXPECT_EQ(cine_waveform_state.hidden[REAR], 1u);
    EXPECT_EQ(cine_waveform_state.hidden[FINDER], 0u);
}

// The unit writes 512 cells of 10 bits in 128 lines.
class MapInTheRing : public Layer, public testing::WithParamInterface<uint32_t> {};

INSTANTIATE_TEST_SUITE_P(Number, MapInTheRing, testing::Range(1u, uint32_t{CINE_MAPS_MANY}));

TEST_P(MapInTheRing, BeginsBehindTheOneBeforeIt)
{
    uint32_t before = 0, address = 0;
    EXPECT_CALL(unit, map(_)).WillOnce(DoAll(SaveArg<0>(&before), Return(nullptr))).WillOnce(DoAll(SaveArg<0>(&address), Return(nullptr)));

    cine_map_address(GetParam() - 1);
    cine_map_address(GetParam());

    EXPECT_GE(address, before + 512 * 128 * 10 / 8);
}
