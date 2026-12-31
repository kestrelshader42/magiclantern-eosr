/* Only calculation: no hardware, nothing of Canon's is called.
 * The panel with the settings as a row of the quick row (cine_panel.h): the quick row opens and closes it and gives it keys and fingers. The way through
 * the pages is the worker's. Canon's GUI task sees one word of it, so it never draws half a step. */
#include "cine_quick.h"
#include "cine_panel.h"
#include "cine_waveform.h"

struct cine_panel_state cine_panel_state;
#define NOTE_TICKS 100u /* a gray row says for two seconds why */
_Static_assert(!((QUICK_HINT | LOOK_COUNTED) & CINE_PANEL_WORD), "the dialog is the row, the hint or the panel");
_Static_assert(CINE_PANEL_ITEMS <= QUICK_ITEMS && CINE_PANEL_RESOURCE_BYTES <= QUICK_RESOURCE_BYTES, "it is drawn in the room of the quick row");

/* Where the diagram stands, by the settings, so the panel is not made anew while a diagram moves */
enum { DIAGRAM_ON = 1, DIAGRAM_LEFT = 2, DIAGRAM_LARGE = 4 /* or moved: it can reach to the other side */ };

/* Is a diagram on this display, on which half, and can it reach under the panel? display: 0 rear screen, 1 viewfinder. Returns DIAGRAM_... bits.
 * One that was moved can be anywhere, so it counts as large. */
static uint32_t diagram_state(uint32_t display)
{
    const uint32_t vector = CINE_KIND_LIKE_VECTOR(cine_setting_read(CINE_SET_SCOPE_KIND)), place = cine_position_read(vector + (display ? CINE_PLACE_FINDER
        : 0u));
    uint32_t left = cine_setting_read(vector ? CINE_SET_VECTOR_SIDE : CINE_SET_WAVEFORM_SIDE);
    if (place)
        /* the viewfinder counts in steps twice as large */
        left = display ? CINE_PLACE_X(place) < CINE_FINDER_WIDTH / 4u : CINE_PLACE_X(place) < CINE_REAR_WIDTH / 2u;
    return (cine_setting_read(CINE_SET_SCOPE_REAR + display) == CINE_ON ? DIAGRAM_ON : 0u) | (left ? DIAGRAM_LEFT : 0u) |
           (place || cine_setting_read(vector ? CINE_SET_VECTOR_SIZE : CINE_SET_WAVEFORM_SIZE) != CINE_NORMAL ? DIAGRAM_LARGE : 0u);
}

/* Prepares the word from which Canon's task draws the panel: the focus is on a line that exists, and the ground is solid when a diagram can lie
 * under it. */
static void update_word(uint32_t display)
{
    const uint32_t there = diagram_state(display);
    cine_video_panel_focus_fit(&cine_panel_state.way);
    cine_panel_state.way.now.solid = display
        || ((there & DIAGRAM_ON) && ((there & DIAGRAM_LARGE) || cine_panel_state.way.now.right != !!(there & DIAGRAM_LEFT)));
    cine_panel_state.word = cine_panel_state.way.now.word;
}

/* Opens the panel at its first page. The worker calls this before the quick row shows it. The panel stands at the right when a diagram is on the
 * left half, otherwise at the left. */
void cine_video_panel_open(uint32_t display)
{
    cine_panel_state.way.depth = cine_panel_state.ticks = 0u;
    cine_panel_state.way.now.word = CINE_PANEL_WORD; /* the first page, with the focus on its first row */
    /* Beside the diagram, and there it stays, so no line goes away from under a finger */
    cine_panel_state.way.now.right = (diagram_state(display) & (DIAGRAM_ON | DIAGRAM_LEFT)) == (DIAGRAM_ON | DIAGRAM_LEFT);
    update_word(display);
}

/* Each tick while the panel is open: takes the reason of a gray row away again after a while, and prepares the next picture. The worker, after all
 * choices of this tick. */
void cine_video_panel_tick(uint32_t display)
{
    cine_panel_state.ticks = cine_panel_state.way.now.note ? cine_panel_state.ticks + 1u : 0u;
    if (cine_panel_state.ticks >= NOTE_TICKS)
        cine_panel_state.way.now.note = 0u;
    update_word(display);
}

/* The change that a key or a finger asks for. Nothing is changed in the moment in which a clip begins or ends, nor when a page of the menu opens now */
static uint32_t apply_choice(uint32_t what)
{
    const uint32_t recording = cine_quick_row_api.read(CINE_CLIP);
    cine_panel_state.ticks = 0u;
    if (what == CINE_PANEL_CLOSES)
        return what;
    if ((recording && recording != CINE_CLIP_RECORDS) || cine_video_page_is_busy())
        return CINE_PANEL_GOES_ON;
    if (what == CINE_PANEL_CHOOSES)
        cine_setting_choose(cine_panel_state.way.setting, cine_panel_state.way.value);
    if (what == CINE_PANEL_RESETS)
        cine_positions_reset();
    return what;
}

/* Does what a key does in the panel. key: QUICK_KEY_LEFT goes up, QUICK_KEY_RIGHT down, QUICK_KEY_SET takes the line with the focus.
 * Returns enum cine_panel_does. Only CINE_PANEL_OPENS_LINE and CINE_PANEL_CLOSES are left to the quick row. */
uint32_t cine_video_panel_key_press(uint32_t key)
{
    if (key == QUICK_KEY_SET)
        return apply_choice(cine_video_panel_focus_press(&cine_panel_state.way));
    cine_video_panel_focus_move(&cine_panel_state.way, key == QUICK_KEY_RIGHT);
    return apply_choice(CINE_PANEL_GOES_ON);
}

/* Where the panel begins from the left on the rear screen, in steps. */
static uint32_t panel_left(union cine_panel_view v)
{
    return v.right ? CINE_PANEL_RIGHT : CINE_PANEL_LEFT;
}

/* Does what a finger on the rear screen does in the panel. x, y: in steps. Returns the same as cine_video_panel_key_press(). A finger outside of the
 * panel does nothing. */
uint32_t cine_video_panel_finger_take(uint32_t x, uint32_t y)
{
    const union cine_panel_view v = {.word = cine_panel_state.word};
    /* before it: a large number, so nothing */
    return apply_choice(cine_video_panel_place_tap(&cine_panel_state.way, cine_video_panel_hit_test(v, x - panel_left(v), y - CINE_PANEL_TOP)));
}

/* Which part of the rear screen belongs to the panel, so that a finger there is ours and not Canon's? word: a cine_panel_view. Returns a
 * QUICK_BOX. */
uint32_t cine_video_panel_box(uint32_t word)
{
    const union cine_panel_view v = {.word = word};
    return QUICK_BOX(panel_left(v), CINE_PANEL_TOP, CINE_PANEL_WIDTH, cine_video_panel_height(v));
}

/* Writes the picture of the panel for the dialog of the quick row. Canon's GUI task. view: the display, the word of the panel, the number of the
 * line. Returns how many items it has. */
uint32_t cine_video_panel_draw(const uint32_t view[LIVE_VIEW_WORDS], struct live_dialog_item *out)
{
    const union cine_panel_view v = {.word = view[1]};
    return cine_video_panel_items_make(v, view[0], view[2], &cine_panel_state.words, out);
}
