// The table cine_canon, through which the tools of the module reach Canon's functions: each entry has to lead to the function of its name, with the
// values as they are. And the few entries that are our own functions: a word, a picture, memory, one of Canon's timers.
// How to run it: README.md
// FROM: door_cine_canon_api.c
#include "case_name.h"
#include "fake_running_camera.h"
#include "mock_canon_program.h"

using testing::Return;
using testing::StrictMock;
using testing::Values;
using testing::WithParamInterface;

class CanonsTable : public CanonsProgramTest {
protected:
    StrictMock<CanonProgram> canon;

    void SetUp() override
    {
        CanonsProgramTest::SetUp();
        canon_program_stands();
    }
};

static const uint32_t WORDS[4] = {};
static void done(uint32_t) {}

// ---- entries that only tell Canon something ----

struct Order {
    const char *name;
    void (*expect)(CanonProgram &canon);
    void (*use)();
};
class CanonsOrder : public CanonsTable, public WithParamInterface<Order> {};

INSTANTIATE_TEST_SUITE_P(Of, CanonsOrder, Values(
    Order{"ToCore", [](CanonProgram &canon) { EXPECT_CALL(canon, to_core(1)); }, [] { cine_canon.to_core(1); }},
    Order{"OnDone", [](CanonProgram &canon) { EXPECT_CALL(canon, on_done(done, 5)); }, [] { cine_canon.on_done(done, 5); }},
    Order{"Area", [](CanonProgram &canon) { EXPECT_CALL(canon, area(WORDS)); }, [] { cine_canon.area(WORDS); }},
    Order{"Levels", [](CanonProgram &canon) { EXPECT_CALL(canon, levels(WORDS)); }, [] { cine_canon.levels(WORDS); }},
    Order{"Matrix", [](CanonProgram &canon) { EXPECT_CALL(canon, matrix(2, WORDS)); }, [] { cine_canon.matrix(2, WORDS); }},
    Order{"Spot", [](CanonProgram &canon) { EXPECT_CALL(canon, spot(0x100, WORDS)); }, [] { cine_canon.spot(0x100, WORDS); }},
    Order{"Line", [](CanonProgram &canon) { EXPECT_CALL(canon, line(540)); }, [] { cine_canon.line(540); }},
    Order{"Start", [](CanonProgram &canon) { EXPECT_CALL(canon, start(WORDS)); }, [] { cine_canon.start(WORDS); }},
    Order{"HistogramShow", [](CanonProgram &canon) { EXPECT_CALL(canon, histogram(1)); }, [] { cine_canon.histogram_show(1); }}), CaseName{});

TEST_P(CanonsOrder, ReachesItsFunction)
{
    GetParam().expect(canon);

    GetParam().use();
}

// ---- entries that give back what Canon answers ----

constexpr int ANSWER = 7;

struct Question {
    const char *name;
    void (*expect)(CanonProgram &canon);
    uint32_t (*use)();
};
class CanonsAnswer : public CanonsTable, public WithParamInterface<Question> {};

INSTANTIATE_TEST_SUITE_P(Of, CanonsAnswer, Values(
    Question{"OthersWait", [](CanonProgram &canon) { EXPECT_CALL(canon, others_wait).WillOnce(Return(ANSWER)); },
        [] { return uint32_t(cine_canon.others_wait()); }},
    Question{"OthersGo", [](CanonProgram &canon) { EXPECT_CALL(canon, others_go).WillOnce(Return(ANSWER)); },
        [] { return uint32_t(cine_canon.others_go()); }},
    Question{"Colour", [](CanonProgram &canon) { EXPECT_CALL(canon, colour(WORDS)).WillOnce(Return(ANSWER)); },
        [] { return uint32_t(cine_canon.colour(WORDS)); }},
    Question{"Opacity", [](CanonProgram &canon) { EXPECT_CALL(canon, opacity(1, 200)).WillOnce(Return(ANSWER)); },
        [] { return uint32_t(cine_canon.opacity(1, 200)); }},
    Question{"Show", [](CanonProgram &canon) { EXPECT_CALL(canon, show(WORDS)).WillOnce(Return(ANSWER)); },
        [] { return uint32_t(cine_canon.show(WORDS)); }},
    Question{"HideOnRear", [](CanonProgram &canon) { EXPECT_CALL(canon, rear_off(1, 2, 0, 0)).WillOnce(Return(ANSWER)); },
        [] { return cine_canon.hide[0](1, 2, 0, 0); }},
    Question{"HideOnFinder", [](CanonProgram &canon) { EXPECT_CALL(canon, finder_off(1, 2, 0, 0)).WillOnce(Return(ANSWER)); },
        [] { return cine_canon.hide[1](1, 2, 0, 0); }},
    Question{"UnhideOnRear", [](CanonProgram &canon) { EXPECT_CALL(canon, rear_on(1, 2, 0, 0)).WillOnce(Return(ANSWER)); },
        [] { return cine_canon.unhide[0](1, 2, 0, 0); }},
    Question{"UnhideOnFinder", [](CanonProgram &canon) { EXPECT_CALL(canon, finder_on(1, 2, 0, 0)).WillOnce(Return(ANSWER)); },
        [] { return cine_canon.unhide[1](1, 2, 0, 0); }},
    Question{"LevelUnit", [](CanonProgram &canon) { EXPECT_CALL(canon, level_unit(1, 1, 0)).WillOnce(Return(ANSWER)); },
        [] { return cine_canon.level_unit(1, 1, 0); }},
    Question{"Range", [](CanonProgram &canon) { EXPECT_CALL(canon, range(0, 1, 2, 3, 4, 5, 6, 7)).WillOnce(Return(ANSWER)); },
        [] { return cine_canon.range(0, 1, 2, 3, 4, 5, 6, 7); }},
    Question{"RangeOn", [](CanonProgram &canon) { EXPECT_CALL(canon, range_on(1, 5, 0)).WillOnce(Return(ANSWER)); },
        [] { return cine_canon.range_on(1, 5, 0); }},
    Question{"RangeColour", [](CanonProgram &canon) { EXPECT_CALL(canon, range_colour(0, 1, 2, 3, 4)).WillOnce(Return(ANSWER)); },
        [] { return cine_canon.range_colour(0, 1, 2, 3, 4); }}), CaseName{});

