// Before the unit writes its first map, Memory Check watches for writes by Canon.
// These tests cover the visits it needs, what stops the maps and what the log tells the user.
// How to run it: README.md
// FROM: door_cine_memory.c door_cine_testkit_log.c cine_crc.c
#include "fake_memory_camera.h"
#include <cstring>
#include <sstream>

#include "case_name.h"

using testing::ElementsAreArray;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Range;
using testing::TestParamInfo;
using testing::Values;
using testing::WithParamInterface;

static std::string blocks_with_data()
{
    return std::to_string(block_count / 2) + " of " + std::to_string(block_count) + " blocks hold something\n";
}

static std::string written_range(uint32_t first, uint32_t count = 1)
{
    std::ostringstream line;
    line << "written by the camera: " << std::hex << addresses[0] + first * block_bytes
         << " to " << addresses[0] + (first + count) * block_bytes << '\n';
    return line.str();
}

static const char *const prompts[] = {
    "Canon's menu opens: connect with Wi-Fi there, then come back here",
    "Playback. Please do not touch",
    "A short clip. Please do not touch"
};

// A new port needs one complete check before the unit can write a map.
TEST_F(MemoryCheck, NoMapIsWrittenBeforeTheCheck)
{
    EXPECT_EQ(cine_memory_why_not(), CINE_MEMORY_NOT_SEEN);
    EXPECT_STREQ(cine_memory_state_text(), "not done yet");
}

TEST_F(MemoryCheck, NoChangeSeenNeedsWifiPlaybackAndClip)
{
    const char *why = check();

    EXPECT_EQ(why, nullptr);
    EXPECT_EQ(cine_memory.state, CINE_MEMORY_NO_CHANGE);
    EXPECT_EQ(cine_memory.changed, 0u);
    EXPECT_THAT(user.prompts, ElementsAreArray(prompts));
}

TEST_F(MemoryCheck, NoChangeSeenLetsMapsBeWritten)
{
    check();

    EXPECT_EQ(cine_memory_why_not(), CINE_FINE);
    EXPECT_STREQ(cine_memory_state_text(), "no change seen");
    EXPECT_NE(cine_unchanged_build, 0);
    EXPECT_EQ(cine_unchanged_build, cine_build_signature());
}

// A simple sum would miss two top bits changing together.
TEST_F(MemoryCheck, TwoNeighbouringWordsThatChangeTogetherStopTheMaps)
{
    memory.flip_after(9000, 5000, 0x80000000u);
    memory.flip_after(9000, 5001, 0x80000000u);

    const char *why = check();

    EXPECT_STREQ(why, "Memory IN USE by the camera. Send the log.");
    EXPECT_EQ(cine_memory.changed, 1u);
    EXPECT_EQ(cine_memory_why_not(), CINE_MEMORY_TAKEN);
    EXPECT_STREQ(cine_memory_state_text(), "in use");
}

// A complete check reads the whole range and tells the user what was there.
TEST_F(MemoryCheck, LogSaysHowManyBlocksAlreadyHeldData)
{
    check();

    EXPECT_EQ(cine_memory.holds, block_count / 2);
    EXPECT_THAT(camera.log, HasSubstr("memory: NO CHANGE SEEN"));
    EXPECT_THAT(camera.log, HasSubstr(blocks_with_data()));
}

TEST_F(MemoryCheck, ReadsTheWholeRangeInBlocksOfEightKilobytes)
{
    check();

    EXPECT_EQ(memory.reads.size(), block_count);
}

TEST_F(MemoryCheck, AllThreeInstructionsFitOnTheScreen)
{
    check();

    ASSERT_EQ(user.prompts.size(), 3u);
    EXPECT_THAT(user.prompts, testing::Each(testing::SizeIs(testing::Lt(80u))));
}

// A single changed bit anywhere in the camera's range stops the maps.
class MemoryBlock : public MemoryCheck, public WithParamInterface<uint32_t> {};

static std::string block_name(const TestParamInfo<uint32_t> &info)
{
    return "Block" + std::to_string(info.param);
}

INSTANTIATE_TEST_SUITE_P(Every, MemoryBlock, Range(0u, block_count), block_name);

