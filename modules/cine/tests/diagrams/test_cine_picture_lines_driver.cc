// A line of a picture in playback: Canon maps our buffer, copies into it, and takes the map back, in this order. A wrong value would stop a real
// camera, so each refusal has a case: what is not called after it, and that the next line is good again.
// How to run it: README.md
// FROM: door_cine_canon_api.c
#include "fake_running_camera.h"
#include "mock_canon_program.h"

using testing::_;
using testing::DoDefault;
using testing::Each;
using testing::InSequence;
using testing::Mock;
using testing::NiceMock;
using testing::Return;
using testing::Values;
using testing::WithParamInterface;

constexpr uint32_t LOW = 0x1000, HIGH = 3, BYTES = 64;  // the line in Canon's memory
constexpr uint32_t USE = 5, CHANNEL = 1, MODE = 2;      // Canon's numbers for copies in memory
constexpr uint32_t BUS = 1;                             // the high word of the buffer's address on the bus

class PictureLine : public CanonsProgramTest {
protected:
    NiceMock<CanonProgram> canon;

    void SetUp() override
    {
        CanonsProgramTest::SetUp();
        canon_program_stands();
        channel_can_be_used(1);
        ON_CALL(canon, copy_channel).WillByDefault(Return(CHANNEL));
        bus_address_has(BUS);
        ON_CALL(canon, copy).WillByDefault([](uint32_t to, uint32_t, uint32_t, uint32_t, uint32_t bytes, uint32_t, uint32_t) {
            memset(&word_at(to), 0x5A, bytes);
            return 0;
        });
    }

    static void channel_can_be_used(uint32_t yes) { test_channels[(CHANNEL * 0x20 + 0x10) / 4] = yes; }
    void bus_address_has(uint32_t high)
    {
        ON_CALL(canon, map_buffer).WillByDefault([high](uint32_t *bus, uint32_t line, uint32_t, uint32_t, uint32_t) {
            bus[0] = line;
            bus[1] = high;
            return 0;
        });
    }
    static uint32_t *copied(uint32_t bytes = BYTES) { return cine_canon.still_line(LOW, HIGH, bytes); }
};

TEST_F(PictureLine, IsCopied)
{
    const uint32_t *const line = copied();

    ASSERT_NE(line, nullptr);
    EXPECT_THAT(std::vector<uint32_t>(line, line + BYTES / 4), Each(0x5A5A5A5Au));
}

TEST_F(PictureLine, IsMappedCopiedAndGivenBack)
{
    const InSequence order;
    EXPECT_CALL(canon, copy_channel(USE));
    EXPECT_CALL(canon, map_buffer(_, _, BYTES, 1, 1));
    EXPECT_CALL(canon, copy(_, BUS, LOW, HIGH, BYTES, CHANNEL, MODE));
    EXPECT_CALL(canon, unmap_buffer(_, BYTES, 1, 1));

    copied();
}

// Nothing else may share a line of the cache with it.
TEST_F(PictureLine, BufferBeginsAtALineOfTheCache) { EXPECT_EQ(number_of(copied()) % 64, 0u); }

TEST_F(PictureLine, BufferIsTakenOnceAndKept)
{
    copied();
    copied();

    EXPECT_EQ(camera.memory_asked, 1);
}

TEST_F(PictureLine, WithoutMemoryItIsAskedForAgainWithTheNextLine)
{
    camera.memory_refused = 1;

    EXPECT_EQ(copied(), nullptr);
    EXPECT_NE(copied(), nullptr);
}

TEST_F(PictureLine, LongerThanTheBufferIsNotCopied)
{
    EXPECT_CALL(canon, map_buffer).Times(1);

    EXPECT_EQ(copied(CINE_STILL_BYTES + 32), nullptr);
    EXPECT_NE(copied(), nullptr);
}

TEST_F(PictureLine, HasNoCopyWhenCanonGivesTheWorkToAnotherChannel)
{
    EXPECT_CALL(canon, copy_channel).WillOnce(Return(2)).WillRepeatedly(Return(CHANNEL));
    EXPECT_CALL(canon, map_buffer).Times(1);

    EXPECT_EQ(copied(), nullptr);
    EXPECT_NE(copied(), nullptr);
}

TEST_F(PictureLine, HasNoCopyWhileTheChannelCannotBeUsed)
{
    EXPECT_CALL(canon, map_buffer).Times(1);

    channel_can_be_used(0);
    EXPECT_EQ(copied(), nullptr);
    channel_can_be_used(1);
    EXPECT_NE(copied(), nullptr);
}

TEST_F(PictureLine, NothingIsGivenBackWhenTheBufferWasNotMapped)
{
    EXPECT_CALL(canon, map_buffer).WillOnce(Return(1)).WillOnce(DoDefault());
    EXPECT_CALL(canon, copy).Times(1);
    EXPECT_CALL(canon, unmap_buffer).Times(1);

    EXPECT_EQ(copied(), nullptr);
    EXPECT_NE(copied(), nullptr);
}

TEST_F(PictureLine, BufferIsGivenBackAfterARefusedCopy)
{
    EXPECT_CALL(canon, copy).WillOnce(Return(1)).WillOnce(Return(0));
    EXPECT_CALL(canon, unmap_buffer).Times(2);

    EXPECT_EQ(copied(), nullptr);
    EXPECT_NE(copied(), nullptr);
}

TEST_F(PictureLine, IsNotUsedWhenTheBufferIsNotTakenBack)
{
    EXPECT_CALL(canon, unmap_buffer).WillOnce(Return(1)).WillOnce(Return(0));

    EXPECT_EQ(copied(), nullptr);
    EXPECT_NE(copied(), nullptr);
}

// The high word of an address on the bus. A memory has 1 to 5.
class GoodAddress : public PictureLine, public WithParamInterface<uint32_t> {};

INSTANTIATE_TEST_SUITE_P(With, GoodAddress, Values(1, 5));

TEST_P(GoodAddress, IsCopiedTo)
{
    bus_address_has(GetParam());

    EXPECT_NE(copied(), nullptr);
}

class WrongAddress : public PictureLine, public WithParamInterface<uint32_t> {};

INSTANTIATE_TEST_SUITE_P(With, WrongAddress, Values(0, 6));

TEST_P(WrongAddress, IsGivenBackWithoutACopyAndTheNextLineIsGood)
{
    bus_address_has(GetParam());
    EXPECT_CALL(canon, copy).Times(0);
    EXPECT_CALL(canon, unmap_buffer).Times(1);
    EXPECT_EQ(copied(), nullptr);
    Mock::VerifyAndClearExpectations(&canon);

    bus_address_has(BUS);

    EXPECT_NE(copied(), nullptr);
}
