// The camera for the rows of the two Cine self-tests. On top of fake_testkit_camera.h it has what they work with: the tools of the page Cine
// over the live picture, clips, Canon's pages and buttons, the quick row, and a user who presses what the screen asks for, or does not.
//
// All of it works, and time passes only while the self-test sleeps. A test lets one tool fail (fault), or something else come in the way.
#ifndef CINE_FAKE_SELFTEST_CAMERA_H
#define CINE_FAKE_SELFTEST_CAMERA_H
#include "fake_testkit_camera.h"

extern "C" {
#include "cine_markers.h"
#include "cine_menu.h"
#include "cine_menu_hooks.h"
#include "cine_menu_settings.h"
#define _Static_assert static_assert  // its name in C
#include "cine_panel.h"
#undef _Static_assert
#include "cine_quick.h"
#include "cine_selftest.h"
struct cine_opening cine_opening;
struct cine_waveform_state cine_waveform_state;
struct cine_drawn cine_drawn;
struct cine_false_color cine_false_color;
struct cine_markers cine_markers;
struct cine_playback cine_playback;
struct cine_canon_histogram cine_canon_histogram;
struct quick_row_state cine_quick_row_state;
struct quick_touch_state cine_quick_touch_state;
struct quick_menu_state cine_quick_menu_state;
volatile uint32_t cine_selected_line, cine_position[CINE_PLACES], cine_settings_changes;
}

// What a tool does not do.
enum class Fault {
    NONE,
    // the unit
    OPENING_REFUSED, UNIT_WITHOUT_POWER, OPENING_NOT_ANSWERED, COUNTS_UNASKED, UNIT_STAYS_OPEN, UNIT_USED_WHILE_OFF, WRONG_CORE,
    // diagrams
    DIAGRAM_MISSING, DIAGRAM_GOES_AWAY, FULL_SIZE_MISSING, NO_NEW_MAPS, HALF_OF_THE_MAPS, MARK_MISSING, OTHER_LINE,
    DIAGRAM_MISSING_LATE_IN_CLIP, DIAGRAM_MISSING_AFTER_CLIP, DIAGRAM_OVER_OTHER_PAGES,
    // false color and markers
    COLORS_MISSING, COLORS_STAY, MARKERS_MISSING, MARKERS_STAY, MARKERS_NOT_DRAWN, ONLY_FIRST_MARKERS_DRAWN, BOTH_MISSING_IN_CLIP,
    // Canon's histogram
    HISTOGRAM_STAYS, HISTOGRAM_LOST, HISTOGRAM_GOES, HISTOGRAM_NOWHERE,
    // the Canon-style menu
    ENTRY_MISSING, PAGE_MISSING, PAGE_GOES,
    // the quick row
    SYMBOL_MISSING, SYMBOL_DEAD, BUTTONS_DEAD, DIAGRAM_NOT_MOVED, DIAGRAM_NOT_BACK, ROW_STAYS, HELD_BUTTON_DEAD, PANEL_MISSING, PANEL_LINE_DEAD, PANEL_STAYS,
    // playback
    STILL_DIAGRAM_MISSING, STILL_DIAGRAM_STAYS,
};

constexpr uint32_t EVERY_TYPE = ~0u;
constexpr int ANY_BUTTON = 0x77;
constexpr int NEVER = 0;

class SelftestCamera : public CheckCamera {
public:
    // ---- what a test changes ----

    Fault fault = Fault::NONE;
    uint32_t faulty_type = EVERY_TYPE;     // only this type of diagram has the fault
    int picture_ms = 10;                   // from one live picture to the next
    bool live_picture_stands_still = false;
    int viewfinder_until = 0;              // so long somebody comes to the viewfinder and goes, again and again
    int clip_begins_after = 500;           // ms after REC. The camera says that a clip begins,
    bool clip_comes_as_a_surprise = false; // or says nothing before it records
    int clip_ends_after = NEVER;           // Canon ends it by itself, in ms,
    uint32_t clip_memory = 0;              // when so many percent of its memory for it are in use
    bool clip_goes_first = false;          // a slow card: no diagram in a clip
    int mb_per_second = 0;                 // that the card loses while the clip runs
    bool user_is_there = false;            // and presses the button that the screen asks for,
    int user_presses_instead = 0;          // or this one, once
    std::function<void()> on_clip_begins = [] {}, on_clip_records = [] {}, on_info_page = [] {}, on_moment = [] {};