TEST_P(CanonsAnswer, ComesBack)
{
    GetParam().expect(canon);

    EXPECT_EQ(GetParam().use(), uint32_t{ANSWER});
}

// ---- our own entries: words, the live view, its picture ----

class OwnEntry : public CanonsProgramTest {};

TEST_F(OwnEntry, WriteAndReadReachTheSameWord)
{
    cine_canon.write(PROGRAM, 6);

    EXPECT_EQ(word_at(PROGRAM), 6u);
    EXPECT_EQ(cine_canon.read(PROGRAM), 6u);
}

TEST_F(OwnEntry, MapIsAPlaceInMemoryWindow2) { EXPECT_EQ(number_of(const_cast<uint32_t *>(cine_canon.map(0x6A000))), CINE_WINDOW_2 + 0x6A000); }

TEST_F(OwnEntry, LiveSaysWhetherTheLiveViewIsThere)
{
    lv = 0;
    EXPECT_EQ(cine_canon.live(), 0);
    lv = 1;
    EXPECT_EQ(cine_canon.live(), 1);
}

TEST_F(OwnEntry, CoreIsThatOfTheTask)
{
    camera.core = 1;

    EXPECT_EQ(cine_canon.core(), 1u);
}

static uint8_t pixels[64];

struct Picture {
    const char *name;
    struct vram_info picture;  // memory, bytes in a line, width, height
    bool good;
};
class LivePicture : public OwnEntry, public WithParamInterface<Picture> {};

INSTANTIATE_TEST_SUITE_P(With, LivePicture, Values(
    Picture{"TheUsualSize", {pixels, 1440, 720, 480}, true}, Picture{"TheSmallestSize", {pixels, 128, 64, 64}, true},
    Picture{"NoMemory", {nullptr, 1440, 720, 480}, false}, Picture{"LinesOfAnotherLength", {pixels, 1441, 720, 480}, false},
    Picture{"TooFewColumns", {pixels, 126, 63, 480}, false}, Picture{"TooFewLines", {pixels, 1440, 720, 63}, false}), CaseName{});

TEST_P(LivePicture, IsUsedOnlyWhenItsNumbersFit)
{
    struct vram_info picture = GetParam().picture;
    camera.picture = &picture;
    uint32_t width = 0, height = 0;

    const volatile uint32_t *const at = cine_canon.picture(&width, &height);

    EXPECT_EQ(at != nullptr, GetParam().good);
    EXPECT_EQ(width, GetParam().good ? uint32_t(picture.width) : 0u);
    EXPECT_EQ(height, GetParam().good ? uint32_t(picture.height) : 0u);
}

TEST_F(OwnEntry, NoPictureBeforeMagicLanternHasOne)
{
    uint32_t width = 0, height = 0;

    EXPECT_EQ(cine_canon.picture(&width, &height), nullptr);
}

// ---- the memory for the counts of the CIE diagram ----

class MemoryForCounts : public OwnEntry {};

TEST_F(MemoryForCounts, IsTakenOnce)
{
    uint8_t *const first = cine_canon.counts(1);

    EXPECT_NE(first, nullptr);
    EXPECT_EQ(cine_canon.counts(1), first);
    EXPECT_EQ(camera.memory_asked, 1);
}

