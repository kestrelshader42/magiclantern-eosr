// The log of the Memory Check and of the Cine self-tests: lines in memory first, one file on the card later. The card belongs to
// a clip while it runs, so the log may have to wait, and it may never stop the camera.
// How to run it: README.md
// FROM: door_cine_testkit_card.c
#include "fake_testkit_camera.h"

using testing::ElementsAre;
using testing::IsEmpty;
using testing::Values;

constexpr int LOG_ROOM = 24575;  // bytes: 24 KB with one for the end

class CheckLog : public CheckTest {
protected:
    void SetUp() override { ASSERT_EQ(cine_testkit_log_begin("LOG.TXT"), 1); }

    static void note_letters(int count)
    {
        for (int i = 0; i < count; i++)
            cine_testkit_log_write("%s", "x");
    }

    // The task looks after a waiting log five times in a second.
    void steps_for(int seconds)
    {
        for (int i = 0; i < 5 * seconds; i++)
        {
            clock.sleep(200);
            cine_testkit_log_tick();
        }
    }

    void end_with_a_log_that_waits()
    {
        cine_testkit_log_write("kept\n");
        camera.busy = true;
        cine_testkit_log_end();
        ASSERT_EQ(card.tries, 0);
    }

    void end_with_a_card_that_refuses()
    {
        cine_testkit_log_write("kept\n");
        card.refuses = true;
        cine_testkit_log_end();
        card.tries = 0;
    }
};

// ---- lines ----

TEST_F(CheckLog, LinesStandInTheFileOneAfterTheOther)
{
    cine_testkit_log_write("line %d\n", 1);
    cine_testkit_log_write("line %d\n", 2);

    EXPECT_EQ(cine_testkit_log_save(), 1);

    EXPECT_EQ(card.text("LOG.TXT"), "line 1\nline 2\n");
}

TEST_F(CheckLog, NextLogBeginsEmpty)
{
    cine_testkit_log_write("of the last test\n");

    cine_testkit_log_begin("NEXT.TXT");
    cine_testkit_log_write("new\n");
    cine_testkit_log_save();

    EXPECT_EQ(card.text("NEXT.TXT"), "new\n");
}

TEST_F(CheckLog, FullLogEndsAtItsPlace)
{
    note_letters(LOG_ROOM + 100);

    cine_testkit_log_save();

    EXPECT_EQ(card.text("LOG.TXT"), std::string(LOG_ROOM, 'x'));
}

TEST_F(CheckTest, WithoutMemoryThereIsNoLog)
{
    camera.memory_none = true;

    EXPECT_EQ(cine_testkit_log_begin("LOG.TXT"), 0);
    cine_testkit_log_write("goes nowhere\n");
}

// ---- the card ----

class CheckLogTrouble : public CheckLog, public testing::WithParamInterface<Situation> {};

INSTANTIATE_TEST_SUITE_P(With, CheckLogTrouble, Values(
    Situation{"AClip", [](CheckCamera &) { RECORDING = 1; }},
    Situation{"AClipThatIsWritten", [](CheckCamera &camera) { camera.busy = true; }},
    Situation{"ALockedCard", [](CheckCamera &camera) { camera.card.refuses = true; }},
    Situation{"AFullCard", [](CheckCamera &camera) { camera.card.takes_half = true; }},
    Situation{"AFileWithoutItsEnd", [](CheckCamera &camera) { camera.card.loses_the_end = true; }}), CaseName{});

TEST_P(CheckLogTrouble, SaveSaysThatItIsNotOnTheCard)
{
    cine_testkit_log_write("line\n");
    GetParam().comes(camera);

    EXPECT_EQ(cine_testkit_log_save(), 0);
}

TEST_F(CheckLog, NothingIsWrittenDuringAClip)
{
    RECORDING = 1;

    cine_testkit_log_save();

    EXPECT_EQ(card.tries, 0);
}

// ---- the end of a test ----

TEST_F(CheckLog, EndSaves)
{
    cine_testkit_log_write("line\n");

    cine_testkit_log_end();

    EXPECT_EQ(card.text("LOG.TXT"), "line\n");
}