    // Canon's words.
    uint32_t &display = canon.words[CINE_DISPLAY];
    uint32_t &clip = canon.words[CINE_CLIP];  // 1: begins, 3: records, 2: ends
    uint32_t &info_page = canon.words[CANON_INFO_PAGE];
    uint32_t &playback_page = canon.words[CINE_PLAYBACK_PAGE];
    uint32_t &pictures_on_card = canon.words[CINE_PLAYBACK_PICTURES];
    uint32_t page_without_symbol = 0;         // of INFO

    // ---- what a test looks at ----

    int clips = 0, longest_clip = 0;  // ms
    int stops = 0;                    // of the live view
    int menu_pages = 0;               // of the Canon-style menu that were opened
    int wrong_saves = 0;              // so often the settings file would have got a value of the test
    uint32_t entry_wanted = 0, row_wanted = 0;
    std::vector<int> received_in_long_clip;  // buttons that Canon got while the hint was there
    int settings[CINE_SETTINGS], others[CINE_OTHERS];

    SelftestCamera()
    {
        now_used = this;
        diagram = colors = 0;
        markers = false;
        info_page = pictures_on_card = 1;
        for (int i = 0; i < SETTINGS; i++) {
            *setting(i) = users_value(i);
            saved_from[i] = setting(i);
        }
        clock.passes = [this](int ms) { moment(ms); };
        canon.gets = [this](int code) { button_received(code); };
        on_stop = [this] { stop_wanted = true; };
        on_want = [this] { waveform_wanted(); };
        on_markers = [this] { markers_wanted(); };
    }
    inline static SelftestCamera *now_used;

    // This button does nothing when the test presses it.
    void button_is_dead(int code) { canon.dead = {code, code + 1}; }

    bool settings_are_the_users() const
    {
        for (int i = 0; i < SETTINGS; i++)
            if (saved_from[i] != const_cast<SelftestCamera *>(this)->setting(i) || *saved_from[i] != users_value(i))
                return false;
        return true;
    }

    // ---- what the functions below ask ----

    bool stop_is_pending() const { return stop_wanted; }
    bool menu_page_is_open() const { return menu_page; }
    uint32_t still_reason() const { return clip_goes_first && clip ? CINE_CLIP_FIRST : fault == Fault::DIAGRAM_MISSING ? CINE_NO_MAP : CINE_FINE; }

    // Page 1 of INFO has Canon's histogram, and a diagram of more than the normal size lies over it.
    uint32_t histogram_state() const
    {
        if (info_page != 1 || !lv || (fault == Fault::HISTOGRAM_NOWHERE && choice))
            return CINE_HISTOGRAM_NONE;
        return histogram_is_away ? CINE_HISTOGRAM_HIDDEN : CINE_HISTOGRAM_SHOWN;
    }

    void menu_wanted(uint32_t entry, uint32_t row)
    {
        stop_wanted |= entry && !entry_wanted;
        entry_wanted = entry;
        row_wanted = row;
    }
    // The button Menu of the quick row: it presses MENU, and our page opens in Canon's menu.
    void menu_opens()
    {
        cine_quick_menu_state.wanted = 1;
        clock.after(200, [this] {
            if (canon.dead.empty() || canon.dead[0] != CINE_KEY_MENU)
                canon.button(CINE_KEY_MENU);
        });
    }

    void save_from(const int *from, int *to)
    {
        const auto found = std::find(std::begin(saved_from), std::end(saved_from), from);
        ASSERT_NE(found, std::end(saved_from)) << "the settings file does not take a setting from there";
        *found = to;
    }

    void finger_down(uint32_t x, uint32_t y) { finger_x = x, finger_y = y; }
    void finger_moves(uint32_t x, uint32_t y)
    {
        if (cine_quick_row_state.free && x + 40 < finger_x && fault != Fault::DIAGRAM_NOT_MOVED)
            others[CINE_OTHER_PLACE_WAVEFORM] = CINE_PLACE(x, y);
    }
    void finger_up(uint32_t x, uint32_t y)
    {
        if (x == finger_x && y == finger_y)
            tapped(x, y);
    }

    // The buttons of the quick row, in two lines.
    static constexpr uint8_t BUTTONS[] = {QUICK_OFF, QUICK_WAVE, QUICK_VECT, QUICK_NONE, QUICK_NONE, QUICK_NONE, QUICK_LOCK, QUICK_SIZE, QUICK_MENU};

private:
    static constexpr int SETTINGS = CINE_SETTINGS + CINE_OTHERS;
    const int *saved_from[SETTINGS];
    bool stop_wanted = false, histogram_is_away = false, menu_page = false, clip_is_due = false;
    int view_back_at = 0, shown_at = 0, clip_began = 0, written_at = 0, set_down_at = 0, panel_until = 0, asked_since = 0;
    int marker_sets = 0;
    uint32_t last_choice = 0, last_diagram = 0;
    uint32_t finger_x = 0, finger_y = 0;

