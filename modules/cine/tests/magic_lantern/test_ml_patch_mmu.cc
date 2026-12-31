// A group of patches must go in together or leave the program untouched.
// The second core must stop once and resume even after rollback. A missing reply must allow a retry.
// How to run it: README.md
// FROM: door_ml_patch_mmu.c
#include "mock_by_address.h"
#include "fake_ml_headers.h"
#include <atomic>
#include <thread>
#include <tuple>
#include <vector>

extern "C" {
int apply_patches(patch *list, uint32_t count);
int apply_patches_together(patch *list, uint32_t count);
int unpatch_memory(uint32_t address);
extern int num_patches;
extern uint32_t is_cpu1_ready;
uint32_t pending_stop();
uint32_t stopped_request();
void map_first_two_pages(uint8_t *program);
void offer_spare_page(uint8_t *copy);
uint8_t *third_page_copy();
int mmu_try_remap_rom_page(uint32_t address);
int release_third_page();
int leave_one_slot(uint32_t *program);
int apply_one_too_many(uint32_t *program);
int patch_table_full();
int send_without_waiting(int value);
void repeat_message();
}

// The error numbers are part of the interface in patch.h and dryos_rpc.h.
constexpr int ok = 0, already_patched = 2, too_many = 4, wrong_value = 8;
constexpr int wrong_core = 0x80, malformed = 0x2000, timeout = E_PATCH_CPU1_SUSPEND_FAIL;
constexpr int busy = 1;

class Cores {
public:
    inline static thread_local uint32_t current = 0;
    inline static thread_local uint32_t interrupts_off = 0;
    int stops = 0;
    int wakes = 0;
    bool waiting = false;
    bool online = true;

    void stop()
    {
        EXPECT_NE(interrupts_off, 0u);
        EXPECT_FALSE(waiting);
        waiting = true;
        ++stops;
    }

    void wake(int acknowledged)
    {
        EXPECT_NE(interrupts_off, 0u);
        EXPECT_TRUE(waiting);
        EXPECT_TRUE(acknowledged);
        waiting = false;
        ++wakes;
    }

    void switch_tables(uint32_t core)
    {
        EXPECT_EQ(core, current);
        EXPECT_NE(interrupts_off, 0u);
        if (current == 1)
        {
            // The second core takes the new tables just before it resumes.
            EXPECT_NE(stopped_request(), 0u);
            ++stops;
            ++wakes;
        }
        else if (online && !waiting)
        {
            EXPECT_NE(stopped_request(), 0u) << "The program changed while the second core was running";
        }
    }

    void expect_running() const
    {
        EXPECT_EQ(pending_stop(), 0u);
        EXPECT_EQ(stopped_request(), 0u);
        EXPECT_EQ(stops, wakes);
        EXPECT_FALSE(waiting);
        EXPECT_EQ(interrupts_off, 0u);
        EXPECT_EQ(is_cpu1_ready, unsigned(online));
    }
};

// DryOS has one slot. A dropped call gets no error and never reaches the second core.
class RemoteCall {
public:
    using Function = void (*)(void *);
    std::atomic<bool> taken{false};
    std::atomic<bool> occupied{false};
    int requests = 0;
    int drops = 0;
    int received = 0;
    uint64_t elapsed_us = 0;

    void delay_reply() { delayed = true; }
    void deliver_during_retry(int attempt)
    {
        delayed = false;
        deliver_after = attempt;
    }

    void join()
    {
        if (second.joinable())
            second.join();
    }

    void deliver()
    {
        join();
        ASSERT_NE(function, nullptr);
        delayed = false;
        second = std::thread(run, function, argument);
    }

    int request(Function call, void *value)
    {
        ++requests;
        EXPECT_EQ(Cores::current, 0u);
        EXPECT_NE(Cores::interrupts_off, 0u);
        if (drops)
        {
            lost = true;
            --drops;
            return 0;
        }
        if (occupied.exchange(true))
            return 0;
        lost = false;
        function = call;
        argument = value;
        if (delayed)
            return -1;
        deliver();
        return 0;
    }

    int take_now()
    {
        if (deliver_after && --deliver_after == 0)
            deliver();
        return taken.exchange(true) ? 13 : 0;
    }

    // Advance by 0.1 ms per look. Host scheduling time never counts against an accepted call.
    uint64_t clock()
    {
        if (delayed || lost || !taken)
            elapsed_us += 100;
        return elapsed_us;
    }

private:
    std::thread second;
    Function function = nullptr;
    void *argument = nullptr;
    bool delayed = false;
    bool lost = false;
    int deliver_after = 0;