TEST_P(MemoryBlock, OneChangedBitInAnyBlockIsInUse)
{
    const uint32_t block = GetParam();
    const uint32_t word = block * 37 % block_words;
    memory.flip_after(500, block * block_words + word, 0x10);

    const char *why = check();

    EXPECT_STREQ(why, "Memory IN USE by the camera. Send the log.");
    EXPECT_EQ(cine_memory.state, CINE_MEMORY_USED);
    EXPECT_EQ(cine_memory.changed, 1u);
    EXPECT_THAT(camera.log, HasSubstr(written_range(block)));
}

// The last block is checked throughout the visits, whatever it held at the start.
struct Moment {
    const char *name;
    int ms;
    BlockContents contents;
};

class TimeOfChange : public MemoryCheck, public WithParamInterface<Moment> {};

INSTANTIATE_TEST_SUITE_P(LastBlock, TimeOfChange,
    Values(Moment{"Early", 2000, BlockContents::SameWords},
           Moment{"Middle", 14000, BlockContents::DifferentWords},
           Moment{"Late", 26000, BlockContents::SameWords}), CaseName{});

TEST_P(TimeOfChange, OneChangedBitAtAnyTimeIsInUse)
{
    const uint32_t last = block_count - 1;
    memory.fill_block(last, GetParam().contents);
    memory.flip_after(GetParam().ms, last * block_words + 777, 0x10);

    const char *why = check();

    EXPECT_STREQ(why, "Memory IN USE by the camera. Send the log.");
    EXPECT_EQ(cine_memory.state, CINE_MEMORY_USED);
    EXPECT_EQ(cine_memory.changed, 1u);
    EXPECT_THAT(camera.log, HasSubstr(written_range(last)));
}

// Canon may write its last words when the clip is already on the card.
TEST_F(MemoryCheck, ChangeAfterTheLastVisitIsInUse)
{
    const uint32_t last = block_count - 1;
    camera.after_visit = [&](int visit) { memory.words[last * block_words] ^= visit == CLIP; };

    const char *why = check();

    EXPECT_STREQ(why, "Memory IN USE by the camera. Send the log.");
    EXPECT_THAT(camera.log, HasSubstr(written_range(last)));
}

// The check remembers where Canon wrote, even across a second attempt.
TEST_F(MemoryCheck, InUseStaysUntilPowerOff)
{
    memory.flip_after(2000, 777);
    ASSERT_STREQ(check(), "Memory IN USE by the camera. Send the log.");

    const char *why = check();

    EXPECT_STREQ(why, "Memory IN USE by the camera. Send the log.");
    EXPECT_THAT(user.prompts, IsEmpty());
    EXPECT_EQ(cine_memory.state, CINE_MEMORY_USED);
    EXPECT_THAT(camera.log, HasSubstr(written_range(0)));
}

TEST_F(MemoryCheck, NeighbouringBlocksAreOneRangeInTheLog)
{
    memory.flip_after(2000, 31 * block_words);
    memory.flip_after(2000, 32 * block_words);
    memory.flip_after(2000, 34 * block_words);

    const char *why = check();

    EXPECT_STREQ(why, "Memory IN USE by the camera. Send the log.");
    EXPECT_EQ(cine_memory.changed, 3u);
    EXPECT_THAT(camera.log, HasSubstr(written_range(31, 2)));
    EXPECT_THAT(camera.log, HasSubstr(written_range(34)));
}

// The log must wait for live view and for Canon to finish writing the clip.
struct CanonWrite {
    const char *name;
    Ask visit;
    int ms_from_start;
};

class CanonWritesDuringCheck : public MemoryCheck, public WithParamInterface<CanonWrite> {
protected:
    void plan_change()
    {
        cine_unchanged_build = cine_build_signature();
        user.stays(CLIP, 7000);
        camera.change_bit_at(GetParam().visit, GetParam().ms_from_start);
    }
};

