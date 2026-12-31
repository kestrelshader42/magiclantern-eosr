// Canon's functions that cine_canon_api.c and cine_picture_lines_driver.c call, as a mock. What the real ones answer (read in Canon's program):
//   others_wait, others_go    0: good
//   colour, opacity, show     0: good
//   map_buffer, unmap_buffer  0: good. The bus address has a high word of 1 to 5
//   copy_channel              the channel for this use
//   copy                      0: good
//   range ...                 0: good. Not 0 for a display that is off, or a number that is too high
#ifndef CINE_MOCK_CANON_PROGRAM_H
#define CINE_MOCK_CANON_PROGRAM_H
#include "mock_by_address.h"

extern "C" {
#include "cine_waveform.h"
}

typedef void (*Done)(uint32_t);

class CanonProgram {
public:
    inline static CanonProgram *now;
    CanonProgram() { now = this; }
    ~CanonProgram() { now = nullptr; }

    // The waveform unit.
    MOCK_METHOD(int, others_wait, ());
    MOCK_METHOD(int, others_go, ());
    MOCK_METHOD(void, to_core, (uint32_t core));
    MOCK_METHOD(void, on_done, (Done done, uint32_t argument));
    MOCK_METHOD(void, area, (const uint32_t *words));
    MOCK_METHOD(void, levels, (const uint32_t *words));
    MOCK_METHOD(void, matrix, (uint32_t unit, const uint32_t *words));
    MOCK_METHOD(void, spot, (uint32_t on, const uint32_t *edges));
    MOCK_METHOD(void, line, (uint32_t line));
    MOCK_METHOD(void, start, (const uint32_t *words));

    // The layer of the diagram on a display.
    MOCK_METHOD(int, colour, (const uint32_t *words));
    MOCK_METHOD(int, opacity, (uint32_t display, uint32_t opacity));
    MOCK_METHOD(int, show, (const uint32_t *words));
    MOCK_METHOD(uint32_t, rear_off, (uint32_t who, uint32_t layer, uint32_t a, uint32_t b));
    MOCK_METHOD(uint32_t, finder_off, (uint32_t who, uint32_t layer, uint32_t a, uint32_t b));
    MOCK_METHOD(uint32_t, rear_on, (uint32_t who, uint32_t layer, uint32_t a, uint32_t b));
    MOCK_METHOD(uint32_t, finder_on, (uint32_t who, uint32_t layer, uint32_t a, uint32_t b));

    // Canon's histogram, and the ranges of brightness for false color.
    MOCK_METHOD(void, histogram, (uint32_t on));
    MOCK_METHOD(uint32_t, level_unit, (uint32_t display, uint32_t on, uint32_t zero));
    MOCK_METHOD(uint32_t, range,
        (uint32_t display, uint32_t range, uint32_t mode, uint32_t direction, uint32_t c, uint32_t width, uint32_t from, uint32_t to));
    MOCK_METHOD(uint32_t, range_on, (uint32_t display, uint32_t range, uint32_t on));
    MOCK_METHOD(uint32_t, range_colour, (uint32_t display, uint32_t range, uint32_t y, uint32_t cb, uint32_t cr));

    // The copy of a line of a picture in playback.
    MOCK_METHOD(uint32_t, copy_channel, (uint32_t use));
    MOCK_METHOD(int, map_buffer, (uint32_t *bus, uint32_t line, uint32_t bytes, uint32_t a, uint32_t b));
    MOCK_METHOD(int, unmap_buffer, (uint32_t line, uint32_t bytes, uint32_t a, uint32_t b));
    MOCK_METHOD(int, copy, (uint32_t to, uint32_t to_high, uint32_t low, uint32_t high, uint32_t bytes, uint32_t channel, uint32_t mode));
};

// Four that Magic Lantern has names for already (stubs.S).
extern "C" {
int DISP_LayerOffPanel(int who, int layer, int a, int b) { return CanonProgram::now->rear_off(who, layer, a, b); }
int DISP_LayerOffEvf(int who, int layer, int a, int b) { return CanonProgram::now->finder_off(who, layer, a, b); }
int DISP_LayerOnPanel(int who, int layer, int a, int b) { return CanonProgram::now->rear_on(who, layer, a, b); }
int DISP_LayerOnEvf(int who, int layer, int a, int b) { return CanonProgram::now->finder_on(who, layer, a, b); }
}

// Puts each mock at the address of its function.
inline void canon_program_stands()
{
    using C = CanonProgram;
    canon_functions({
        {CINE_FN_OTHERS_WAIT, HAND(C::others_wait)},
        {CINE_FN_OTHERS_GO, HAND(C::others_go)},
        {CINE_FN_TO_CORE, HAND(C::to_core)},
        {CINE_FN_ON_DONE, HAND(C::on_done)},
        {CINE_FN_AREA, HAND(C::area)},
        {CINE_FN_LEVELS, HAND(C::levels)},
        {CINE_FN_MATRIX, HAND(C::matrix)},
        {CINE_FN_SPOT, HAND(C::spot)},
        {CINE_FN_LINE, HAND(C::line)},
        {CINE_FN_START, HAND(C::start)},
        {CINE_FN_COLOUR, HAND(C::colour)},
        {CINE_FN_OPACITY, HAND(C::opacity)},
        {CINE_FN_SHOW, HAND(C::show)},
        {CINE_FN_HISTOGRAM, HAND(C::histogram)},
        {CINE_FN_LEVEL_UNIT, HAND(C::level_unit)},
        {CINE_FN_RANGE, HAND(C::range)},
        {CINE_FN_RANGE_ON, HAND(C::range_on)},
        {CINE_FN_RANGE_COLOUR, HAND(C::range_colour)},
        {CINE_FN_COPY_CHANNEL, HAND(C::copy_channel)},
        {CINE_FN_MAP_BUFFER, HAND(C::map_buffer)},
        {CINE_FN_UNMAP_BUFFER, HAND(C::unmap_buffer)},
        {CINE_FN_COPY, HAND(C::copy)},
    });
}

#endif
