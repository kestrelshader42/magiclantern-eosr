// Canon's numbers of the buttons, the joystick and the touches in its events of class 0, and the places on the rear screen that a touch names.
#ifndef CINE_CANON_EVENT_CODES_H
#define CINE_CANON_EVENT_CODES_H
#include <cstdint>

extern "C" {
#include "cine_quick.h"
}

enum : uint32_t {
    SET = QUICK_CODE_SET, SET_FREE, MENU = QUICK_CODE_MENU, MENU_FREE, MAGNIFY = QUICK_CODE_MAGNIFY, MAGNIFY_FREE,
    STICK_FREE = 118, UP, UP_RIGHT, UP_LEFT, RIGHT, LEFT, DOWN_RIGHT, DOWN_LEFT, DOWN, STICK_PRESSED,
    FINGER_DOWN = 0xBF, FINGER_UP, FINGER_MOVED, TWO_FINGERS_DOWN = 0xC7, TWO_FINGERS_UP,
};
// The third word of a key: a held one comes again, and then once as a long one
enum : uint32_t { NEW, REPEAT, LONG_PRESS };

struct Spot {
    uint32_t x, y;  // in 720 x 480 steps
};

// Canon may count in points of the rear screen: the first point in this step.
constexpr uint32_t point_on_screen(Spot at)
{
    const uint32_t x = (at.x * CANON_TOUCH_WIDTH + CANON_STEPS_WIDE - 1) / CANON_STEPS_WIDE;
    const uint32_t y = (at.y * CANON_TOUCH_HEIGHT + CANON_STEPS_HIGH - 1) / CANON_STEPS_HIGH;
    return y << 16 | x;
}

#endif
