/* Only calculation: no hardware, nothing of Canon's is read or called.
 * The hint in the viewfinder (cine_quick.h): one line that says which button opens the quick row. The rear screen has a symbol to touch, the viewfinder has
 * nothing to see until the row is open. It comes when the eye has looked for a second, stays for three, and does that at five looks after a start.
 * Once the row has been opened in the viewfinder its setting goes to Off, and the menu can switch it on again. */
#include "cine_quick.h"
#include "cine_menu_settings.h"

struct quick_hint_state cine_quick_hint_state;
#define COMES 50u /* ticks */
#define GOES (COMES + 150u)
#define LOOKS 5u
/* In the 720 x 540 steps of the viewfinder, where the row stands when it is open */
#define LEFT 180u
#define TOP 340u
#define WIDTH 360u
#define HEIGHT 32u
#define LETTERS 24u
#define POINTS 16u

/* Decides whether the hint is seen now: after a second of looking, for three seconds, at five looks after a start. The worker calls this at each
 * tick.
 * calm: the live picture is in the viewfinder, the row is closed, and no clip is recorded. Without a button that opens the row there is no hint. */
void cine_quick_hint_tick(uint32_t calm)
{
    if (cine_setting_read(CINE_SET_QUICK_HINT) != CINE_ON || !cine_setting_read(CINE_SET_QUICK_BUTTON) ||
        cine_setting_read(CINE_SET_BUTTON_SWITCHES) != CINE_SWITCHES_BAR) {
        cine_quick_hint_state.looks = 0u; /* switched on again it counts anew */
        calm = 0u;
    }
    if (!calm || (!cine_quick_hint_state.ticks && cine_quick_hint_state.looks >= LOOKS)) {
        cine_quick_hint_state.ticks = 0u;
        cine_quick_hint_state.on = 0u;
        return;
    }
    cine_quick_hint_state.ticks += cine_quick_hint_state.ticks <= GOES;
    cine_quick_hint_state.looks += cine_quick_hint_state.ticks == COMES;
    cine_quick_hint_state.on = cine_quick_hint_state.ticks >= COMES && cine_quick_hint_state.ticks < GOES;
}

/* Fills in one item of the hint: what it is, and where it stands. top, height: in the steps of the viewfinder. */
static void place_item(struct live_dialog_item *item, uint32_t kind, uint32_t top, uint32_t height)
{
    item->kind = (uint16_t)kind;
    item->colour = LIVE_TEXT_MIDDLE; /* a ground has no colour of its own */
    item->x = LEFT;
    item->y = (int16_t)top;
    item->w = WIDTH;
    item->h = (uint16_t)height;
    item->points = POINTS;
}

/* Makes the hint for the dialog: a black ground, and the words for the button that the user has chosen. Canon's GUI task.
 * button: the value of CINE_SET_QUICK_BUTTON. Returns how many items there are. */
uint32_t cine_quick_hint_items_make(uint32_t button, struct live_dialog_item *out)
{
    static const char words[][28] = {
        [CINE_BUTTON_OFF] = "", [CINE_BUTTON_DOF] = "Hold the DOF button: scopes", [CINE_BUTTON_SET] = "Hold SET: scopes",
            [CINE_BUTTON_MAGNIFY] = "Hold Magnify: scopes",
    };
    place_item(&out[0], LIVE_ITEM_GROUND, TOP, HEIGHT);
    place_item(&out[1], LIVE_ITEM_TEXT, TOP + (HEIGHT - LETTERS) / 2u, LETTERS);
    out[1].text = words[button];
    return 2u;
}