    static int users_value(int i) { return i < CINE_SETTINGS ? i : 100 + i - CINE_SETTINGS; }
    int *setting(int i) { return i < CINE_SETTINGS ? &settings[i] : &others[i - CINE_SETTINGS]; }

    void moment(int ms)
    {
        EXPECT_LE(stays_awake, 1);
        for (const int line : {Screen::TITLE, Screen::TEXT, Screen::LAST})  // 46 letters are as wide as the screen
            EXPECT_THAT(screen.lines[line], testing::SizeIs(testing::Le(46u)));
        stop_live_view_when_asked();
        if (mb_per_second && clip == CINE_CLIP_RECORDS && clock.now / 1000 != (clock.now - ms) / 1000)
            free_mb -= mb_per_second;
        tools_follow(ms);
        for (int i = 0; i < SETTINGS; i++)  // Magic Lantern can save them at any time
            wrong_saves += *saved_from[i] != users_value(i);
        on_moment();
        user_presses_what_is_asked();
        tools_follow(0);
    }

    // ---- live view, playback and Canon's menu ----

    static bool view_is_open() { return lv && !gui_mode; }

    void view_closes(int mode)
    {
        gui_mode = mode;
        lv = 0;
        cine_waveform_state.state = CINE_CLOSED;
        cine_waveform_state.shown = 0;
        unit_open = false;
    }

    // Canon asks our hook whether the unit opens with it.
    void view_opens()
    {
        lv = 1;
        gui_mode = 0;
        cine_opening.answered += fault != Fault::OPENING_NOT_ANSWERED;
        const bool yes = diagram && fault != Fault::OPENING_REFUSED && fault != Fault::UNIT_WITHOUT_POWER;
        if (yes)
            cine_opening.given = cine_opening.answered;
        cine_opening.why = fault == Fault::UNIT_WITHOUT_POWER ? CINE_NO_POWER : CINE_NO_MAP;
        unit_open = yes || fault == Fault::UNIT_STAYS_OPEN;
        cine_waveform_state.state = unit_open ? CINE_READY : CINE_CLOSED;
        shown_at = clock.now + 300;
    }

    // Canon's menu is there for a moment.
    void stop_live_view_when_asked()
    {
        if (stop_wanted && !view_back_at && view_is_open() && !clip) {
            view_closes(GUIMODE_MENU);
            view_back_at = clock.now + 700;
        } else if (view_back_at && clock.now >= view_back_at) {
            view_back_at = 0;
            stop_wanted = false;
            ++stops;
            view_opens();
        }
    }

    void menu_page_opens()
    {
        if (gui_mode != GUIMODE_MENU)
            return;
        ++menu_pages;
        menu_page = fault != Fault::PAGE_MISSING;
        if (fault == Fault::PAGE_GOES)
            clock.after(1000, [this] { menu_page = false; });
    }

    // ---- buttons ----

    void button_received(int code)
    {
        if (cine_selftest_has_clip_hint())
            received_in_long_clip.push_back(code);
        switch (code) {
        case CINE_KEY_PLAY: play_pressed(); break;
        case CINE_KEY_MENU: menu_pressed(); break;
        case CINE_KEY_INFO: info_pressed(); break;
        case CINE_KEY_REC: rec_pressed(); break;
        case CINE_KEY_SET: set_down_at = clock.now; break;
        case CINE_KEY_SET + 1: set_released(); break;
        }
    }
    void play_pressed()
    {
        if (gui_mode == GUIMODE_PLAY)
            view_opens();
        else if (view_is_open())
            view_closes(GUIMODE_PLAY);
    }
    void menu_pressed()
    {
        if (view_back_at)
            return;
        if (menu_page) {
            menu_page = false;
        } else if (gui_mode == GUIMODE_MENU) {
            view_opens();
        } else {
            view_closes(GUIMODE_MENU);
            if (cine_quick_menu_state.wanted && entry_wanted)
                clock.after(800, [this] { menu_page_opens(); });
        }
    }
    void info_pressed()
    {
        if (gui_mode == GUIMODE_PLAY) {
            playback_page = (playback_page + 1) % 4;
        } else if (view_is_open()) {
            info_page = (info_page + 1) % 4;
            on_info_page();
        }
    }
    void rec_pressed()
    {
        if (clip == CINE_CLIP_RECORDS)
            clip_ends();
        else if (view_is_open() && !clip && !clip_is_due)
            clip_begins();
    }
    // Held for a second it switches what the user has chosen.
    void set_released()
    {
        if (clock.now - set_down_at < 1000 || !row_wanted || settings[CINE_SET_QUICK_BUTTON] != CINE_BUTTON_SET || fault == Fault::HELD_BUTTON_DEAD)
            return;
        const int what = settings[CINE_SET_BUTTON_SWITCHES];
        if (what == CINE_SWITCHES_BAR)
            cine_quick_row_state.row = cine_quick_row_state.row ? QUICK_CLOSED : QUICK_FIRST;
        else
            settings[what == CINE_SWITCHES_COLOUR ? CINE_SET_FALSE_COLOR : CINE_SET_MARKERS] ^= 3;
    }