INSTANTIATE_TEST_SUITE_P(PlaybackAndClip, CanonWritesDuringCheck,
    Values(CanonWrite{"AsPlaybackOpens", PLAYBACK, 0},
           CanonWrite{"DuringPlayback", PLAYBACK, 3000},
           CanonWrite{"AsPlaybackEnds", PLAYBACK, 6900},
           CanonWrite{"BeforeRecording", CLIP, -1500},
           CanonWrite{"AsRecordingStarts", CLIP, 0},
           CanonWrite{"HalfASecondIntoClip", CLIP, 500},
           CanonWrite{"ThreeSecondsIntoClip", CLIP, 3000},
           CanonWrite{"JustBeforeRecordingStops", CLIP, 6900},
           CanonWrite{"AsFileStartsClosing", CLIP, 7000},
           CanonWrite{"WhileFileIsClosing", CLIP, 7800},
           CanonWrite{"JustBeforeFileCloses", CLIP, 8400}), CaseName{});

TEST_P(CanonWritesDuringCheck, InUseWaitsForLiveViewAndAClosedFile)
{
    plan_change();

    const char *why = check();

    EXPECT_STREQ(why, "Memory IN USE by the camera. Send the log.");
    EXPECT_EQ(camera.activity, NOTHING);
    EXPECT_FALSE(camera.closing_file);
}

TEST_P(CanonWritesDuringCheck, InUseClearsTheResultFromAnEarlierStart)
{
    plan_change();

    const char *why = check();

    EXPECT_STREQ(why, "Memory IN USE by the camera. Send the log.");
    EXPECT_EQ(cine_unchanged_build, 0);
}

// Each visit must be long enough in one piece, with the task there to see it.
struct Visit {
    const char *name;
    Ask visit;
    const char *missing;
    size_t prompt_count;
    int limit_ms;
    int total_ms;
    int gap_starts_ms;
    int short_ms;
};

class MemoryCheckVisit : public MemoryCheck, public WithParamInterface<Visit> {
protected:
    void expect_unknown(const char *why)
    {
        EXPECT_STREQ(why, GetParam().missing);
        EXPECT_EQ(cine_memory.state, CINE_MEMORY_UNKNOWN);
        EXPECT_THAT(user.prompts, ElementsAreArray(prompts, GetParam().prompt_count));
        EXPECT_THAT(camera.log, HasSubstr("memory: not known"));
    }

    void expect_user_stop(const char *why)
    {
        expect_unknown(why);
        EXPECT_TRUE(user.stopped);
    }

    void interrupt_visit()
    {
        user.stays(GetParam().visit, GetParam().total_ms);
        clock.miss(GetParam().visit, GetParam().gap_starts_ms, 600);
    }
};

// The uninterrupted times needed are 5000, 2000 and 3000 ms. Neither half alone is enough.
INSTANTIATE_TEST_SUITE_P(Each, MemoryCheckVisit,
    // Name, visit, message if missing, prompts, timeout (ms), total visit (ms), start of gap (ms), too short a visit (ms).
    Values(Visit{"WifiMenu", WIFI_MENU, "No Canon menu for Wi-Fi was seen.", 1, 300000, 7500, 3750, 4800},
           Visit{"Playback", PLAYBACK, "No playback was seen.", 2, 120000, 3000, 1500, 1800},
           Visit{"Clip", CLIP, "No clip was seen.", 3, 120000, 4500, 2250, 2800}), CaseName{});

// The check gives up by itself after 5 minutes for Wi-Fi and 2 minutes for playback or a clip.
TEST_P(MemoryCheckVisit, MissingVisitLeavesTheResultUnknown)
{
    user.never_opens(GetParam().visit);
    // Skip the idle part of the wait, keeping the normal polls around the deadline.
    clock.miss(GetParam().visit, 0, GetParam().limit_ms - 10000);

    const char *why = check();

    expect_unknown(why);
    EXPECT_FALSE(user.stopped);
    // The first poll past the limit takes one more 100 ms sleep before asking whether the user stopped.
    EXPECT_EQ(user.waited_ms, GetParam().limit_ms + 200);
}

// Allow time for the next prompt to appear if the check wrongly accepted a visit.
TEST_P(MemoryCheckVisit, ShortVisitDoesNotCount)
{
    user.stays(GetParam().visit, GetParam().short_ms);
    user.ends_check_after_prompt(GetParam().visit, 12000);

    const char *why = check();

    expect_user_stop(why);
}