    static void run(Function call, void *value)
    {
        Cores::current = 1;
        Cores::interrupts_off = 1;
        call(value);
        EXPECT_EQ(Cores::interrupts_off, 1u);
    }
};

struct Camera {
    inline static Camera *current;
    Cores cores;
    RemoteCall remote;
};

extern "C" {
uint32_t current_core() { return Cores::current; }
uint32_t disable_interrupts() { return Cores::interrupts_off++; }
void restore_interrupts(uint32_t before) { Cores::interrupts_off = before; }
void forbidden_call(const char *name) { ADD_FAILURE() << "Unexpected call during patching: " << name; }
void stop_second() { Camera::current->cores.stop(); }
void wake_second(int waiting) { Camera::current->cores.wake(waiting); }
void change_mmu_tables(uint8_t *, uint8_t *, uint32_t core) { Camera::current->cores.switch_tables(core); }
uint64_t get_us_clock() { return Camera::current->remote.clock(); }
struct semaphore;
int take_semaphore(semaphore *, int)
{
    EXPECT_EQ(Cores::interrupts_off, 0u) << "Cannot wait for a semaphore with interrupts off";
    return Camera::current->remote.taken.exchange(true) ? 9 : 0;
}
int take_semaphore_now(semaphore *) { return Camera::current->remote.take_now(); }
int give_semaphore(semaphore *)
{
    EXPECT_TRUE(Camera::current->remote.taken.exchange(false));
    return 0;
}
int clear_RPC_request()
{
    Camera::current->remote.occupied = false;
    return 0;
}
int _request_RPC(RemoteCall::Function function, void *argument)
{
    return Camera::current->remote.request(function, argument);
}
void receive_message(void *value) { Camera::current->remote.received = reinterpret_cast<uintptr_t>(value); }
}

// The first two 64 KB pages are writable. The third needs a spare page before it can be patched.
constexpr uint32_t page_bytes = 0x10000, page_words = page_bytes / 4;
constexpr uint32_t first = 0x40, next_word = 0x41, other_page = page_words + 7, unmapped = 2 * page_words + 3;
static uint32_t ram = 0x55;  // A static address fits into a camera word in this non-PIE program.
alignas(page_bytes) static uint8_t spare[page_bytes];

static patch change(uint32_t index)
{
    patch item{};
    item.addr = bytes_at(PROGRAM + 4 * index);
    item.old_value = 0x1000 + index;
    item.new_value = 0x9000 + index;
    item.size = 4;
    item.description = "program word";
    return item;
}

class PageTable {
public:
    void prepare()
    {
        void *base = bytes_at(PROGRAM);
        ASSERT_EQ(mmap(base, 3 * page_bytes, PROT_READ | PROT_WRITE,
                       MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0), base);
        for (uint32_t i = 0; i < 3 * page_words; ++i)
            word(i) = 0x1000 + i;
        map_first_two_pages(bytes_at(PROGRAM));
    }

    uint32_t &word(uint32_t index) const { return word_at(PROGRAM + 4 * index); }
    int map_third() const { return mmu_try_remap_rom_page(PROGRAM + 4 * unmapped); }

    void expect_unchanged() const
    {
        EXPECT_EQ(ram, 0x55u);
        for (uint32_t i = 0; i < 3 * page_words; ++i)
            if (word(i) != 0x1000 + i)
                FAIL() << "Program word " << i << " changed to " << word(i);
    }
};

using Group = std::vector<patch>;

static int apply_group(Group group)
{
    return apply_patches_together(group.data(), group.size());
}

class PatchGroup : public testing::Test {
protected:
    Camera camera;
    RemoteCall &remote = camera.remote;
    Cores &cores = camera.cores;
    PageTable pages;
    Group pair{change(first), change(next_word)};
    Group all{change(first), change(next_word), change(other_page)};

    void SetUp() override
    {
        Camera::current = &camera;
        pages.prepare();
        patch data{};
        data.addr = reinterpret_cast<uint8_t *>(&ram);
        data.old_value = 0x55;
        data.new_value = 0x66;
        data.size = 4;
        all.push_back(data);
    }

    void expect_ready()
    {
        remote.join();
        cores.expect_running();
        EXPECT_FALSE(remote.taken);
        EXPECT_FALSE(remote.occupied);
    }

    void TearDown() override
    {
        expect_ready();
        Camera::current = nullptr;
    }