    bool screen_asks_for(const char *name)
    {
        const std::string text = screen.lines[Screen::TEXT] + screen.lines[Screen::LAST];
        return text.find("Please press " + std::string(name)) != std::string::npos;
    }
    // Half a second later.
    void user_presses_what_is_asked()
    {
        const int asked = screen_asks_for("PLAY") ? CINE_KEY_PLAY : screen_asks_for("MENU") ? CINE_KEY_MENU
            : screen_asks_for("REC") ? CINE_KEY_REC : screen_asks_for("INFO") ? CINE_KEY_INFO : 0;
        if (!asked || !user_is_there) {
            asked_since = 0;
        } else if (!asked_since) {
            asked_since = clock.now;
        } else if (clock.now - asked_since > 500) {
            asked_since = 0;
            screen.lines.clear();
            const int pressed = user_presses_instead ? user_presses_instead : asked;
            user_is_there = !user_presses_instead;
            canon.button(pressed);
        }
    }

    // ---- clips ----

    void clip_begins()
    {
        clip_is_due = true;
        clip = !clip_comes_as_a_surprise;
        cine_waveform_state.clip_most = 0;
        clock.after(clip_begins_after, [this] { clip_records(); });
        on_clip_begins();
    }
    void clip_records()
    {
        clip_is_due = false;
        clip = CINE_CLIP_RECORDS;
        ++clips;
        clip_began = clock.now;
        if (clip_ends_after != NEVER)
            clock.after(clip_ends_after, [this] { canon_ends_clip(); });
        on_clip_records();
    }
    void canon_ends_clip()
    {
        if (clip != CINE_CLIP_RECORDS)
            return;
        cine_waveform_state.clip_most = clip_memory;
        clip_ends();
    }
    void clip_ends()
    {
        clip = 2;
        clock.after(300, [this] {
            clip = 0;
            written_at = clock.now + 1000;
            longest_clip = std::max(longest_clip, clock.now - clip_began);
            free_mb -= (clock.now - clip_began) / 1000 * 4;
        });
    }

    // ---- the tools over the picture ----

    void waveform_wanted()
    {
        if (diagram && !unit_open && view_is_open() && !clip)
            stop_wanted = true;
        if (choice != last_choice || diagram != last_diagram)
            shown_at = clock.now + 300;
        last_choice = choice;
        last_diagram = diagram;
    }
    void markers_wanted()
    {
        marker_sets += markers;
        cine_markers.drawn_before = cine_markers.drawn;
    }

    void tools_follow(int ms)
    {
        RECORDING = clip != 0;
        busy = clock.now < written_at;
        if (viewfinder_until)
            display = clock.now < viewfinder_until ? clock.now / 4000 & 1 : 0;
        const bool there = diagram_is_there();
        unit_follows(ms, there);
        processor_follows(there);
        histogram_follows(there);
        colors_and_markers_follow();
        quick_row_follows();
        playback_follows();
    }

    uint32_t type() const { return CINE_CHOICE_TYPE(choice); }
    bool is_drawn_by_processor() const { return type() >= CINE_HISTOGRAM; }
    bool is_wanted() const { return (diagram & 3) == CINE_WANT_SHOW; }
    bool has(Fault this_one) const { return fault == this_one && (faulty_type == EVERY_TYPE || faulty_type == type()); }

