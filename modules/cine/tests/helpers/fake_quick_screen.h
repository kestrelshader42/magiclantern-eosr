// The live picture with the quick row on it, as the user sees and uses it. All sources of the row, the page Cine and the menu are the real ones;
// Canon and Magic Lantern are models (fake_canon_menu.h, fake_magic_lantern.h).
#ifndef CINE_FAKE_QUICK_SCREEN_H
#define CINE_FAKE_QUICK_SCREEN_H
#include <gmock/gmock.h>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "canon_event_codes.h"
#include "canon_test.h"

extern "C" {
#include "cine_waveform.h"
#include "cine_menu.h"
#include "fake_magic_lantern.h"

const struct cine_canon cine_canon = [] {
    struct cine_canon table = {};
    table.read = canon_read;
    table.to_core = [](uint32_t) {};
    return table;
}();
}

constexpr uint32_t REAR = 0, FINDER = 1;
constexpr uint32_t LONG = 60;  // ticks: a little more than a second

// A camera in movie mode that has just been switched on, with no diagram and nothing chosen in the menu.
class QuickScreen : public CanonTest {
protected:
    using Settings = std::map<uint32_t, int>;  // CINE_SET_...: value on the page, where 1 is "on"

    explicit QuickScreen(uint32_t display) : display_(display) {}

    void SetUp() override
    {
        CanonTest::SetUp();
        ml_begin();
        cine_page_menu_add();
        for (uint32_t which = 0; which < CINE_SET_USER_2; which++)
            setting(which) = 0;
        other(CINE_OTHER_ENTRY) = 1;
        other(CINE_OTHER_LINE) = CINE_LINE_MIDDLE;
        change({{CINE_SET_QUICK_BAR, 1}, {CINE_SET_QUICK_HINT, 1}, {CINE_SET_QUICK_BUTTON, CINE_BUTTON_DOF},
                {CINE_SET_BUTTON_SWITCHES, CINE_SWITCHES_BAR}});
        ram(CANON_GUI_DISPLAY) = display_;
        ram(CANON_DOF_BUTTON) = BUTTONS;
        ram(ram(CINE_CANON_SETTINGS) + CANON_SETTING_MODE) = MOVIE_MODE;
        wait(80);
    }
    // The live picture goes, and nothing of ours is left behind.
    void TearDown() override
    {
        canon_menu_closes();
        ram(CANON_LIVE_VIEW_DIALOG) = 0;
        canon.spare = 20;
        wait(600);
        EXPECT_EQ(canon_dialogs(), 0u);
        EXPECT_EQ(canon.pages, 0u);
        CanonTest::TearDown();
    }

    // The worker, and then Canon's task
    static void wait(uint32_t ticks)
    {
        for (uint32_t tick = 0; tick < ticks; tick++) {
            cine_video_page_tick();
            cine_quick_row_tick();
            canon_timers();
        }
    }

    // ---- the camera ----
    static uint32_t &ram(uint32_t address) { return *canon_ram(address); }
    static int &setting(uint32_t which) { return *cine_page_setting_find(which); }
    static int &other(uint32_t which) { return *cine_page_extra_setting_find(which); }
    static void change(const Settings &to)
    {
        for (const auto &[which, value] : to)
            setting(which) = value;
    }
    static Settings all_settings()
    {
        Settings all;
        for (uint32_t which = 0; which < CINE_SETTINGS; which++)
            all[which] = setting(which);
        return all;
    }
    // What is different now
    static Settings changes_since(const Settings &before)
    {
        Settings changes;
        for (const auto &[which, value] : before)
            if (setting(which) != value)
                changes[which] = setting(which);
        return changes;
    }
    // The diagram is on the screen, at its usual place.
    static void show_diagram(uint32_t choice)
    {
        const uint16_t sizes[][3] = CINE_SIZES;
        ASSERT_EQ(cine_plan_make(choice, sizes[0][0], sizes[0][1], ram(CANON_GUI_DISPLAY), &cine_waveform_state.plan), 1u);
        cine_waveform_state.shown = 1;
        wait(12);
    }

