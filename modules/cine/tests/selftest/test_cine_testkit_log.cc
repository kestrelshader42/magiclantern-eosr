// The Cine self-test and Memory Check identify the build in their logs and explain why a log must wait.
// How to run it: README.md
// FROM: door_cine_testkit_log.c cine_crc.c
#include <gtest/gtest.h>
#include <string>

extern "C" {
#include "cine_waveform.h"

char camera_name[] = CINE_CAMERA;
char firmware[] = CINE_FIRMWARE;
char build_version[] = "Release";
char build_id[] = "abcd1234";
}

using testing::TestParamInfo;
using testing::Values;
using testing::WithParamInterface;

enum class Clip { Idle, Running, StartingOrEnding };

class CheckLog : public testing::Test {
public:
    inline static Clip clip;

    void SetUp() override { clip = Clip::Idle; }
};

extern "C" {
int camera_is_recording(void) { return CheckLog::clip == Clip::Running; }
uint32_t cine_camera_is_busy(void) { return CheckLog::clip == Clip::StartingOrEnding; }
}

// The message names the reason the log is still waiting.
TEST_F(CheckLog, LogWaitsForAClipThatRuns)
{
    clip = Clip::Running;

    const char *why = cine_testkit_why_log_waits();

    EXPECT_STREQ(why, "The camera says that a clip is running.");
}

TEST_F(CheckLog, LogWaitsForAClipThatBeginsOrEnds)
{
    clip = Clip::StartingOrEnding;

    const char *why = cine_testkit_why_log_waits();

    EXPECT_STREQ(why, "The camera says that a clip begins or ends.");
}

TEST_F(CheckLog, LogWaitsForTheCard)
{
    const char *why = cine_testkit_why_log_waits();

    EXPECT_STREQ(why, "The card does not take it.");
}

// Zero means there is no saved build. An odd number can never be zero.
TEST_F(CheckLog, BuildNumberIsOdd)
{
    const int number = cine_build_signature();

    EXPECT_EQ(number & 1, 1);
}

// Changing any part of the build must give it a new number.

struct BuildPart {
    const char *name;
    char *text;
};

class BuildNumber : public CheckLog, public WithParamInterface<BuildPart> {};

static std::string part_name(const TestParamInfo<BuildPart> &info) { return info.param.name; }

INSTANTIATE_TEST_SUITE_P(Another, BuildNumber,
    Values(BuildPart{"Version", build_version}, BuildPart{"Commit", build_id},
           BuildPart{"Firmware", firmware}, BuildPart{"Camera", camera_name}), part_name);

TEST_P(BuildNumber, ChangingOneLetterGivesANewBuildNumber)
{
    const int before = cine_build_signature();
    GetParam().text[0] ^= 1;

    const int after = cine_build_signature();

    EXPECT_NE(after, 0);
    EXPECT_NE(after, before);
}