    bool diagram_is_there() const
    {
        const int now = clock.now;
        if (!view_is_open() || !idle || !is_wanted() || now < shown_at || !(unit_open || is_drawn_by_processor()) || (clip && clip_goes_first))
            return false;
        switch (has(fault) ? fault : Fault::NONE) {
        case Fault::DIAGRAM_MISSING: return false;
        case Fault::DIAGRAM_GOES_AWAY: return now <= shown_at + 1200;
        case Fault::FULL_SIZE_MISSING: return CINE_CHOICE_SIZE(choice) != CINE_SIZE_FULL;
        case Fault::DIAGRAM_MISSING_LATE_IN_CLIP: return clip != CINE_CLIP_RECORDS || now - clip_began <= 200000;
        case Fault::DIAGRAM_MISSING_AFTER_CLIP: return !clips || clip;
        default: return true;
        }
    }

    bool new_maps_come() const { return !has(Fault::NO_NEW_MAPS) || clock.now <= shown_at + (is_drawn_by_processor() ? 0 : 500); }

    // Half of the maps: in all of the twenty short looks after a stop, but not in the last one, which is long enough to see it alone.
    int maps_for(int pictures)
    {
        const std::string &text = screen.lines[Screen::TEXT];
        const bool half = fault == Fault::HALF_OF_THE_MAPS && text.find("Live view ") == 0 && text.find("Live view 20") != 0;
        return half ? pictures / 2 : pictures;
    }

    void unit_follows(int ms, bool there)
    {
        struct cine_waveform_state &unit = cine_waveform_state;
        const int pictures = lv && !live_picture_stands_still ? clock.now / picture_ms - (clock.now - ms) / picture_ms : 0;
        unit.passed += pictures;
        unit.pictures += pictures;
        unit.shown = (there && !is_drawn_by_processor()) || (fault == Fault::DIAGRAM_OVER_OTHER_PAGES && !lv && is_wanted());
        unit.choice = choice;
        unit.maps = there ? unit.maps + 3 : 0;
        if (there && !is_drawn_by_processor() && new_maps_come())
            unit.done += maps_for(pictures);
        unit.done += fault == Fault::COUNTS_UNASKED && (diagram & 3) == CINE_WANT_ONLY_OPEN;
        unit.done += fault == Fault::UNIT_USED_WHILE_OFF && !diagram && lv;
        unit.elsewhere += fault == Fault::WRONG_CORE;
        unit.plan.layer[CINE_LAYER_DISPLAY] = display;
        unit.plan.home[0] = 300;
        const bool stays_away = fault == Fault::DIAGRAM_NOT_BACK && unit.plan.layer[CINE_LAYER_X] == 200;
        unit.plan.layer[CINE_LAYER_X] = cine_position[CINE_MOVES_WAVEFORM] || stays_away ? 200 : 300;
        unit.plan.line = cine_plan_line(cine_selected_line, 1080) + (fault == Fault::OTHER_LINE);
    }

    void processor_follows(bool there) const
    {
        cine_drawn.shown = there && is_drawn_by_processor();
        cine_drawn.display = display;
        cine_drawn.choice = choice;
        cine_drawn.maps += cine_drawn.shown && new_maps_come();
    }

    void histogram_follows(bool there)
    {
        const bool covered = there && (CINE_CHOICE_SIZE(choice) != 0 || fault == Fault::HISTOGRAM_GOES) && fault != Fault::HISTOGRAM_STAYS;
        histogram_is_away = info_page == 1 && (covered || (histogram_is_away && fault == Fault::HISTOGRAM_LOST));
        cine_markers.mark = there && ((choice & CINE_SPOT) || type() == CINE_SELECT) && fault != Fault::MARK_MISSING;
    }

    void colors_and_markers_follow() const
    {
        const bool missing = clip && fault == Fault::BOTH_MISSING_IN_CLIP;
        const bool painted = view_is_open() && (colors & 3) && fault != Fault::COLORS_MISSING && !missing;
        cine_false_color.shown = painted || (fault == Fault::COLORS_STAY && cine_false_color.shown);
        cine_false_color.used[0] = cine_false_color.used[1] = cine_false_color.shown;
        const bool seen = lv && markers && fault != Fault::MARKERS_MISSING && !missing;
        cine_markers.why = seen ? MARKERS_SEEN : MARKERS_NOT_WANTED;
        cine_markers.boxes = seen || (fault == Fault::MARKERS_STAY && cine_markers.boxes) ? 9 : 0;
        const bool drawn = fault != Fault::MARKERS_NOT_DRAWN && !(fault == Fault::ONLY_FIRST_MARKERS_DRAWN && marker_sets > 1);
        cine_markers.drawn += cine_markers.boxes && drawn;
    }