    // ---- what the user sees ----
    static bool row_is_on_screen() { return cine_quick_row_state.live.dialog != 0; }
    static std::vector<CanonItem> items()
    {
        if (!row_is_on_screen())
            return {};
        const struct canon_dialog *const dialog = canon_dialog_at(cine_quick_row_state.live.dialog);
        return {dialog->item, dialog->item + dialog->items};
    }
    struct Button {
        std::string words;  // both lines, as "Wave- form"
        CanonItem at;
    };
    static bool is_button(const CanonItem &item) { return item.kind == RECTANGLE && canon_form_value(&item, ROUND, 0); }
    static std::vector<Button> all_buttons()
    {
        std::vector<Button> buttons;
        for (const CanonItem &item : items())
            if (is_button(item))
                buttons.push_back({"", item});
            else if (item.kind == TEXT && !buttons.empty())
                buttons.back().words += (buttons.back().words.empty() ? "" : " ") + std::string(canon_word(&item));
        return buttons;
    }
    // Their words in the order of the row. The symbol has none.
    static std::vector<std::string> buttons()
    {
        std::vector<std::string> words;
        for (const Button &button : all_buttons())
            if (!button.words.empty())
                words.push_back(button.words);
        return words;
    }
    // A black ground, so that a diagram below the row is not seen through it
    static bool has_ground()
    {
        for (const CanonItem &item : items())
            if (item.kind == RECTANGLE && canon_form_value(&item, INSIDE, 0) == BLACK && !is_button(item))
                return true;
        return false;
    }

    // ---- a finger ----
    static uint32_t touch(uint32_t code, Spot at)
    {
        ram(OUTER) = 0;
        ram(OUTER + 4) = RECORD;
        ram(RECORD) = code - FINGER_DOWN;
        ram(RECORD + 8) = 1;
        ram(RECORD + 16) = point_on_screen(at);
        return send(code, OUTER, 12);
    }
    // 1: ours
    static uint32_t tap(Spot at)
    {
        const uint32_t ours = touch(FINGER_DOWN, at);
        wait(3);
        touch(FINGER_UP, at);
        wait(12);
        return ours;
    }
    static Spot place_of(const std::string &words)
    {
        for (const Button &button : all_buttons())
            if (button.words == words)
                return {static_cast<uint32_t>(button.at.x + button.at.w / 2), static_cast<uint32_t>(button.at.y + button.at.h / 2)};
        ADD_FAILURE() << "there is no button " << words;
        return {};
    }
    static uint32_t press(const std::string &words) { return tap(place_of(words)); }

    // ---- keys ----
    static uint32_t key(uint32_t code, uint32_t kind = NEW) { return send(code, kind, 1); }
    static void hold_dof_button(uint32_t ticks)
    {
        ram(BUTTON_WORD) = 1u << 24;
        wait(ticks);
        ram(BUTTON_WORD) = 0;
        wait(12);
    }
    // One step of a dial, as an event of the row's dialog
    static uint32_t turn_dial(uint32_t event)
    {
        const uint32_t dialog = cine_quick_row_state.live.dialog;
        const uint32_t answer = canon_dialog_at(dialog)->event(dialog, 0, event, 0, 0);
        wait(3);
        return answer;
    }
    static uint32_t focus() { return cine_quick_row_button_at(cine_quick_row_state.live.drawn[1], cine_quick_row_state.focus); }
    static void press_set()
    {
        key(SET);
        wait(3);
        key(SET_FREE);
        wait(12);
    }
    // The dial goes to the button, and SET presses it.
    static void choose(uint32_t button)
    {
        for (uint32_t place = 0; place < QUICK_PLACES && focus() != button; place++) {
            turn_dial(LIVE_DIAL_FIRST);
            wait(5);
        }
        ASSERT_EQ(focus(), button);
        press_set();
    }

    static constexpr uint32_t BUTTONS = 0x60000, BUTTON_WORD = BUTTONS + 0xE0, OUTER = 0x70000, RECORD = 0x71000;

private:
    static constexpr uint32_t MOVIE_MODE = 0x14;
    static constexpr uint32_t RECTANGLE = 10, TEXT = 14, ROUND = 0x0D, INSIDE = 0x10, BLACK = 0x40000002;  // in Canon's descriptions
    static uint32_t send(uint32_t code, uint32_t a, uint32_t b)
    {
        const uint32_t slot[4] = {0, code, a, b};
        return cine_quick_event_claim(slot, ml.menu_open);
    }
    const uint32_t display_;
};

class QuickRowOnRearScreen : public QuickScreen {
protected:
    QuickRowOnRearScreen() : QuickScreen(REAR) {}

    static constexpr Spot SYMBOL = {QUICK_SYMBOL_LEFT + 36, QUICK_SYMBOL_TOP + 28};
    static void open(uint32_t row = QUICK_FIRST)
    {
        tap(SYMBOL);
        cine_quick_row_state.row = row;
        wait(12);
    }
};

class QuickRowInViewfinder : public QuickScreen {
protected:
    QuickRowInViewfinder() : QuickScreen(FINDER) {}

    static void open(uint32_t row = QUICK_FIRST)
    {
        hold_dof_button(LONG);
        if (row != QUICK_FIRST) {
            cine_quick_row_state.row = row;
            wait(12);
        }
    }
};

#endif