TEST_P(MemoryCheckVisit, SeveralShortVisitsDoNotAddUp)
{
    user.comes_and_goes(GetParam().visit);
    user.ends_check_after_prompt(GetParam().visit, 12000);

    const char *why = check();

    expect_user_stop(why);
}

TEST_P(MemoryCheckVisit, TimeThatNobodyHasSeenDoesNotCount)
{
    clock.miss(GetParam().visit, 0, 6700);
    user.ends_check_after_prompt(GetParam().visit, 12000);

    const char *why = check();

    expect_user_stop(why);
}

TEST_P(MemoryCheckVisit, HalvesOfAnInterruptedVisitDoNotAddUp)
{
    interrupt_visit();
    user.ends_check_after_prompt(GetParam().visit, 12000);

    const char *why = check();

    expect_user_stop(why);
}

// A missed visit can be made up in a new check without switching the camera off.
TEST_P(MemoryCheckVisit, RetryAfterAMissingVisitSucceeds)
{
    user.never_opens(GetParam().visit);
    user.ends_check_after_prompt(GetParam().visit, 6000);
    expect_user_stop(check());
    user.stays(GetParam().visit, 7000);

    const char *why = check();

    EXPECT_EQ(why, nullptr);
    EXPECT_THAT(user.prompts, ElementsAreArray(prompts));
    EXPECT_EQ(cine_memory.state, CINE_MEMORY_NO_CHANGE);
}

TEST_P(MemoryCheckVisit, RetryAfterAShortVisitSucceeds)
{
    user.stays(GetParam().visit, GetParam().short_ms);
    user.ends_check_after_prompt(GetParam().visit, 12000);
    expect_user_stop(check());
    user.stays(GetParam().visit, 7000);

    const char *why = check();

    EXPECT_EQ(why, nullptr);
    EXPECT_THAT(user.prompts, ElementsAreArray(prompts));
    EXPECT_EQ(cine_memory.state, CINE_MEMORY_NO_CHANGE);
}

TEST_P(MemoryCheckVisit, RetryAfterAnInterruptedVisitSucceeds)
{
    interrupt_visit();
    user.ends_check_after_prompt(GetParam().visit, 12000);
    expect_user_stop(check());
    user.stays(GetParam().visit, 7000);

    const char *why = check();

    EXPECT_EQ(why, nullptr);
    EXPECT_THAT(user.prompts, ElementsAreArray(prompts));
    EXPECT_EQ(cine_memory.state, CINE_MEMORY_NO_CHANGE);
    EXPECT_THAT(camera.log, HasSubstr("NO CHANGE SEEN"));
}

// On an unproven camera the unit could not have written a map between attempts.
TEST_F(MemoryCheck, ChangeBetweenTwoChecksIsInUse)
{
    user.never_opens(CLIP);
    user.ends_check_after_prompt(CLIP, 5000);
    ASSERT_STREQ(check(), "No clip was seen.");
    ASSERT_TRUE(user.stopped);
    ASSERT_THAT(user.prompts, ElementsAreArray(prompts));
    memory.words[777] ^= 1;
    user.stays(CLIP, 7000);

    const char *why = check();

    EXPECT_STREQ(why, "Memory IN USE by the camera. Send the log.");
    EXPECT_THAT(user.prompts, IsEmpty());
    EXPECT_EQ(cine_memory.state, CINE_MEMORY_USED);
}

// The Wi-Fi visit counts only in Canon's own menu.
TEST_F(MemoryCheck, MagicLanternsOwnMenuDoesNotCountAsCanons)
{
    camera.own_menu = true;
    user.ends_check_after_prompt(WIFI_MENU, 12000);

    const char *why = check();

    EXPECT_STREQ(why, "No Canon menu for Wi-Fi was seen.");
    EXPECT_TRUE(user.stopped);
    EXPECT_THAT(user.prompts, ElementsAreArray(prompts, 1));
    EXPECT_EQ(cine_memory.state, CINE_MEMORY_UNKNOWN);
}

