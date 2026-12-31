// Cine starts its tools only on the camera and firmware it was built for.
// These tests follow a button or touch through Cine, Magic Lantern and Canon, including a key held back by Cine.
// How to run it: README.md
// FROM: cine.c fake_magic_lantern.c
#include <gmock/gmock.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

extern "C" {
#include "module.h"
#include "cine_waveform.h"
#include "cine_testkit.h"
#include "cine_quick.h"
#include "fake_magic_lantern.h"

extern module_info_t __module_info_cine;
extern module_cbr_t __module_cbr_cine[];
}

using testing::ElementsAre;
using testing::IsEmpty;

struct Camera {
    inline static Camera *current;
    std::string model = CINE_CAMERA;
    std::string firmware = CINE_FIRMWARE;
    bool driver_starts = true;
    bool check_starts = true;
    std::vector<std::string> startup;
};

struct Input {
    inline static Input *current;
    bool check_takes_button = false;
    bool row_takes_event = false;
    bool row_takes_key = false;
    bool ml_keeps_key = false;
    std::optional<int> replacement;

    std::vector<std::string> offered_to;
    std::optional<int> check_code;
    std::optional<uint32_t> row_code;
    std::optional<uint32_t> keys_code;
    std::optional<uint32_t> menu_seen_by_row;
    std::optional<int> ml_code;
    std::optional<uint32_t> reply_to_ml;
    std::vector<int> canon_codes;
    int type = -1;
    void *object = nullptr;
    int argument = 0;
};

static uint32_t dispatch(struct event *event)
{
    const auto address = reinterpret_cast<uintptr_t>(event);
    EXPECT_LE(address, UINT32_MAX);
    return __module_cbr_cine[0].handler(static_cast<uint32_t>(address));
}

extern "C" {
int is_camera(const char *model, const char *firmware)
{
    return Camera::current->model == model && Camera::current->firmware == firmware;
}

uint32_t cine_waveform_start(void)
{
    Camera::current->startup.emplace_back("driver");
    return Camera::current->driver_starts;
}

void cine_page_menu_add(void) { Camera::current->startup.emplace_back("Cine page"); }

int cine_testkit_task_create(void)
{
    Camera::current->startup.emplace_back("check task");
    return Camera::current->check_starts;
}

void cine_selftest_menu_add(void) { Camera::current->startup.emplace_back("Debug rows"); }

int cine_testkit_key_take(int code)
{
    Input::current->offered_to.emplace_back("Cine check");
    Input::current->check_code = code;
    return Input::current->check_takes_button;
}

uint32_t cine_quick_event_claim(const volatile uint32_t *slot, uint32_t menu)
{
    Input::current->offered_to.emplace_back("quick row");
    Input::current->row_code = slot[1];
    Input::current->menu_seen_by_row = menu;
    return Input::current->row_takes_event;
}

uint32_t cine_quick_keys_event_claim(const volatile uint32_t *slot)
{
    Input::current->offered_to.emplace_back("viewfinder keys");
    Input::current->keys_code = slot[1];
    return Input::current->row_takes_key;
}

int handle_common_events_by_feature(struct event *event)
{
    auto &input = *Input::current;
    input.offered_to.emplace_back("Magic Lantern");
    input.ml_code = *ml_event_code(event);
    // Magic Lantern offers every event to the module, even one the module just passed on.
    input.reply_to_ml = dispatch(event);
    if (input.replacement)
        *ml_event_code(event) = *input.replacement;
    return !input.ml_keeps_key;
}

static void canon(struct event *event)
{
    auto &input = *Input::current;
    input.offered_to.emplace_back("Canon");
    input.canon_codes.push_back(*ml_event_code(event));
    input.type = ml_event_type(event);
    input.object = ml_event_object(event);
    input.argument = ml_event_argument(event);
}
}

class CineModule : public testing::Test {
protected:
    Camera camera;
    void SetUp() override { Camera::current = &camera; }
    void TearDown() override { Camera::current = nullptr; }
    uint32_t load() { return __module_info_cine.init(); }
};

class CameraInput : public testing::Test {
protected:
    Input input;

    void SetUp() override
    {
        ml_begin();
        Input::current = &input;
    }

