// Canon's functions for menu pages, dialogs and timers. Each has to do with numbers and addresses only,
// so one mock hears them all: the name of the function, then the values that it gets.
// Needs FROM: door_cine_menu_canon_api.c or door_cine_dialog_canon_api.c.
#ifndef CINE_MOCK_CANON_MENU_H
#define CINE_MOCK_CANON_MENU_H

#include <algorithm>
#include <array>
#include <string>
#include <vector>
#include "fake_ml_headers.h"
#include "mock_by_address.h"

extern "C" {
#include "cine_waveform.h"
#include "cine_menu_canon_api.h"
}

using CanonValues = std::array<uint32_t, 6>;

class CanonMenu {
public:
    MOCK_METHOD(uint32_t, call, (const std::string &function, const CanonValues &values));

    CanonMenu() { now = this; }
    ~CanonMenu() { now = nullptr; }
    inline static CanonMenu *now;
};

// A function of Canon's gets no more values than it needs. What stands behind them means nothing.
MATCHER_P(BeginWith, expected, "begin with " + testing::PrintToString(expected))
{
    return std::equal(expected.begin(), expected.end(), arg.begin());
}

// One entry of a table of ours: our way to call it, and what has to arrive at Canon's function.
template <class Answer>
struct CanonEntry {
    const char *name;
    const char *function;
    Answer (*use)();
    std::vector<uint32_t> values;
};

template <class Answer>
std::string entry_name(const testing::TestParamInfo<CanonEntry<Answer>> &info)
{
    return info.param.name;
}

// An address that only has to arrive. Nobody reads what is there.
struct Address {
    uint32_t number;
    template <class Type>
    operator Type *() const { return reinterpret_cast<Type *>(uintptr_t{number}); }
};

inline uint32_t number_of(const void *address) { return uint32_t(uintptr_t(address)); }

// These have a name in Magic Lantern (stubs.S). The rest are called by their address.
extern "C" {
int32_t msg_queue_count(struct msg_queue *queue, uint32_t *count)
{
    return CanonMenu::now->call("msg_queue_count", {number_of(queue), number_of(count)});
}
int CtrlSrv_SetTimerAfter(int ms, void (*run)(int, void *), void (*cancelled)(int, void *), void *request)
{
    return CanonMenu::now->call("CtrlSrv_SetTimerAfter", {uint32_t(ms), number_of(reinterpret_cast<void *>(run)),
                                                          number_of(reinterpret_cast<void *>(cancelled)), number_of(request)});
}
void dialog_redraw(struct dialog *dialog) { CanonMenu::now->call("dialog_redraw", {number_of(dialog)}); }
int dialog_refresh(struct dialog *dialog) { return CanonMenu::now->call("dialog_refresh", {number_of(dialog)}); }
}

// Canon keeps the address of such a function in the state of a page.
constexpr uint32_t FUNCTION_IN_A_STATE = PROGRAM + 0x101u;

#define HEARD(address) {address, reinterpret_cast<void *>( \
    +[](uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f) -> uint32_t { \
        return CanonMenu::now->call(#address, {uint32_t(a), uint32_t(b), uint32_t(c), \
                                               uint32_t(d), uint32_t(e), uint32_t(f)}); \
    })}

inline void place_canon_menu()
{
    canon_functions({
        HEARD(CANON_DIALOG_CREATE), HEARD(CANON_DIALOG_PASS_KEYS), HEARD(CANON_DIALOG_PLACE), HEARD(CANON_DIALOG_DELETE),
        HEARD(CANON_DIALOG_LISTS), HEARD(CANON_DIALOG_SET), HEARD(CANON_DIALOG_GET), HEARD(CANON_DIALOG_FOCUS),
        HEARD(CANON_DIALOG_LIST_VALUE), HEARD(CANON_DIALOG_LIST_GREY), HEARD(CANON_DIALOG_ITEM_VISIBLE),
        HEARD(CANON_DIALOG_MOVE), HEARD(CANON_PAGE_MAKE), HEARD(CANON_PAGE_DIALOG), HEARD(CANON_PAGE_TITLE),
        HEARD(CANON_PAGE_TITLE_DIALOG), HEARD(CANON_PAGE_MENU_FIELD), HEARD(CANON_PAGE_TOUCH),
        HEARD(CANON_PAGE_TOUCH_FIELDS), HEARD(CANON_PAGE_ROWS), HEARD(CANON_PAGE_ROW_EVENT), HEARD(CANON_PAGE_SHOW),
        HEARD(CANON_PAGE_REMOVE), HEARD(CANON_PAGE_LIST_OPENS), HEARD(CANON_PAGE_LIST_CLOSES), HEARD(CANON_PAGE_FRAMES),
        HEARD(CANON_PAGE_FOCUS), HEARD(CANON_TOUCH_STATE), HEARD(CANON_TOUCH_FIELDS), HEARD(CANON_TOUCH_IS_ON),
        HEARD(CANON_TOUCH_ONLY), HEARD(CANON_TOUCH_LOOK), HEARD(CANON_REASON_MAKE), HEARD(CANON_REASON_OPEN),
        HEARD(CANON_DRAWING_LOCK), HEARD(CANON_DRAWING_HOLD), HEARD(CANON_DRAWING_UNLOCK), HEARD(CANON_DRAWING_RESUME),
        HEARD(FUNCTION_IN_A_STATE),
    });
}

// Any call that a test does not expect makes it red.
class CanonMenuTest : public testing::Test {
protected:
    testing::StrictMock<CanonMenu> canon;

    void SetUp() override
    {
        program_place();
        place_canon_menu();
    }
};

#endif