TEST_F(MemoryCheck, StoppingDuringTheMenuLeavesTheResultUnknown)
{
    user.ends_check_after_prompt(WIFI_MENU, 5000);

    const char *why = check();

    EXPECT_STREQ(why, "No Canon menu for Wi-Fi was seen.");
    EXPECT_TRUE(user.stopped);
    EXPECT_THAT(user.prompts, ElementsAreArray(prompts, 1));
    EXPECT_EQ(cine_memory.state, CINE_MEMORY_UNKNOWN);
}

// Canon's menu alone says nothing about Wi-Fi: only the user knows whether it was connected.
TEST_F(MemoryCheck, WithoutConfirmationWifiDoesNotCount)
{
    user.wifi_connected = false;

    const char *why = check();

    EXPECT_STREQ(why, "Wi-Fi was not connected.");
    EXPECT_EQ(user.questions, 1);
    EXPECT_THAT(user.prompts, ElementsAreArray(prompts, 1));
    EXPECT_EQ(cine_memory.state, CINE_MEMORY_UNKNOWN);
    EXPECT_EQ(cine_unchanged_build, 0);
    EXPECT_EQ(cine_memory_why_not(), CINE_MEMORY_NOT_SEEN);
}

TEST_F(MemoryCheck, WifiConfirmationLetsTheNextCheckFinish)
{
    user.wifi_connected = false;
    ASSERT_STREQ(check(), "Wi-Fi was not connected.");
    user.wifi_connected = true;

    const char *why = check();

    EXPECT_EQ(why, nullptr);
    EXPECT_EQ(user.questions, 4);
    EXPECT_EQ(cine_memory.state, CINE_MEMORY_NO_CHANGE);
}

// A second check in the same start can use the result immediately.
TEST_F(MemoryCheck, NoChangeSeenIsNotAskedAgainInThisStart)
{
    ASSERT_EQ(check(), nullptr);
    const uint32_t looks = cine_memory.looks;

    const char *why = check();

    EXPECT_EQ(why, nullptr);
    EXPECT_THAT(user.prompts, IsEmpty());
    EXPECT_EQ(cine_memory.looks, looks);
    EXPECT_THAT(camera.log, HasSubstr("before in this start"));
    EXPECT_THAT(camera.log, HasSubstr(blocks_with_data()));
}

// The page saves the result for this build on this camera and firmware.
TEST_F(MemoryCheck, NoChangeSeenIsKeptAfterPowerOff)
{
    ASSERT_EQ(check(), nullptr);

    power_off_and_on();

    EXPECT_EQ(cine_memory_why_not(), CINE_FINE);
}

struct BuildField {
    const char *name;
    char *value;

    void toggle_last_letter() const { value[std::strlen(value) - 1] ^= 1; }
};

class ChangedBuild : public MemoryCheck, public WithParamInterface<BuildField> {};

INSTANTIATE_TEST_SUITE_P(Another, ChangedBuild,
    Values(BuildField{"Version", build_version}, BuildField{"Commit", build_id},
           BuildField{"Firmware", firmware}, BuildField{"Camera", camera_name}), CaseName{});

TEST_P(ChangedBuild, OtherBuildAsksAgain)
{
    cine_unchanged_build = cine_build_signature();

    GetParam().toggle_last_letter();

    EXPECT_EQ(cine_memory_why_not(), CINE_MEMORY_NOT_SEEN);
}

TEST_P(ChangedBuild, ReturningToTheOriginalBuildRestoresTheResult)
{
    cine_unchanged_build = cine_build_signature();
    GetParam().toggle_last_letter();
    ASSERT_EQ(cine_memory_why_not(), CINE_MEMORY_NOT_SEEN);

    GetParam().toggle_last_letter();

    EXPECT_EQ(cine_memory_why_not(), CINE_FINE);
}

struct OldSetting {
    const char *name;
    int value;
};

class SavedSetting : public MemoryCheck, public WithParamInterface<OldSetting> {};

INSTANTIATE_TEST_SUITE_P(OlderImage, SavedSetting,
    Values(OldSetting{"MinusOne", -1}, OldSetting{"Zero", 0}, OldSetting{"One", 1}), CaseName{});

TEST_P(SavedSetting, SettingFromAnOlderImageAsksAgain)
{
    cine_unchanged_build = GetParam().value;

    const auto why = cine_memory_why_not();

    EXPECT_EQ(why, CINE_MEMORY_NOT_SEEN);
}
