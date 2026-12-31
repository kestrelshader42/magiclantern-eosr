/* Only calculation: no hardware, nothing of Canon's is read or called.
 * A tap on the diagram on the rear screen changes its size (cine_quick.h), when the row "Tap on Scope" of the menu says so.
 *
 * The finger is ours only on the part of the diagram that lies between Canon's own touch fields, so every button of Canon's stays Canon's, with a diagram in
 * Fullscreen too. While a new size is on its way there is no diagram for a moment. Its place stays ours then, for three seconds at the most, and a tap
 * there does nothing: a quick second tap must not move Canon's AF point in a clip. */
#include "cine_quick.h"
#include "cine_menu.h"
#include "cine_menu_settings.h"

struct quick_tap_state cine_quick_tap_state;
#define AWAY 150u /* ticks: 3 s */
/* Quarters of the 720 x 480 steps: right of the AF method (up to 103), left of the buttons at the right (from 594 on), below those of the upper line (up to
 * 75) and above the exposure (from 420 on) */
#define LEFT 26u
#define RIGHT 148u
#define TOP 19u
#define BOTTOM 105u

/* The smaller of two numbers. */
static uint32_t smaller(uint32_t a, uint32_t b)
{
    return a < b ? a : b;
}

/* The larger of two numbers. */
static uint32_t larger(uint32_t a, uint32_t b)
{
    return a > b ? a : b;
}

/* The part of a box that lies between Canon's touch fields, 0: none */
static uint32_t cut_box(uint32_t box)
{
    const uint32_t x = box & 255u, y = box >> 8 & 255u, left = larger(x, LEFT), top = larger(y, TOP);
    const uint32_t right = smaller(x + (box >> 16 & 255u), RIGHT), bottom = smaller(y + (box >> 24), BOTTOM);
    return left < right && top < bottom ? left | top << 8 | (right - left) << 16 | (bottom - top) << 24 : 0u;
}

/* Where is a tap on the diagram ours just now? The worker asks at each tick and gives the answer to the hook.
 * rear: 1, the live picture is on the rear screen and nothing is over it. Returns a QUICK_BOX, or 0: nowhere. */
uint32_t cine_quick_tap_box_update(uint32_t rear)
{
    const uint32_t box = cine_quick_drag_diagram_box();
    cine_quick_tap_state.away = box ? 0u : cine_quick_tap_state.away + (cine_quick_tap_state.away <= AWAY);
    if (!rear || cine_setting_read(CINE_SET_SCOPE_TAP) == CINE_TAP_OFF || cine_setting_read(CINE_SET_SCOPE_REAR) != CINE_ON || cine_quick_tap_state.away > AWAY)
        cine_quick_tap_state.box = 0u;
    else if (box)
        cine_quick_tap_state.box = cut_box(box);
    return cine_quick_tap_state.box;
}

/* A tap on the diagram: gives it the next size. contact: the tap. It does nothing when the finger has moved the diagram, or when there is no
 * diagram just now. */
void cine_quick_tap_resize(uint32_t contact)
{
    const uint32_t vector = CINE_KIND_LIKE_VECTOR(cine_setting_read(CINE_SET_SCOPE_KIND)), setting = vector ? CINE_SET_VECTOR_SIZE : CINE_SET_WAVEFORM_SIZE;
    const uint32_t tap = cine_setting_read(CINE_SET_SCOPE_TAP);
    if (tap == CINE_TAP_OFF || cine_quick_drag_has_moved(contact) || !cine_quick_drag_diagram_box() || cine_video_page_is_busy())
        return;
    /* A Fullscreen of the menu ends with a tap in any case */
    cine_setting_choose(setting, cine_setting_next_size(setting, tap == CINE_TAP_FULLSCREEN));
}
