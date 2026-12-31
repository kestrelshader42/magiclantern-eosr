// What the processor gets for its own diagrams: the points of Magic Lantern's live view picture, and memory for the counts of a CIE diagram.
#ifndef CINE_FAKE_LIVE_POINTS_H
#define CINE_FAKE_LIVE_POINTS_H
#include "mock_waveform_unit.h"

constexpr uint32_t LIVE_WIDTH = 640, LIVE_HEIGHT = 360;

// Two points in a word: Cb, Y, Cr, Y from the lowest byte on, the colors as signed bytes.
constexpr uint32_t TWO_RED_POINTS = 0x367F36E3;  // the red of BT.709, x = 0.64 and y = 0.33
constexpr uint32_t TWO_WHITE_POINTS = 0xFF00FF00;

struct LivePoints {
    std::vector<uint32_t> points = std::vector<uint32_t>(LIVE_WIDTH / 2 * LIVE_HEIGHT, TWO_WHITE_POINTS);
    uint32_t width = LIVE_WIDTH, height = LIVE_HEIGHT;
    bool there = true;           // false: no live picture at the moment
    bool live_view_open = true;  // for the last look before a map goes to the display

    std::vector<uint8_t> counts = std::vector<uint8_t>(CINE_CIE_SIDE * CINE_CIE_SIDE);
    bool memory_is_free = true;
    bool memory_is_ours = false;
};
inline LivePoints live;

inline struct cine_canon canon_with_the_unit_and_live_points()
{
    struct cine_canon table = canon_with_the_unit();
    table.picture = [](uint32_t *width, uint32_t *height) -> const volatile uint32_t * {
        *width = live.width;
        *height = live.height;
        return live.there ? live.points.data() : nullptr;
    };
    table.counts = [](uint32_t needed) -> uint8_t * {
        live.memory_is_ours = needed && live.memory_is_free;
        return live.memory_is_ours ? live.counts.data() : nullptr;
    };
    table.live = [] { return int(live.live_view_open); };
    return table;
}

#endif