    void playback_follows() const
    {
        const bool there = gui_mode == GUIMODE_PLAY && is_wanted() && pictures_on_card && playback_page != 2 && fault != Fault::STILL_DIAGRAM_MISSING;
        cine_playback.wanted = choice;
        cine_playback.shown = there || (fault == Fault::STILL_DIAGRAM_STAYS && cine_playback.shown && diagram);
        cine_playback.why = fault == Fault::STILL_DIAGRAM_MISSING ? CINE_NO_PICTURE : CINE_FINE;
    }

    // ---- the quick row ----

    void quick_row_follows()
    {
        struct quick_row_state &quick = cine_quick_row_state;
        const bool panel_is_over = quick.row == QUICK_PANEL && clock.now >= panel_until && fault != Fault::PANEL_STAYS;
        if (quick.closing || !row_wanted || panel_is_over)
            quick.row = quick.closing = quick.free = 0;
        const bool there = lv && row_wanted && info_page != page_without_symbol && !display && (settings[CINE_SET_QUICK_BAR] || quick.row)
            && fault != Fault::SYMBOL_MISSING;
        quick.live.dialog = there || (fault == Fault::ROW_STAYS && quick.live.dialog);
        quick.live.drawn[1] = quick.row == QUICK_PANEL ? CINE_PANEL_WORD | 9 : quick.row;
        quick.live.drawn[3] = cine_settings_changes;
        uint32_t *const box = const_cast<uint32_t *>(cine_quick_touch_state.box);
        box[QUICK_AT_SYMBOL] = there && settings[CINE_SET_QUICK_BAR]
            ? QUICK_BOX(QUICK_SYMBOL_LEFT, QUICK_SYMBOL_TOP, QUICK_WIDTH, QUICK_SYMBOL_HEIGHT) : 0;
        box[QUICK_AT_ROW] = there && quick.row && quick.row != QUICK_PANEL;
        box[QUICK_AT_PANEL] = quick.row == QUICK_PANEL ? QUICK_BOX(100, 100, CINE_PANEL_WIDTH, 240) : 0;
        box[QUICK_AT_DIAGRAM] = quick.free ? QUICK_BOX(400, 200, 100, 100) : 0;
    }

    void tapped(uint32_t x, uint32_t y)
    {
        const uint32_t row = cine_quick_row_state.row;
        const bool at_symbol = x >= QUICK_SYMBOL_LEFT && y >= QUICK_SYMBOL_TOP;
        const bool at_fourth_line = x > 100 && y >= 100 + 4 * CINE_PANEL_PITCH && y < 100 + 5 * CINE_PANEL_PITCH;
        const bool at_buttons = x < QUICK_RIGHT && y >= QUICK_UPPER_TOP && y < QUICK_TOP + QUICK_HEIGHT;
        if (row == QUICK_CLOSED && at_symbol && fault != Fault::SYMBOL_DEAD)
            cine_quick_row_state.row = QUICK_FIRST;
        else if (row == QUICK_PANEL && at_fourth_line && fault != Fault::PANEL_LINE_DEAD)
            cine_setting_choose(CINE_SET_WAVEFORM_SIDE, !settings[CINE_SET_WAVEFORM_SIDE]);
        else if (row == QUICK_FIRST && at_buttons && fault != Fault::BUTTONS_DEAD)
            button_tapped(BUTTONS[(y < QUICK_TOP ? std::size(BUTTONS) : QUICK_LINE_PLACES) - 1 - (QUICK_RIGHT - x) / QUICK_WIDTH]);
    }
    void button_tapped(uint32_t button)
    {
        if (button == QUICK_VECT)
            settings[CINE_SET_SCOPE_KIND] = CINE_KIND_VECTOR;
        if (button == QUICK_WAVE)
            settings[CINE_SET_SCOPE_KIND] = CINE_KIND_WAVEFORM;
        if (button == QUICK_LOCK)
            cine_quick_row_state.free = 1;
        if (button == QUICK_MENU && clip && fault != Fault::PANEL_MISSING) {
            cine_quick_row_state.row = QUICK_PANEL;
            panel_until = clock.now + 8000;
        }
    }
};

// ---- the functions that the rows call ----

static SelftestCamera &selftest_camera() { return *SelftestCamera::now_used; }

static struct menu_entry *menu_entries;  // the two rows of the page Debug
static std::string menu_value;
static bool interrupts_are_off;
static const struct cine_row panel_rows[4] = {};

