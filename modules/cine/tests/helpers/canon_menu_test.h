// The Canon-style menu on the model of Canon's (fake_canon_menu.h): a test does what the user does on its pages and
// looks at what is seen. The settings are plain numbers (fake_cine_settings.h). Rows and pages are named by the words
// on them.
#ifndef CINE_CANON_MENU_TEST_H
#define CINE_CANON_MENU_TEST_H
#include <map>
#include <string>
#include <vector>
#include "canon_test.h"
#include "fake_cine_settings.h"

extern "C" {
#include "cine_menu.h"

// The page Cine can say of a setting that its tool cannot work now
inline std::map<uint32_t, const char *> refused;
const char *cine_page_why_refused(uint32_t setting) { return refused.count(setting) ? refused[setting] : nullptr; }
}

// Events of Canon's, and the two answers to them: the page has used it, or it is for Canon
enum : uint32_t { MAIN_DIAL_LEFT = 0x824, MAIN_DIAL_RIGHT, TOP_DIAL_RIGHT = 0x820, TOP_DIAL_LEFT,
    REAR_DIAL_RIGHT = 0x81C };
enum : uint32_t { KEY_RIGHT = 0x80A, KEY_LEFT = 0x80C, KEY_UP = 0x80E, KEY_DOWN = 0x810, KEY_SET = 0x83C };
constexpr uint32_t FOR_CANON = 100, USED = 101;

// Rows that are pressed one after the other from the first page on. This one is the name of the second tab.
using Way = std::vector<const char *>;
constexpr char EXTENDED[] = "Extended Settings";

class CanonMenuTest : public CanonTest {
protected:
    void SetUp() override
    {
        CanonTest::SetUp();
        others[CINE_OTHER_ENTRY] = 1;
        others[CINE_OTHER_LINE] = CINE_LINE_MIDDLE;
    }
    // However Canon closes its menu, nothing of ours stays.
    void TearDown() override
    {
        canon_menu_closes();
        EXPECT_EQ(canon_dialogs(), 0u);
        EXPECT_FALSE(cine_video_page_is_busy());
        EXPECT_EQ(colors(), 1u) << "Canon's own colors are not back";
        CanonTest::TearDown();
    }

    // The worker comes every 20 ms.
    static void pass(uint32_t ticks)
    {
        while (ticks--)
            cine_video_page_tick();
    }
    static void open_menu()
    {
        pass(1);
        canon_menu_opens();
        EXPECT_TRUE(canon_entry());
    }
    static void open(const Way &way)
    {
        for (const char *name : way)
            if (name == EXTENDED)
                canon_event(MAIN_DIAL_RIGHT, 0, 0);
            else
                press(name);
    }
    static void press(const char *name) { canon_set(row(name).number); }
    static void choose(const char *name, uint32_t value)
    {
        press(name);
        canon_take(value);
    }

    static CanonItem &row(const char *name)
    {
        static CanonItem none;
        CanonItem *found = canon_row(name);
        EXPECT_NE(found, nullptr) << "no row " << name;
        return found ? *found : none;
    }
    static std::string value_of(const char *name) { return canon_value(&row(name)); }
    static uint32_t &colors() { return *canon_ram(CANON_MENU_COLOURS); }

    // CINE_PAGE_..., or CINE_PAGES: none of ours is the uppermost one
    static uint32_t page_now()
    {
        const uint32_t none = CINE_PAGES;
        const uint32_t page = canon_top() ? canon_top()->dialog->number - cine_live_table_number(LIVE_MENU_PAGE) : none;
        return page < none ? page : none;
    }
};

#endif