    void remove_all()
    {
        for (const auto &item : all)
            EXPECT_EQ(unpatch_memory(reinterpret_cast<uintptr_t>(item.addr)), ok);
    }

    void expect_refused()
    {
        pages.expect_unchanged();
        EXPECT_EQ(num_patches, 0);
        EXPECT_EQ(cores.stops, 0);
        cores.expect_running();
    }
};

// The words of a hook must become visible together.
TEST_F(PatchGroup, TwoPagesAndRamChangeDuringOneStop)
{
    const int result = apply_group(all);

    ASSERT_EQ(result, ok);
    EXPECT_EQ(pages.word(first), 0x9040u);
    EXPECT_EQ(pages.word(next_word), 0x9041u);
    EXPECT_EQ(pages.word(other_page), 0xd007u);
    EXPECT_EQ(ram, 0x66u);
    EXPECT_EQ(num_patches, 4);
    EXPECT_EQ(cores.stops, 1);
}

TEST_F(PatchGroup, RemovingAllFourRestoresEveryWord)
{
    ASSERT_EQ(apply_group(all), ok);

    remove_all();

    pages.expect_unchanged();
    EXPECT_EQ(num_patches, 0);
}

TEST_F(PatchGroup, RemovedGroupCanGoBackIn)
{
    ASSERT_EQ(apply_group(all), ok);
    remove_all();
    expect_ready();

    const int result = apply_group(all);

    EXPECT_EQ(result, ok);
    EXPECT_EQ(num_patches, 4);
}

TEST_F(PatchGroup, BeforeSecondCoreStartsNeitherStopNorWakeIsNeeded)
{
    cores.online = false;
    is_cpu1_ready = 0;

    const int result = apply_group(pair);

    EXPECT_EQ(result, ok);
    EXPECT_EQ(pages.word(first), 0x9040u);
    EXPECT_EQ(pages.word(next_word), 0x9041u);
    EXPECT_EQ(cores.stops, 0);
    EXPECT_EQ(cores.wakes, 0);
    EXPECT_EQ(remote.requests, 0);
}

TEST_F(PatchGroup, EmptyGroupChangesNothing)
{
    const int result = apply_group({});

    EXPECT_EQ(result, ok);
    pages.expect_unchanged();
    EXPECT_EQ(num_patches, 0);
}

// A bad word anywhere in the group must be found before stopping the other core.
struct Refusal {
    const char *name;
    uint32_t word;
    uint32_t bytes;
    enum Setup { unchanged, mismatch, reserved } setup;
    int reason;
};

struct Position {
    const char *name;
    size_t index;
};

using BadWord = std::tuple<Refusal, Position>;
class RefusedGroup : public PatchGroup, public testing::WithParamInterface<BadWord> {
protected:
    Group with_bad_word()
    {
        const auto &[bad, position] = GetParam();
        Group group{change(first), change(next_word), change(other_page)};
        patch item = change(bad.word);
        item.size = bad.bytes;
        if (bad.setup == Refusal::mismatch)
            ++item.old_value;
        if (bad.setup == Refusal::reserved)
        {
            patch previous = item;
            previous.new_value = previous.old_value;
            EXPECT_EQ(apply_patches(&previous, 1), ok);
            expect_ready();
        }
        group[position.index] = item;
        return group;
    }
};

static std::string refusal_name(const testing::TestParamInfo<BadWord> &info)
{
    const auto &[bad, position] = info.param;
    return std::string(bad.name) + position.name;
}

constexpr uint32_t extra = other_page + 1;
INSTANTIATE_TEST_SUITE_P(EachPosition, RefusedGroup,
    testing::Combine(testing::Values(Refusal{"WrongOriginal", extra, 4, Refusal::mismatch, wrong_value},
                                     Refusal{"EightBytes", extra, 8, Refusal::unchanged, malformed},
                                     Refusal{"TwoBytes", extra, 2, Refusal::unchanged, malformed},
                                     Refusal{"UnmappedPage", unmapped, 4, Refusal::unchanged, malformed},
                                     Refusal{"AlreadyPatched", extra, 4, Refusal::reserved, already_patched}),
                     testing::Values(Position{"First", 0}, Position{"Middle", 1}, Position{"Last", 2})),
    refusal_name);

TEST_P(RefusedGroup, RefusalLeavesEveryWordAloneAndBothCoresRunning)
{
    const auto group = with_bad_word();
    const int before = num_patches;
    const int stops = cores.stops;

    const int result = apply_group(group);

    EXPECT_EQ(result, std::get<Refusal>(GetParam()).reason);
    pages.expect_unchanged();
    EXPECT_EQ(num_patches, before);
    EXPECT_EQ(cores.stops, stops);
}