TEST_F(MemoryForCounts, HasAByteForEachColorOfTheDiagram)
{
    cine_canon.counts(1);

    EXPECT_EQ(camera.memory_bytes, size_t{CINE_CIE_SIDE * CINE_CIE_SIDE});
}

TEST_F(MemoryForCounts, GoesBackOnce)
{
    cine_canon.counts(1);

    EXPECT_EQ(cine_canon.counts(0), nullptr);
    EXPECT_EQ(cine_canon.counts(0), nullptr);

    EXPECT_EQ(camera.memory_in_use, 0);
}

// Not at each tick, but also not only once.
TEST_F(MemoryForCounts, IsAskedForAgainOnlyAfterFiveSeconds)
{
    camera.memory_refused = -1;
    cine_canon.counts(1);

    camera.now += 4900;
    cine_canon.counts(1);
    EXPECT_EQ(camera.memory_asked, 1);
    camera.now += 200;
    cine_canon.counts(1);
    EXPECT_EQ(camera.memory_asked, 2);
}

TEST_F(MemoryForCounts, ComesWhenThereIsSomeAgain)
{
    camera.memory_refused = 1;
    EXPECT_EQ(cine_canon.counts(1), nullptr);
    camera.now += 6000;

    EXPECT_NE(cine_canon.counts(1), nullptr);
}

// ---- a function in Canon's task ----

// Canon stops the camera when it finds no free timer, so it is not even asked when there are only a few.
class CanonsTimer : public OwnEntry {
protected:
    static void ours(int, void *) {}
};

TEST_F(CanonsTimer, GetsOurFunction)
{
    EXPECT_EQ(cine_canon.in_canons_task(ours), 0x24);

    EXPECT_EQ(camera.last_timer, &ours);
}

TEST_F(CanonsTimer, RefusalComesBack)
{
    camera.timer_answer = 0x17;

    EXPECT_EQ(cine_canon.in_canons_task(ours), 0x17);
}

struct Timers {
    const char *name;
    uint32_t free;
    bool asked;
};
class FreeTimers : public CanonsTimer, public WithParamInterface<Timers> {};

INSTANTIATE_TEST_SUITE_P(Are, FreeTimers, Values(
    Timers{"None", 0, false}, Timers{"8", 8, false}, Timers{"9", 9, true}, Timers{"30", 30, true}, Timers{"MoreThanCanonHas", 31, false}),
    CaseName{});

TEST_P(FreeTimers, CanonIsAskedOnlyWithEnoughOfThem)
{
    camera.free_timers = GetParam().free;

    const int answer = cine_canon.in_canons_task(ours);

    EXPECT_EQ(camera.last_timer != nullptr, GetParam().asked);
    EXPECT_EQ(cine_timer_is_refused(answer), GetParam().asked ? 0u : 1u);
}

TEST_F(CanonsTimer, CanonIsNotAskedWhenItsTimersCannotBeCounted)
{
    camera.count_of_timers_fails = 5;

    EXPECT_TRUE(cine_timer_is_refused(cine_canon.in_canons_task(ours)));
    EXPECT_EQ(camera.last_timer, nullptr);
}

class QueueOfTimers : public CanonsTimer, public WithParamInterface<uint32_t> {};

INSTANTIATE_TEST_SUITE_P(Is, QueueOfTimers, Values(0, TIMERS + 1));

TEST_P(QueueOfTimers, CanonIsNotAskedWithoutAKnownOne)
{
    test_timers = GetParam();

    EXPECT_TRUE(cine_timer_is_refused(cine_canon.in_canons_task(ours)));
    EXPECT_EQ(camera.last_timer, nullptr);
}

// ---- is it the known program? ----

class KnownProgram : public OwnEntry {};

TEST_F(KnownProgram, HasPlaybackToo)
{
    EXPECT_EQ(cine_canon_is_known(), 1u);
    EXPECT_EQ(cine_playback_is_known(), 1u);
}

// Later our own changes are in it.
TEST_F(KnownProgram, IsAskedOnlyOnce)
{
    cine_canon_is_known();
    camera.program_known = false;

    EXPECT_EQ(cine_canon_is_known(), 1u);
}

TEST_F(KnownProgram, WithoutCanonsCopyOnlyPlaybackIsMissing)
{
    camera.copies_known = false;

    EXPECT_EQ(cine_canon_is_known(), 1u);
    EXPECT_EQ(cine_playback_is_known(), 0u);
}

TEST_F(KnownProgram, AnotherOneStaysUnknown)
{
    camera.program_known = false;
    EXPECT_EQ(cine_canon_is_known(), 0u);
    camera.program_known = true;

    EXPECT_EQ(cine_canon_is_known(), 0u);
    EXPECT_EQ(cine_playback_is_known(), 0u);
}