extern "C" {
int lv_stop_pending(void) { return selftest_camera().stop_is_pending(); }
uint32_t cine_waveform_status(void) { return selftest_camera().still_reason(); }
uint32_t cine_false_color_status(void) { return CINE_FINE; }
uint32_t cine_markers_status(void) { return CINE_FINE; }
uint32_t cine_waveform_stack_left(void) { return 4000; }
uint32_t cine_memory_why_not(void) { return selftest_camera().canon.words[CINE_MEMORY_SET]; }
uint32_t cine_plan_line(uint32_t place, uint32_t) { return place / 100; }
uint32_t cine_canon_histogram_is_covered(uint32_t choice) { return CINE_CHOICE_SIZE(choice) != 0; }
uint32_t cine_canon_histogram_state_read(void) { return selftest_camera().histogram_state(); }
const char *cine_reason_text(uint32_t why)
{
    static char text[20];
    snprintf(text, sizeof(text), why ? "reason %u" : "", why);
    return text;
}

int *cine_page_setting_find(uint32_t setting) { return &selftest_camera().settings[setting]; }
int *cine_page_extra_setting_find(uint32_t other) { return &selftest_camera().others[other]; }
uint32_t cine_position_read(uint32_t which) { return selftest_camera().others[CINE_OTHER_PLACE_WAVEFORM + which]; }
uint32_t cine_setting_read(uint32_t setting) { return selftest_camera().settings[setting]; }
uint32_t cine_setting_allowed_count(uint32_t setting) { return setting == CINE_SET_SCOPE_OPACITY ? 6 : 2; }
void cine_setting_choose(uint32_t setting, uint32_t value)
{
    selftest_camera().settings[setting] = value;
    cine_settings_changes = cine_settings_changes + 1;
}
void cine_page_config_redirect(const int *from, int *to) { selftest_camera().save_from(from, to); }

void cine_menu_want(uint32_t entry, uint32_t row) { selftest_camera().menu_wanted(entry, row); }
uint32_t cine_menu_is_hooked(void) { return selftest_camera().entry_wanted && selftest_camera().fault != Fault::ENTRY_MISSING; }
uint32_t cine_menu_status(void) { return CINE_FINE; }
uint32_t cine_video_page_is_open(void) { return selftest_camera().menu_page_is_open(); }
void cine_quick_menu_open(void) { selftest_camera().menu_opens(); }
uint32_t cine_quick_menu_is_busy(void) { return 0; }

uint32_t cine_quick_row_places_count(uint32_t) { return std::size(SelftestCamera::BUTTONS); }
uint32_t cine_quick_row_button_at(uint32_t, uint32_t place) { return SelftestCamera::BUTTONS[place]; }
const struct cine_row *cine_video_panel_row(uint32_t, uint32_t n) { return n < std::size(panel_rows) ? &panel_rows[n] : nullptr; }
uint32_t cine_video_panel_setting(const struct cine_row *row)
{
    static const uint32_t which[] = {CINE_NOTHING, CINE_SET_SCOPE_REAR, CINE_SET_SCOPE_OPACITY, CINE_SET_WAVEFORM_SIDE};
    return which[row - panel_rows];
}
const char *cine_video_panel_reason(const struct cine_row *) { return nullptr; }

uint32_t cli(void)
{
    EXPECT_FALSE(interrupts_are_off);
    interrupts_are_off = true;
    return 5;
}
void sei(uint32_t before)
{
    EXPECT_EQ(before, 5u) << "not what cli() has answered";
    interrupts_are_off = false;
}
uint32_t cine_quick_touch_claim(const volatile uint32_t *slot)
{
    EXPECT_TRUE(interrupts_are_off) << "Canon's task could come in between";
    const uint32_t *const outer = reinterpret_cast<const uint32_t *>(uintptr_t{slot[2]});
    const uint32_t *const record = reinterpret_cast<const uint32_t *>(uintptr_t{outer[1]});
    const uint32_t x = (record[4] & 0xFFFF) * 720 / CANON_TOUCH_WIDTH, y = (record[4] >> 16) * 480 / CANON_TOUCH_HEIGHT;
    enum { DOWN = 0xBF, UP, MOVES };
    if (slot[1] == DOWN)
        selftest_camera().finger_down(x, y);
    else if (slot[1] == MOVES)
        selftest_camera().finger_moves(x, y);
    else
        selftest_camera().finger_up(x, y);
    return 1;
}

void menu_add(const char *page, struct menu_entry *entries, int count)
{
    EXPECT_STREQ(page, "Debug");
    EXPECT_EQ(count, 2);
    menu_entries = entries;
}
void menu_set_value(const char *format, ...)
{
    va_list values;
    va_start(values, format);
    menu_value = printed(format, values);
    va_end(values);
}
}