TEST_F(PatchGroup, GroupGoesInWhenTheEarlierPatchIsRemoved)
{
    const Group group{change(first), change(next_word), change(extra)};
    patch previous = change(extra);
    ASSERT_EQ(apply_patches(&previous, 1), ok);
    ASSERT_EQ(apply_group(group), already_patched);
    ASSERT_EQ(unpatch_memory(PROGRAM + 4 * extra), ok);

    const int result = apply_group(group);

    EXPECT_EQ(result, ok);
    EXPECT_EQ(num_patches, 3);
}

TEST_F(PatchGroup, SecondCoreCannotInstallPatches)
{
    cores.current = 1;

    const int result = apply_group(pair);

    EXPECT_EQ(result, wrong_core);
    expect_refused();
}

TEST_F(PatchGroup, FirstCoreCanRetryAfterSecondCoreWasRefused)
{
    cores.current = 1;
    ASSERT_EQ(apply_group(pair), wrong_core);
    cores.current = 0;

    const int result = apply_group(pair);

    EXPECT_EQ(result, ok);
}

// A duplicate in the same group is discovered after the first write.
TEST_F(PatchGroup, DuplicateRollsBackBothWordsBeforeSecondCoreResumes)
{
    const Group duplicate{change(first), change(next_word), change(first)};

    const int result = apply_group(duplicate);

    EXPECT_NE(result, ok);
    pages.expect_unchanged();
    EXPECT_EQ(num_patches, 0);
    EXPECT_EQ(cores.stops, 1);
}

TEST_F(PatchGroup, RetryWithoutDuplicateInstallsBothWords)
{
    ASSERT_NE(apply_group({change(first), change(next_word), change(first)}), ok);
    expect_ready();

    const int result = apply_group(pair);

    EXPECT_EQ(result, ok);
    EXPECT_EQ(num_patches, 2);
}

// A refusal must leave the last slot free.
TEST_F(PatchGroup, OversizedGroupIsRefusedBeforeStoppingEitherCore)
{
    auto *program = &pages.word(0);

    const int result = apply_one_too_many(program);

    EXPECT_EQ(result, too_many);
    expect_refused();
}

TEST_F(PatchGroup, TwoWordsCannotShareTheLastSlot)
{
    ASSERT_EQ(leave_one_slot(&pages.word(0)), ok);
    expect_ready();
    const int before = num_patches;

    const int result = apply_group({change(0), change(1)});

    EXPECT_EQ(result, too_many);
    EXPECT_EQ(pages.word(0), 0x1000u);
    EXPECT_EQ(pages.word(1), 0x1001u);
    EXPECT_EQ(num_patches, before);
}

TEST_F(PatchGroup, LastSlotStillAcceptsOneWordAfterRefusingTwo)
{
    ASSERT_EQ(leave_one_slot(&pages.word(0)), ok);
    ASSERT_EQ(apply_group({change(0), change(1)}), too_many);
    expect_ready();

    const int result = apply_group({change(0)});

    EXPECT_EQ(result, ok);
    EXPECT_TRUE(patch_table_full());
}

// A late reply still owns the slot. Once the deadline passes it must not stop the core.
TEST_F(PatchGroup, TimeoutRestoresInterruptsAndLeavesTheLateCallPending)
{
    remote.delay_reply();

    const int result = apply_group(pair);

    EXPECT_EQ(result, timeout);
    expect_refused();
    EXPECT_TRUE(remote.taken);
    EXPECT_TRUE(remote.occupied);
    EXPECT_LT(remote.elapsed_us, 1000000u);
    remote.deliver();
    remote.join();
    EXPECT_EQ(cores.stops, 0);
}

TEST_F(PatchGroup, TwoSuccessivePatchesCanFollowALateReply)
{
    remote.delay_reply();
    ASSERT_EQ(apply_group(pair), timeout);
    remote.deliver();
    expect_ready();
    ASSERT_EQ(apply_group({change(first)}), ok);

    const int result = apply_group({change(next_word)});

    EXPECT_EQ(result, ok);
    EXPECT_EQ(cores.stops, 2);
}

TEST_F(PatchGroup, LateReplyDuringRetryStopsOnlyForTheNewRequest)
{
    remote.delay_reply();
    ASSERT_EQ(apply_group(pair), timeout);
    expect_refused();
    ASSERT_EQ(apply_group(pair), timeout);
    expect_refused();
    ASSERT_EQ(apply_group(pair), timeout);
    expect_refused();
    remote.deliver_during_retry(5);

    const int result = apply_group(pair);

    EXPECT_EQ(result, ok);
    EXPECT_EQ(cores.stops, 1);
}