    void TearDown() override { Input::current = nullptr; }

    uint32_t press(int code) { return dispatch(ml_event(0, code)); }
};

class HeldKey : public CameraInput {
protected:
    void SetUp() override
    {
        CameraInput::SetUp();
        // Cine looks up the first handler in Canon's GUI table by its camera address.
        auto *page = reinterpret_cast<void *>(uintptr_t{CANON_GUI_FUNCTIONS & ~0xFFFu});
        const int flags = MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE;
        ASSERT_EQ(mmap(page, 0x2000, PROT_READ | PROT_WRITE, flags, -1, 0), page);
        auto *table = reinterpret_cast<decltype(&canon) *>(uintptr_t{CANON_GUI_FUNCTIONS});
        table[0] = canon;
    }

    // cine_event_deliver puts the event on its stack. Its address must fit the 32-bit module callback.
    void pass_on()
    {
        alignas(16) static unsigned char stack[65536];
        static ucontext_t caller, camera;
        ASSERT_EQ(getcontext(&camera), 0);
        camera.uc_stack.ss_sp = stack;
        camera.uc_stack.ss_size = sizeof(stack);
        camera.uc_stack.ss_flags = 0;
        camera.uc_link = &caller;
        makecontext(&camera, give_key, 0);
        ASSERT_EQ(swapcontext(&caller, &camera), 0);
    }

    static void give_key()
    {
        const uint32_t slot[] = {0, 0x1C, 0x1234, 5};
        cine_event_deliver(slot);
    }
};

// What the loader finds before it calls Cine.
TEST(CineRegistration, CineGetsRawKeysBeforeMagicLantern)
{
    const auto *callbacks = __module_cbr_cine;

    EXPECT_STREQ(__module_info_cine.name, "cine");
    EXPECT_EQ(callbacks[0].type, CBR_KEYPRESS_RAW_FIRST);
    EXPECT_NE(callbacks[0].handler, nullptr);
    EXPECT_EQ(callbacks[1].name, nullptr);
}

TEST(CineRegistration, NoCleanupIsRegisteredForUnload)
{
    EXPECT_EQ(__module_info_cine.deinit, nullptr);
}

// Only the diagram task is essential for the Cine page.
TEST_F(CineModule, MatchingCameraStartsTheDriverBeforeAddingThePageAndChecks)
{
    const auto result = load();

    EXPECT_EQ(result, 0u);
    EXPECT_THAT(camera.startup, ElementsAre("driver", "Cine page", "check task", "Debug rows"));
}

TEST_F(CineModule, AnotherModelIsRefusedBeforeAnythingStarts)
{
    camera.model = "other model";

    const auto result = load();

    EXPECT_EQ(result, CBR_RET_ERROR);
    EXPECT_THAT(camera.startup, IsEmpty());
}

TEST_F(CineModule, AnotherFirmwareIsRefusedBeforeAnythingStarts)
{
    camera.firmware = "other firmware";

    const auto result = load();

    EXPECT_EQ(result, CBR_RET_ERROR);
    EXPECT_THAT(camera.startup, IsEmpty());
}

TEST_F(CineModule, DriverFailureLeavesBothPagesUntouched)
{
    camera.driver_starts = false;

    const auto result = load();

    EXPECT_EQ(result, CBR_RET_ERROR);
    EXPECT_THAT(camera.startup, ElementsAre("driver"));
}

TEST_F(CineModule, CheckTaskFailureStillLeavesTheCinePageAvailable)
{
    camera.check_starts = false;

    const auto result = load();

    EXPECT_EQ(result, 0u);
    EXPECT_THAT(camera.startup, ElementsAre("driver", "Cine page", "check task", "Debug rows"));
}

// A button can stop a running check before the quick row sees it.
TEST_F(CameraInput, UnclaimedButtonContinuesToMagicLantern)
{
    const auto pass = press(7);

    EXPECT_EQ(pass, 1u);
    EXPECT_THAT(input.offered_to, ElementsAre("Cine check", "quick row"));
    EXPECT_EQ(input.row_code, 7u);
}

