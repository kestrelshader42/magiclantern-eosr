// The diagram that is on a display now, made by the real cine_waveform_plan.c. For the sources that ask only where it is.
#ifndef CINE_FAKE_DISPLAYED_DIAGRAM_H
#define CINE_FAKE_DISPLAYED_DIAGRAM_H
#include <gtest/gtest.h>
#include <cstdint>

extern "C" {
#include "cine_waveform.h"
#include "cine_dialog.h"
#include "cine_menu.h"
}

constexpr uint32_t REAR = 0, FINDER = 1;
constexpr uint32_t WAVEFORM = CINE_LINE, VECTORSCOPE = CINE_VECTOR;
constexpr uint32_t WAVEFORM_FULL = CINE_LINE | CINE_CHOICE_MAKE(0u, CINE_SIZE_FULL, 0u, 0u);
constexpr uint32_t VECTORSCOPE_FULL = CINE_VECTOR | CINE_CHOICE_MAKE(0u, CINE_SIZE_FULL, 0u, 0u);

class DisplayedDiagram {
public:
    void show(uint32_t choice, uint32_t display = REAR)
    {
        const uint16_t sizes[][3] = CINE_SIZES;
        ASSERT_EQ(cine_plan_make(choice, sizes[0][0], sizes[0][1], display, &plan), 1u);
        cine_plan_size(&plan, size);
        on = true;
    }
    void show_again() { on = true; }
    void hide() { on = false; }

    const struct cine_plan *now() const { return on ? &plan : nullptr; }
    uint32_t left() const { return plan.layer[CINE_LAYER_X]; }   // in points of the display
    uint32_t top() const { return plan.layer[CINE_LAYER_Y]; }
    uint32_t right() const { return left() + size[0]; }          // the first point beside it
    uint32_t bottom() const { return top() + size[1]; }
    uint32_t middle_x() const { return left() + size[0] / 2; }
    uint32_t middle_y() const { return top() + size[1] / 2; }
    void stands_at(uint32_t x, uint32_t y)
    {
        plan.layer[CINE_LAYER_X] = x;
        plan.layer[CINE_LAYER_Y] = y;
    }

private:
    struct cine_plan plan = {};
    uint32_t size[2] = {};
    bool on = false;
};

inline DisplayedDiagram diagram;
inline bool menu_page_is_open;  // Canon's own task may change the settings then

extern "C" {
const struct cine_plan *cine_displayed_plan(void) { return diagram.now(); }
uint32_t cine_video_page_is_busy(void) { return menu_page_is_open; }
// The unit takes each picture as it is.
uint32_t cine_picture_counted_width(uint32_t width, uint32_t) { return width; }
}

// A finger counts 720 x 480 steps on the rear screen.
inline uint32_t step_of_column(uint32_t point) { return point * CANON_STEPS_WIDE / CINE_REAR_WIDTH; }
inline uint32_t step_of_line(uint32_t point) { return point * CANON_STEPS_HIGH / CINE_REAR_HEIGHT; }

#endif