// A dropped request leaves the semaphore taken but the slot empty.
TEST_F(PatchGroup, OneDroppedRequestIsSentAgain)
{
    remote.drops = 1;

    const int result = apply_group(pair);

    EXPECT_EQ(result, ok);
    EXPECT_EQ(remote.requests, 2);
    EXPECT_EQ(cores.stops, 1);
}

class LostRequest : public PatchGroup {
protected:
    void lose_stop_request()
    {
        remote.drops = 1000;
        ASSERT_EQ(apply_group(pair), timeout);
        expect_refused();
        EXPECT_LT(remote.requests, 30);
        EXPECT_TRUE(remote.taken);
        EXPECT_FALSE(remote.occupied);
    }
};

TEST_F(LostRequest, RepeatedLossLeavesBothWordsAvailableForRetry)
{
    lose_stop_request();
    ASSERT_EQ(apply_group(pair), timeout);
    expect_refused();
    remote.drops = 0;

    const int result = apply_group(pair);

    EXPECT_EQ(result, ok);
    EXPECT_EQ(cores.stops, 1);
}

// Immediate requests and repeats must leave the semaphore with its owner.
TEST_F(PatchGroup, CompletedRequestIsNotSentAgain)
{
    send_without_waiting(7);
    remote.join();
    remote.received = 0;

    repeat_message();

    remote.join();
    EXPECT_EQ(remote.received, 0);
    EXPECT_FALSE(remote.taken);
}

TEST_F(PatchGroup, ImmediateCallDeliversItsArgumentAndFreesTheSlot)
{
    const int result = send_without_waiting(7);

    remote.join();
    EXPECT_EQ(result, ok);
    EXPECT_EQ(remote.received, 7);
    EXPECT_EQ(remote.requests, 1);
}

TEST_F(PatchGroup, BusyImmediateCallLeavesTheOtherCallerInPossession)
{
    remote.taken = true;

    const int result = send_without_waiting(7);

    EXPECT_EQ(result, busy);
    EXPECT_EQ(remote.requests, 0);
    EXPECT_TRUE(remote.taken.exchange(false));
}

// Mapping and releasing a page also need both cores to agree on the new tables.
class SparePage : public PatchGroup {
protected:
    void SetUp() override
    {
        PatchGroup::SetUp();
        offer_spare_page(spare);
    }
};

TEST_F(SparePage, TimeoutLeavesTheThirdPageInRom)
{
    remote.delay_reply();

    const int result = pages.map_third();

    EXPECT_EQ(result, timeout);
    EXPECT_EQ(third_page_copy(), nullptr);
    expect_refused();
    remote.deliver();
}

TEST_F(SparePage, RetryMapsTheThirdPageWithOneStop)
{
    remote.delay_reply();
    ASSERT_EQ(pages.map_third(), timeout);
    remote.deliver();
    expect_ready();

    const int result = pages.map_third();

    EXPECT_EQ(result, ok);
    EXPECT_EQ(third_page_copy(), spare);
    EXPECT_EQ(cores.stops, 1);
}

TEST_F(SparePage, AlreadyMappedPageNeedsNoFurtherStop)
{
    ASSERT_EQ(pages.map_third(), ok);
    expect_ready();

    const int result = pages.map_third();

    EXPECT_EQ(result, ok);
    EXPECT_EQ(cores.stops, 1);
}

TEST_F(SparePage, TimeoutDuringReleaseKeepsTheCopy)
{
    ASSERT_EQ(pages.map_third(), ok);
    expect_ready();
    remote.delay_reply();

    const int released = release_third_page();

    EXPECT_EQ(released, 0);
    EXPECT_EQ(third_page_copy(), spare);
    EXPECT_EQ(cores.stops, 1);
    cores.expect_running();
    remote.deliver();
}

TEST_F(SparePage, RetryReleasesTheCopyAndResumesTheSecondCore)
{
    ASSERT_EQ(pages.map_third(), ok);
    expect_ready();
    remote.delay_reply();
    ASSERT_EQ(release_third_page(), 0);
    remote.deliver();
    expect_ready();

    const int released = release_third_page();

    EXPECT_EQ(released, 1);
    EXPECT_EQ(third_page_copy(), nullptr);
    EXPECT_EQ(cores.stops, 2);
}