TEST_F(CameraInput, QuickRowCanKeepAButtonAfterTheCheckDeclinesIt)
{
    input.row_takes_event = true;

    const auto pass = press(7);

    EXPECT_EQ(pass, 0u);
    EXPECT_THAT(input.offered_to, ElementsAre("Cine check", "quick row"));
}

TEST_F(CameraInput, SetTakenByTheCheckNeverReachesTheRow)
{
    input.check_takes_button = true;

    const auto pass = press(CANON_KEY_SET);

    EXPECT_EQ(pass, 0u);
    EXPECT_EQ(input.check_code, CANON_KEY_SET);
    EXPECT_THAT(input.offered_to, ElementsAre("Cine check"));
}

TEST_F(CameraInput, NonButtonEventsBypassTheCheck)
{
    input.check_takes_button = true;

    const auto pass = dispatch(ml_event(1, 7));

    EXPECT_EQ(pass, 1u);
    EXPECT_THAT(input.offered_to, ElementsAre("quick row"));
}

class MenuState : public CameraInput, public testing::WithParamInterface<bool> {};

static std::string menu_name(const testing::TestParamInfo<bool> &info)
{
    return info.param ? "Open" : "Closed";
}

INSTANTIATE_TEST_SUITE_P(MagicLantern, MenuState, testing::Bool(), menu_name);

TEST_P(MenuState, QuickRowSeesWhetherTheMenuIsOpen)
{
    ml.menu_open = GetParam();

    const auto pass = press(7);

    EXPECT_EQ(pass, 1u);
    EXPECT_EQ(input.menu_seen_by_row, static_cast<uint32_t>(GetParam()));
}

// A held key goes back through Magic Lantern before Canon sees it.
TEST_F(HeldKey, UnclaimedKeyReachesCanonOnceWithAllFourFields)
{
    pass_on();

    EXPECT_THAT(input.offered_to, ElementsAre("viewfinder keys", "Magic Lantern", "Canon"));
    EXPECT_EQ(input.keys_code, 0x1Cu);
    EXPECT_EQ(input.ml_code, 0x1C);
    EXPECT_EQ(input.reply_to_ml, 1u);
    EXPECT_THAT(input.canon_codes, ElementsAre(0x1C));
    EXPECT_EQ(input.type, 0);
    EXPECT_EQ(input.object, reinterpret_cast<void *>(uintptr_t{0x1234}));
    EXPECT_EQ(input.argument, 5);
}

TEST_F(HeldKey, QuickRowCannotTakeBackTheKeyItJustReleased)
{
    input.row_takes_event = true;

    pass_on();

    EXPECT_EQ(input.reply_to_ml, 1u);
    EXPECT_THAT(input.canon_codes, ElementsAre(0x1C));
    EXPECT_THAT(input.offered_to, ElementsAre("viewfinder keys", "Magic Lantern", "Canon"));
}

TEST_F(HeldKey, QuickRowCanTakeTheNextButton)
{
    input.row_takes_event = true;
    pass_on();

    const auto pass = press(7);

    EXPECT_EQ(pass, 0u);
}

TEST_F(HeldKey, ViewfinderKeysCanKeepThePressBeforeMagicLantern)
{
    input.row_takes_key = true;

    pass_on();

    EXPECT_THAT(input.offered_to, ElementsAre("viewfinder keys"));
    EXPECT_THAT(input.canon_codes, IsEmpty());
}

TEST_F(HeldKey, MagicLanternCanKeepTheKey)
{
    input.ml_keeps_key = true;

    pass_on();

    EXPECT_THAT(input.offered_to, ElementsAre("viewfinder keys", "Magic Lantern"));
    EXPECT_THAT(input.canon_codes, IsEmpty());
}

TEST_F(HeldKey, NegativeMagicLanternCodeNeverReachesCanon)
{
    input.replacement = -5;

    pass_on();

    EXPECT_THAT(input.offered_to, ElementsAre("viewfinder keys", "Magic Lantern"));
    EXPECT_THAT(input.canon_codes, IsEmpty());
}

TEST_F(HeldKey, CanonReceivesTheReplacementCode)
{
    input.replacement = 0x20;

    pass_on();

    EXPECT_THAT(input.canon_codes, ElementsAre(0x20));
}

