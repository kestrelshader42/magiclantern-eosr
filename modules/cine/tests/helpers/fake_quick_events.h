// Canon's events for the quick row: fingers on the rear screen, and keys. As in the camera, the row is asked first, and Canon gets only what
// the row does not take. A source file that asks for something else of the camera reads it from fake_camera_words.h.
#ifndef CINE_FAKE_QUICK_EVENTS_H
#define CINE_FAKE_QUICK_EVENTS_H
#include <cstdint>
#include <utility>
#include <vector>
#include "canon_event_codes.h"
#include "fake_camera_words.h"

using Codes = std::vector<uint32_t>;

inline struct QuickCamera {
    uint32_t display = 0;       // 0 rear screen, 1 viewfinder, higher ones on a cable
    bool picture_free = true;   // the live picture is there, and nothing of Canon's is over it
    bool row_wants_keys = false; // the row is open in the viewfinder
    bool diagram_moves = false; // its button Place says Free
    bool ml_menu = false;       // Magic Lantern's menu is on the screen
    Codes canon_got;            // the events that went on to Canon
} camera;

// 1: the row has taken it
inline uint32_t hand_out(const uint32_t *slot)
{
    const uint32_t taken = cine_quick_event_claim(slot, camera.ml_menu);
    if (!taken)
        camera.canon_got.push_back(slot[1]);
    return taken;
}

extern "C" {
const struct quick_row_api cine_quick_row_api = [] {
    struct quick_row_api api = {};
    api.read = [](uint32_t address) { return address == CANON_GUI_DISPLAY ? camera.display : read_word(address); };
    api.handle = [](const uint32_t *slot) { hand_out(slot); };
    return api;
}();
uint32_t cine_live_dialog_picture_is_free(uint32_t display) { return camera.picture_free && display == camera.display; }
}

inline uint32_t key(uint32_t code, uint32_t kind = NEW)
{
    const uint32_t slot[4] = {0, code, kind, 1};
    return hand_out(slot);
}

// What Canon got since this was asked the last time
inline Codes canon_got() { return std::exchange(camera.canon_got, {}); }

// ---- fingers ----

// The event leads to 12 bytes, and these to the record with the finger.
constexpr uint32_t OUTER = 0x70000, OUTER_BYTES = 12, RECORD = 0x71000;

inline void write_finger(uint32_t code, Spot at, uint32_t finger = 1, uint32_t outer = OUTER, uint32_t record = RECORD)
{
    words[outer] = 0;
    words[outer + 4] = record;
    words[record] = code - FINGER_DOWN;
    words[record + 8] = finger;
    words[record + 16] = point_on_screen(at);
}

inline uint32_t touch(uint32_t code, Spot at, uint32_t finger = 1)
{
    write_finger(code, at, finger);
    const uint32_t slot[4] = {0, code, OUTER, OUTER_BYTES};
    return hand_out(slot);
}

// Canon has used the record again for something else.
inline uint32_t unreadable_touch(uint32_t code)
{
    write_finger(code, {});
    words[RECORD] = 99;
    const uint32_t slot[4] = {0, code, OUTER, OUTER_BYTES};
    return hand_out(slot);
}

#endif
