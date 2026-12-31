// This camera has already run the unit that writes the maps. A check is optional,
// but a new change still stops the unit until power off.
// How to run it: README.md
// FROM: door_cine_memory_proven.c door_cine_testkit_log.c cine_crc.c
#include "fake_memory_camera.h"

using ProvenMemory = MemoryCheck;

// Maps may be written without a check, even after a change of build.
TEST_F(ProvenMemory, NoCheckIsNeededBeforeTheFirstMap)
{
    EXPECT_EQ(cine_memory_why_not(), CINE_FINE);
    EXPECT_STREQ(cine_memory_state_text(), "not needed");
}

TEST_F(ProvenMemory, AnotherBuildDoesNotAskAgain)
{
    ASSERT_EQ(check(), nullptr);
    power_off_and_on();

    build_id[0] = '2';

    EXPECT_NE(cine_unchanged_build, cine_build_signature());
    EXPECT_EQ(cine_memory_why_not(), CINE_FINE);
    EXPECT_STREQ(cine_memory_state_text(), "not needed");
}

// The unit may have written a map since a check that never finished.
TEST_F(ProvenMemory, RetryCountsFromTheStartAfterAnUnfinishedCheck)
{
    user.never_opens(CLIP);
    user.ends_check_after_prompt(CLIP, 5000);
    ASSERT_STREQ(check(), "No clip was seen.");
    ASSERT_TRUE(user.stopped);
    ASSERT_EQ(user.prompts.size(), 3u);
    // Word 777 is in block zero. Its words were all the same, so one more block now holds data.
    memory.words[777] ^= 1;
    user.stays(CLIP, 7000);

    const char *why = check();

    EXPECT_EQ(why, nullptr);
    EXPECT_EQ(user.prompts.size(), 3u);
    EXPECT_EQ(cine_memory.holds, block_count / 2 + 1);
    EXPECT_EQ(cine_memory.changed, 0u);
    EXPECT_EQ(cine_memory.state, CINE_MEMORY_NO_CHANGE);
    EXPECT_STREQ(cine_memory_state_text(), "no change seen");
}

// A change seen during the check still belongs to Canon.
TEST_F(ProvenMemory, AChangeStopsMapsEvenOnProvenMemory)
{
    memory.flip_after(2000, 777);

    const char *why = check();

    EXPECT_STREQ(why, "Memory IN USE by the camera. Send the log.");
    EXPECT_EQ(cine_memory.state, CINE_MEMORY_USED);
    EXPECT_EQ(cine_memory_why_not(), CINE_MEMORY_TAKEN);
    EXPECT_STREQ(cine_memory_state_text(), "in use");
}

TEST_F(ProvenMemory, RetryKeepsTheEvidenceOfUse)
{
    memory.flip_after(2000, 777);
    ASSERT_STREQ(check(), "Memory IN USE by the camera. Send the log.");
    const uint32_t looks = cine_memory.looks;

    const char *why = check();

    EXPECT_STREQ(why, "Memory IN USE by the camera. Send the log.");
    EXPECT_EQ(cine_memory.looks, looks);
    EXPECT_THAT(user.prompts, testing::IsEmpty());
    EXPECT_EQ(cine_memory_why_not(), CINE_MEMORY_TAKEN);
}