// ---- the runs ----

inline struct cine_selftest_row row_of(void (*run)(int), int with, int seconds = 20) { return {"Row", run, with, seconds}; }

// A row that only the long self-test has.
inline struct cine_selftest_row long_row(const char *name)
{
    for (int i = 0; i < cine_selftest_long_count; i++)
        if (!strcmp(cine_selftest_long_rows[i].name, name))
            return {"Row", cine_selftest_long_rows[i].run, cine_selftest_long_rows[i].with, cine_selftest_long_rows[i].seconds};
    return {"no such row", nullptr, 0, 0};
}

// A row with something that is not as it should be, and what the row says then.
struct RowCase {
    const char *name;
    struct cine_selftest_row row;
    Fault fault;
    const char *says;
    uint32_t type;
};
inline RowCase row_case(const char *name, struct cine_selftest_row row, Fault fault, const char *says, uint32_t type = EVERY_TYPE)
{
    return {name, row, fault, says, type};
}

struct RowSituation {
    const char *name;
    struct cine_selftest_row row;
    void (*comes)(SelftestCamera &camera);
    const char *says;
};

inline int count_in(const std::string &text, const std::string &part)
{
    int count = 0;
    for (size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + 1))
        ++count;
    return count;
}

// After each test the camera has to be as before, whatever went wrong in it.
class SelftestRow : public testing::Test {
protected:
    SelftestCamera camera;
    Clock &clock = camera.clock;
    Canon &canon = camera.canon;
    bool user_presses_a_button = false;   // one that ends the self-test
    bool user_has_changed_more = false;   // a clip that still runs, a page or a setting: the camera cannot be as before

    SelftestRow()
    {
        camera.card.during_try = [] { EXPECT_FALSE(RECORDING) << "the card is needed for the clip"; };
    }
    void TearDown() override
    {
        if (!user_has_changed_more)
            expect_all_as_before();
    }
    // The task goes on after the self-test: a log that the card has not taken yet follows.
    void task_works_for(int ms)
    {
        for (const int end = clock.now + ms; clock.now < end; msleep(200))
            cine_testkit_tick();
    }

    // The first row, which looks whether a test can begin, and this one.
    void run(const struct cine_selftest_row &row)
    {
        const struct cine_selftest_row rows[] = {{"Conditions", cine_selftest_row_conditions, 0, 2}, row};
        cine_selftest_run("Cine self-test", "L", "About it.", rows, 2);
    }
    std::string log() const { return camera.card.text("L"); }

    // What the log says about the second row: "good", or "BAD" or "not checked" with the reason.
    std::string verdict() const
    {
        const std::string all = log(), begin = "\n2 Row: ";
        const size_t at = all.find(begin);
        return at == std::string::npos ? "no line: " + all : all.substr(at + begin.size(), all.find('\n', at + 1) - at - begin.size());
    }
    // The last line: the result, and how many rows are good, bad and not checked.
    std::string result() const
    {
        const std::string all = log();
        const size_t at = all.rfind('\n', all.size() - 2);
        return all.substr(at + 1);
    }
    bool was_tried_again() const { return log().find("Once more") != std::string::npos; }

    void expect_all_as_before() const
    {
        EXPECT_TRUE(camera.settings_are_the_users());
        EXPECT_EQ(camera.wrong_saves, 0) << "the settings file got a value of the test";
        EXPECT_EQ(camera.info_page, 1u) << "another page of INFO";
        EXPECT_EQ(camera.diagram, 0u);
        EXPECT_EQ(camera.colors, 0u);
        EXPECT_FALSE(camera.markers);
        EXPECT_EQ(camera.entry_wanted, 0u);
        EXPECT_EQ(camera.row_wanted, 0u);
        EXPECT_EQ(camera.clip, 0u);
        EXPECT_EQ(camera.stays_awake, 0);
        EXPECT_EQ(cine_testkit_running, 0);
        EXPECT_EQ(camera.memory_pieces, 0) << "memory is not given back, or a log still waits for the card";
        EXPECT_EQ(cine_testkit_user_key_read() != 0, user_presses_a_button) << "a button of the self-test counts as the user's";
        EXPECT_FALSE(cine_testkit_key_take(CINE_KEY_SET)) << "Canon does not get the user's SET";
    }
};

#endif