TEST_F(CheckLog, SavedLogGivesItsMemoryBack)
{
    cine_testkit_log_end();

    cine_testkit_log_free();

    EXPECT_EQ(camera.memory_pieces, 0);
}

TEST_F(CheckLog, WaitingLogKeepsItsMemory)
{
    end_with_a_log_that_waits();

    cine_testkit_log_free();

    EXPECT_EQ(camera.memory_pieces, 1);
}

TEST_F(CheckLog, SavedLogIsNotSavedAgain)
{
    cine_testkit_log_end();
    card.tries = 0;

    steps_for(5);

    EXPECT_EQ(card.tries, 0);
}

TEST_F(CheckLog, WaitingLogFollowsTheClip)
{
    end_with_a_log_that_waits();

    camera.busy = false;
    steps_for(2);

    EXPECT_EQ(card.text("LOG.TXT"), "kept\n");
    EXPECT_EQ(camera.memory_pieces, 0);
}

// Canon's word for a clip can be wrong and stay so.
TEST_F(CheckLog, WaitsForAClipHoweverLongItRuns)
{
    end_with_a_log_that_waits();

    steps_for(3600);

    EXPECT_EQ(card.tries, 0);
    EXPECT_THAT(camera.notices, IsEmpty());
    EXPECT_EQ(camera.memory_pieces, 1);
}

TEST_F(CheckLog, RefusingCardIsTriedOnceInASecond)
{
    end_with_a_card_that_refuses();

    steps_for(10);

    EXPECT_EQ(card.tries, 10);
}

TEST_F(CheckLog, NineteenRefusalsAreNotTheEnd)
{
    end_with_a_card_that_refuses();

    steps_for(19);
    card.refuses = false;
    steps_for(1);

    EXPECT_EQ(card.text("LOG.TXT"), "kept\n");
    EXPECT_THAT(camera.notices, IsEmpty());
}

TEST_F(CheckLog, TwentiethRefusalIsTheEndAndTheUserHearsIt)
{
    end_with_a_card_that_refuses();

    steps_for(60);

    EXPECT_EQ(card.tries, 20);
    EXPECT_THAT(camera.notices, ElementsAre("The card took no log."));
    EXPECT_EQ(camera.memory_pieces, 0);
}

TEST_F(CheckLog, ClipThatBeginsDuringATryIsNoRefusal)
{
    end_with_a_card_that_refuses();
    steps_for(19);

    card.during_try = [] { RECORDING = 1; };
    steps_for(1);

    EXPECT_THAT(camera.notices, IsEmpty());
    EXPECT_EQ(camera.memory_pieces, 1);
}

TEST_F(CheckLog, PhotoThatIsWrittenDuringATryIsNoRefusal)
{
    end_with_a_card_that_refuses();
    steps_for(19);

    card.during_try = [this] { camera.busy = true; };
    steps_for(1);

    EXPECT_THAT(camera.notices, IsEmpty());
    EXPECT_EQ(camera.memory_pieces, 1);
}

TEST_F(CheckLog, RefusalsOfTheLastLogDoNotCountForTheNext)
{
    end_with_a_card_that_refuses();
    steps_for(19);
    card.refuses = false;
    steps_for(1);

    cine_testkit_log_begin("NEXT.TXT");
    end_with_a_card_that_refuses();
    steps_for(19);

    EXPECT_THAT(camera.notices, IsEmpty());
    EXPECT_EQ(camera.memory_pieces, 1);
}

// ---- the next test ----

TEST_F(CheckLog, NextTestMayBeginWhenNoLogWaits)
{
    cine_testkit_log_end();

    EXPECT_EQ(cine_testkit_log_finish_last(), 1);
}

TEST_F(CheckLog, NextTestHasToWaitForTheLastLogAndTheUserHearsWhy)
{
    end_with_a_log_that_waits();

    EXPECT_EQ(cine_testkit_log_finish_last(), 0);

    EXPECT_THAT(camera.notices, ElementsAre("The last log is not saved yet.\nA clip is written."));
}

TEST_F(CheckLog, NextTestSavesTheLastLogFirst)
{
    end_with_a_log_that_waits();
    camera.busy = false;

    EXPECT_EQ(cine_testkit_log_finish_last(), 1);

    EXPECT_EQ(card.text("LOG.TXT"), "kept\n");
}
