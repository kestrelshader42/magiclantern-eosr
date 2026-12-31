/* No hardware: works with Canon's functions and memory.
 * When the quick row is there, and what its buttons do (cine_quick.h). */
#include "cine_quick.h"
#include "cine_menu.h"
#include "cine_panel.h"
#include "cine_menu_settings.h"

struct quick_row_state cine_quick_row_state;
/* The other task sees what was written before this point first */
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)
#define FINDER 1u
/* Ticks */
#define AWAY 25u       /* half a second in a menu or on another display closes the row; an eye may leave the viewfinder for a moment */
#define IDLE 400u      /* viewfinder, and the panel: 8 s without an input */

/* ---- what is wanted: worker, and asked again on Canon's GUI task ---- */

/* Canon's INFO page without any displays, on which Magic Lantern draws its own */
static uint32_t page_is_clean(void)
{
    const uint32_t settings = cine_quick_row_api.read(CINE_CANON_SETTINGS), page = cine_quick_row_api.read(CANON_INFO_PAGE);
    if (!cine_pointer_is_valid(settings, CANON_SETTING_ALWAYS_BASIC + 4u) || page >= CANON_INFO_PAGES_MANY)
        return 0u;
    const uint32_t record = CANON_INFO_PAGES + 8u * page;
    return cine_quick_row_api.read(record) == 1u && !cine_quick_row_api.read(record + 4u) &&
           cine_quick_row_api.read(settings + CANON_SETTING_MODE) != CANON_MODE_BASIC && cine_quick_row_api.read(settings + CANON_SETTING_ALWAYS_BASIC) != 1u;
}

/* The live picture of a movie is on this display, and nothing of Canon's over it */
static uint32_t row_is_possible(uint32_t display)
{
    return display <= FINDER && cine_live_dialog_picture_is_free(display) && cine_quick_row_api.movie() && (display || !page_is_clean());
}

/* Can the diagram lie under the open row? On the rear screen a larger one reaches down to it, and one that was moved can stand anywhere. In
 * the viewfinder only Fullscreen does, and a moved one. By the settings, not by the place, so the row is not made anew while a diagram moves or begins again. */
static uint32_t diagram_is_under_row(uint32_t display, uint32_t vector, uint32_t size)
{
    return display == FINDER ? size == CINE_FULLSCREEN || cine_position_read(vector + CINE_PLACE_FINDER) : size != CINE_NORMAL || cine_position_read(vector);
}

/* What the row shows of the diagram that is chosen */
static uint32_t diagram_look(uint32_t display)
{
    const uint32_t vector = CINE_KIND_LIKE_VECTOR(cine_setting_read(CINE_SET_SCOPE_KIND));
    const uint32_t size = cine_setting_read(vector ? CINE_SET_VECTOR_SIZE : CINE_SET_WAVEFORM_SIZE);
    uint32_t look = size << LOOK_SIZE_AT | cine_setting_read(vector ? CINE_SET_VECTOR_GAIN : CINE_SET_WAVEFORM_GAIN) << LOOK_GAIN_AT;
    look |= size == CINE_FULLSCREEN ? LOOK_FULL : 0u;
    look |= vector ? LOOK_VECTOR : 0u;
    look |= cine_setting_read(vector ? CINE_SET_VECTOR_SIDE : CINE_SET_WAVEFORM_SIDE) ? LOOK_LEFT : 0u;
    look |= cine_setting_read(CINE_SET_SCOPE_REAR + display) == CINE_ON ? LOOK_ON : 0u;
    return look | ((look & LOOK_ON) && diagram_is_under_row(display, vector, size) ? LOOK_SOLID : 0u);
}

/* The settings as the row shows them, but for the number of a line */
static uint32_t current_look(uint32_t display, uint32_t open)
{
    uint32_t look = open | diagram_look(display) | cine_setting_read(CINE_SET_WAVEFORM_TYPE) << LOOK_TYPE_AT;
    look |= cine_quick_row_state.free ? LOOK_FREE : 0u;
    look |= cine_setting_read(CINE_SET_VECTOR_LINES) == CINE_ON ? LOOK_LINES : 0u;
    look |= cine_setting_read(CINE_SET_VECTOR_TYPE) ? LOOK_SPOT : 0u;
    look |= cine_setting_read(CINE_SET_MARKERS) >> display & 1u ? LOOK_MARKS : 0u;
    look |= cine_quick_row_api.read(CINE_CLIP) ? LOOK_CLIP : 0u;
    look |= cine_setting_read(CINE_SET_SCOPE_KIND) == CINE_KIND_HISTOGRAM ? LOOK_HISTOGRAM : 0u;
    look |= cine_setting_read(CINE_SET_SCOPE_KIND) == CINE_KIND_CIE ? LOOK_CIE : 0u;
    return display == FINDER ? look | (cine_quick_row_state.focus + 1u) << LOOK_FOCUS_AT : look;
}
_Static_assert(CINE_SET_SCOPE_FINDER == CINE_SET_SCOPE_REAR + FINDER, "the switch of each display");

/* What shall the dialog show now: the symbol, the row, the panel, the hint, or nothing? The worker asks this at each tick, and Canon's GUI task
 * once more right before the dialog is made.
 * view: gets the display, the look, the line, and for the panel a number that changes with the settings. Returns 0: no dialog. */
static uint32_t choose_view(uint32_t view[LIVE_VIEW_WORDS])
{
    const uint32_t display = cine_quick_row_api.read(CANON_GUI_DISPLAY), open = cine_quick_row_state.row;
    view[0] = display;
    view[1] = view[2] = view[3] = 0u;
    if (!row_is_possible(display) || (open && cine_quick_row_state.display != display))
        return 0u;
    if (!open && display == FINDER) { /* no symbol there: nobody can touch it */
        view[1] = QUICK_HINT | cine_setting_read(CINE_SET_QUICK_BUTTON);
        return cine_quick_hint_state.on;
    }
    if (!open && cine_setting_read(CINE_SET_QUICK_BAR) != CINE_ON)
        return 0u;
    if (open == QUICK_PANEL) {
        view[1] = cine_panel_state.word;
        view[2] = cine_line_read();
        view[3] = cine_settings_changes; /* another value stands in a line */
        return 1u;
    }
    view[1] = open ? current_look(display, open) : 0u; /* the symbol alone looks the same for all settings */
    view[2] = open == QUICK_LINE_NUMBER ? cine_line_read() : 0u;
    return 1u;
}

/* ---- on Canon's GUI task ---- */

/* Writes the description of the dialog that choose_view() wants. Canon's GUI task. Returns its size in bytes, or 0: not possible now. */
static uint32_t write_row(const uint32_t view[LIVE_VIEW_WORDS])
{
    const uint32_t look = view[1];
    const uint32_t count = look & CINE_PANEL_WORD ? cine_video_panel_draw(view, cine_quick_row_state.items) :
                           look & QUICK_HINT      ? cine_quick_hint_items_make(look & ~QUICK_HINT, cine_quick_row_state.items) :
                                                    cine_quick_row_items_make(view[0], look, view[2], cine_quick_row_state.items);
    return cine_live_dialog_write(CANON_DIALOGS, cine_quick_row_state.items, count, cine_quick_row_state.resource, sizeof cine_quick_row_state.resource);
}
static void apply_row_request(uint32_t time, uint32_t request);
static uint32_t take_dialog_event(uint32_t dialog, uint32_t context, uint32_t number, uint32_t value, uint32_t argument);

/* Passes on that Canon has thrown our timer away, see cine_live_dialog_cancel(). */
static void cancel_row_request(uint32_t time, uint32_t request)
{
    (void)time;
    cine_live_dialog_cancel(&cine_quick_row_state.live, request);
}
static const struct live_dialog_owner owner = {LIVE_QUICK_ROW, cine_quick_row_state.resource, choose_view, write_row, apply_row_request, cancel_row_request,
    take_dialog_event};

/* Passes on that Canon's timer runs, see cine_live_dialog_apply(). */
static void apply_row_request(uint32_t time, uint32_t request)
{
    (void)time;
    cine_live_dialog_apply(&cine_quick_row_state.live, &owner, request);
}

/* Something happened to the dialog of the row: a step of a dial, or Canon ends or deletes the dialog. Canon calls this on its task for dialogs.
 * number: Canon's number of the event. Returns 0: done. 1: Canon goes on with it. */
static uint32_t take_dialog_event(uint32_t dialog, uint32_t context, uint32_t number, uint32_t value, uint32_t argument)
{
    (void)context;
    (void)value;
    if (dialog && dialog == cine_quick_row_state.live.dialog && cine_quick_keys_dial_claim(number))
        return 0u;
    return cine_live_dialog_event_take(&cine_quick_row_state.live, &owner, dialog, number, argument);
}

/* Shall SET, joystick and dials go to the row? Only while it is open and seen in the viewfinder. Asked on Canon's tasks, for each new press. */
uint32_t cine_quick_row_needs_keys(void)
{
    return cine_quick_row_state.row && !cine_quick_row_state.closing && cine_quick_row_state.live.dialog && cine_quick_row_state.live.drawn[0] == FINDER
        && row_is_possible(FINDER);
}

/* Do dials and joystick move the diagram now, and not the focus? In the viewfinder, after Place was pressed. */
uint32_t cine_quick_row_can_move_diagram(void)
{
    return cine_quick_row_state.free && cine_quick_row_state.row && cine_quick_row_state.display == FINDER;
}

/* ---- on the worker: a button ---- */

/* As in the menu, but from this task. A page of the menu that opens at this very moment wins: then the button does nothing */
static void choose_setting(uint32_t setting, uint32_t value)
{
    if (!cine_video_page_is_busy())
        cine_setting_choose(setting, value);
}

/* The place at which the focus begins in a row */
static uint32_t first_focus(uint32_t open)
{
    const uint32_t kind = cine_setting_read(CINE_SET_SCOPE_KIND);
    if (kind > CINE_KIND_VECTOR && (open == QUICK_FIRST || open == QUICK_VECTOR))
        return open == QUICK_FIRST ? 2u : QUICK_HISTOGRAM_PLACE + kind - CINE_KIND_VECTOR - 1u;
    if (open == QUICK_WAVEFORM)
        return 1u + cine_setting_read(CINE_SET_WAVEFORM_TYPE);
    if (open == QUICK_VECTOR)
        return 1u + cine_setting_read(CINE_SET_VECTOR_TYPE);
    if (open == QUICK_LINE_NUMBER)
        return 2u; /* Up 1: beside the number, which SET would put in the middle */
    return open == QUICK_FIRST && cine_setting_read(CINE_SET_SCOPE_KIND) == CINE_KIND_VECTOR ? 2u : 1u;
}

/* Opens a row, or closes it. open: QUICK_FIRST and so on, QUICK_CLOSED for none. */
static void open_row(uint32_t open)
{
    cine_quick_row_state.focus = first_focus(open);
    cine_quick_row_state.idle = 0u; /* a row on the rear screen does not count, so this can be the number of the last one */
    BARRIER(); /* choose_view() on the other task: the place before the row */
    cine_quick_row_state.row = open;
}

/* A diagram that the processor draws has no row of its own */
static void press_kind(uint32_t kind)
{
    choose_setting(CINE_SET_SCOPE_KIND, kind);
    choose_setting(CINE_SET_SCOPE_REAR + cine_quick_row_state.display, CINE_ON);
}

/* A diagram: switches it on, and when it is on already, its own row opens */
static void press_diagram(uint32_t look, uint32_t vector)
{
    if ((look & LOOK_ON) && LOOK_OF_BUTTON(look) && !(look & LOOK_VECTOR_ROW) == !vector) {
        open_row(vector ? QUICK_VECTOR : QUICK_WAVEFORM);
        return;
    }
    press_kind(vector ? CINE_KIND_VECTOR : CINE_KIND_WAVEFORM);
}

/* The next gain that the size leaves, and after it the first */
static void press_gain(uint32_t setting, uint32_t now)
{
    choose_setting(setting, now + 1u < cine_setting_allowed_count(setting) ? now + 1u : CINE_GAIN_NONE);
}

/* The next size of the diagram, after the largest one Normal again. */
static void press_size(uint32_t setting)
{
    choose_setting(setting, cine_setting_next_size(setting, 1u));
}

/* A button that only changes how the diagram looks. The types stand in the row in the order of their setting */
static void press_look(uint32_t button, uint32_t look)
{
    const uint32_t vector = look & LOOK_VECTOR;
    switch (button) {
    case QUICK_SIDE:
        choose_setting(vector ? CINE_SET_VECTOR_SIDE : CINE_SET_WAVEFORM_SIDE, !(look & LOOK_LEFT));
        break;
    case QUICK_SIZE:
        press_size(vector ? CINE_SET_VECTOR_SIZE : CINE_SET_WAVEFORM_SIZE);
        break;
    case QUICK_GAIN:
        press_gain(vector ? CINE_SET_VECTOR_GAIN : CINE_SET_WAVEFORM_GAIN, look >> LOOK_GAIN_AT & 3u);
        break;
    case QUICK_LINES:
        choose_setting(CINE_SET_VECTOR_LINES, look & LOOK_LINES ? CINE_OFF : CINE_ON);
        break;
    case QUICK_NORMAL:
    case QUICK_SPOT:
        choose_setting(CINE_SET_VECTOR_TYPE, button - QUICK_NORMAL);
        choose_setting(CINE_SET_SCOPE_KIND, CINE_KIND_VECTOR); /* in the viewfinder: in place of the diagram that stands in this row too */
        break;
    default:
        choose_setting(CINE_SET_WAVEFORM_TYPE, button - QUICK_LINE);
        break;
    }
}

/* Does what a button of the row does. button: enum quick_button. look: the settings as the row shows them. */
static void press_row_button(uint32_t button, uint32_t look)
{
    switch (button) {
    case QUICK_OFF: /* which diagram it was stays chosen */
        choose_setting(CINE_SET_SCOPE_REAR + cine_quick_row_state.display, CINE_OFF);
        break;
    case QUICK_WAVE:
    case QUICK_VECT:
        press_diagram(look, button == QUICK_VECT);
        break;
    case QUICK_MARKS: /* on this display, as the diagram */
        if (!cine_video_page_is_busy())
            cine_setting_markers_toggle(cine_quick_row_state.display);
        break;
    case QUICK_LOCK:
        cine_quick_row_state.free = !cine_quick_row_state.free;
        break;
    case QUICK_BACK:
        open_row(cine_quick_row_state.row == QUICK_LINE_NUMBER ? QUICK_WAVEFORM : QUICK_FIRST);
        break;
    case QUICK_ONE_LINE:
        if ((look >> LOOK_TYPE_AT & 7u) == CINE_TYPE_ONE_LINE) /* on already: its own row opens, as that of a diagram */
            open_row(QUICK_LINE_NUMBER);
        else
            press_look(button, look);
        break;
    case QUICK_MENU:
        if (look & LOOK_CLIP) {
            cine_quick_row_state.free = 0u;
            cine_video_panel_open(cine_quick_row_state.display);
            open_row(QUICK_PANEL);
        } else {
            cine_quick_menu_open();
            cine_quick_row_state.closing = 1u;
        }
        break;
    case QUICK_HISTOGRAM:
        press_kind(CINE_KIND_HISTOGRAM);
        break;
    case QUICK_CIE:
        press_kind(CINE_KIND_CIE);
        break;
    default:
        if (button >= QUICK_UP_10)
            cine_quick_line_press(button);
        else
            press_look(button, look);
        break;
    }
}

/* What a key or a finger on the panel leaves to the row. The panel has made the changes itself */
static void follow_panel(uint32_t what)
{
    if (what == CINE_PANEL_OPENS_LINE)
        open_row(QUICK_LINE_NUMBER);
    else if (what == CINE_PANEL_CLOSES)
        cine_quick_row_state.closing = 1u;
}

/* Presses what stands in this place, if the picture of the row is that of the settings now */
static void press_at(uint32_t place, uint32_t look)
{
    const uint32_t button = cine_quick_row_button_at(look, place);
    if (button != QUICK_NONE)
        press_row_button(button, look);
}

/* ---- on the worker: the finger ---- */

/* 1: the dialog on the screen is the one that is wanted now, so a button means what is written on it */
static uint32_t picture_is_current(uint32_t view[LIVE_VIEW_WORDS])
{
    const uint32_t served = cine_quick_row_state.live.served;
    BARRIER(); /* no request is open, so nobody writes "drawn" */
    if (cine_quick_row_state.live.posted != served || !cine_quick_row_state.live.dialog || !choose_view(view))
        return 0u;
    return view[0] == cine_quick_row_state.live.drawn[0] && view[1] == cine_quick_row_state.live.drawn[1] && view[2] == cine_quick_row_state.live.drawn[2]
        && view[3] == cine_quick_row_state.live.drawn[3];
}

/* Of so many places, those in the lower line */
static uint32_t lower_count(uint32_t places)
{
    return places < QUICK_LINE_PLACES ? places : QUICK_LINE_PLACES;
}

/* 1 + the place of the open row at which this contact is, 0: none */
static uint32_t find_place(uint32_t contact)
{
    const uint32_t area = QUICK_CONTACT_AREA(contact), places = cine_quick_row_places_count(cine_quick_row_state.row), lower = lower_count(places),
        upper = area == QUICK_AT_UPPER;
    const uint32_t from = upper ? lower : 0u, to = upper ? places : lower, x = QUICK_CONTACT_X(contact);
    if (area != QUICK_AT_ROW && !upper) /* on the panel, or on the diagram: cine_quick_tap_resize() */
        return 0u;
    for (uint32_t place = from, left = QUICK_RIGHT - (to - from) * QUICK_WIDTH; place < to; ++place, left += QUICK_WIDTH)
        if (x - left < QUICK_WIDTH) /* left of it: a large number */
            return place + 1u;
    return 0u;
}

/* A finger that was down before this picture of the row meant another one. Only the number of the line, and a value or a mark in the same
 * lines of the panel, leave all buttons as they are. Returns 1 for a picture with other buttons. */
static uint32_t note_new_picture(void)
{
    if (cine_quick_row_state.live.posted != cine_quick_row_state.live.served) /* Canon's task writes "drawn" now */
        return 0u;
    BARRIER();
    const uint32_t drawn = cine_quick_row_state.live.drawn[1];
    const uint32_t look = drawn & CINE_PANEL_WORD ? drawn & ~CINE_PANEL_MARKS : (drawn & LOOK_ROW) == QUICK_LINE_NUMBER ? QUICK_LINE_NUMBER : drawn;
    if (cine_quick_row_state.made == cine_quick_row_state.live.made)
        return 0u;
    const uint32_t changed = cine_quick_row_state.unseen || look != cine_quick_row_state.made_look; /* nobody saw a button before the first picture */
    cine_quick_row_state.unseen = 0u;
    if (changed)
        cine_quick_row_state.old = cine_quick_touch_state.contact;
    cine_quick_row_state.made = cine_quick_row_state.live.made;
    cine_quick_row_state.made_look = look;
    return changed;
}

/* Does what a tap on the symbol, the row or the panel does. contact: the tap, 0 when there was none. It counts only when the picture on the screen
 * is the one that is wanted now, and when the finger came down after that picture. */
static void follow_touch(uint32_t contact)
{
    uint32_t view[LIVE_VIEW_WORDS];
    if (cine_quick_row_state.closing) /* a row that closes chooses nothing more */
        contact = 0u;
    const uint32_t now = picture_is_current(view); /* first this: then no picture comes between the two looks */
    const uint32_t changed = note_new_picture();
    /* a tap that is over at the first look at other buttons meant none of them */
    if (!contact || contact == cine_quick_row_state.old || !now || view[0] || changed)
        return;
    if (QUICK_CONTACT_AREA(contact) == QUICK_AT_SYMBOL) {
        cine_quick_row_state.display = 0u;
        open_row(cine_quick_row_state.row ? QUICK_CLOSED : QUICK_FIRST);
        return;
    }
    if (QUICK_CONTACT_AREA(contact) == QUICK_AT_PANEL) {
        cine_quick_row_state.idle = 0u;
        follow_panel(cine_video_panel_finger_take(QUICK_CONTACT_X(contact), QUICK_CONTACT_Y(contact)));
        return;
    }
    const uint32_t place = find_place(contact);
    if (place && !cine_quick_line_hold_end(contact)) /* an empty place does nothing either */
        press_at(place - 1u, view[1]);
}

/* Where fingers are ours for one line of the row, as a QUICK_BOX. places: how many buttons. top: its upper edge. */
static uint32_t row_box(uint32_t places, uint32_t top)
{
    return places ? QUICK_BOX(QUICK_RIGHT - places * QUICK_WIDTH, top, places * QUICK_WIDTH, QUICK_HEIGHT) : 0u;
}

/* 1: Canon is about to make the wanted dialog. 0 after a refusal, until the next try is on its way */
static uint32_t dialog_is_coming(void)
{
    return cine_quick_row_state.live.posted != cine_quick_row_state.live.served
        || (!cine_quick_row_state.live.refused && cine_quick_row_state.live.why <= LIVE_NOT_WANTED);
}

/* Where fingers are ours: on the row that is on the screen and on the one that is about to come, so none that is meant for a button moves Canon's AF
 * point. While Canon makes no dialog nobody sees a button, and all fingers are Canon's */
static void write_boxes(void)
{
    uint32_t view[LIVE_VIEW_WORDS], symbol = 0u, places = 0u, panel = 0u;
    if (dialog_is_coming() && choose_view(view) && !view[0]) {
        if (view[1] & CINE_PANEL_WORD)
            panel = cine_video_panel_box(view[1]);
        else
            symbol = 1u;
        places = cine_quick_row_places_count(cine_quick_row_state.row);
    }
    if (cine_quick_row_state.live.dialog && !cine_quick_row_state.live.drawn[0]) {
        const uint32_t look = cine_quick_row_state.live.drawn[1], box = look & CINE_PANEL_WORD ? cine_video_panel_box(look) : 0u, drawn = box ? 0u
            : cine_quick_row_places_count(look & LOOK_ROW);
        symbol |= !box;
        places = drawn > places ? drawn : places;
        panel = box > panel ? box : panel; /* the height is in the highest bits */
    }
    cine_quick_touch_state.box[QUICK_AT_PANEL] = panel;
    const uint32_t lower = lower_count(places);
    cine_quick_touch_state.box[QUICK_AT_SYMBOL] = symbol ? QUICK_BOX(QUICK_SYMBOL_LEFT, QUICK_SYMBOL_TOP, QUICK_WIDTH, QUICK_SYMBOL_HEIGHT) : 0u;
    cine_quick_touch_state.box[QUICK_AT_ROW] = row_box(lower, QUICK_TOP);
    cine_quick_touch_state.box[QUICK_AT_UPPER] = row_box(places - lower, QUICK_UPPER_TOP);
    /* Beside the open panel every touch is Canon's */
    const uint32_t tap = cine_quick_tap_box_update(cine_quick_row_state.row != QUICK_PANEL && !cine_quick_row_api.read(CANON_GUI_DISPLAY)
        && row_is_possible(0u)),
        drag = cine_quick_row_state.free && places ? cine_quick_drag_box() : 0u;
    cine_quick_touch_state.box[QUICK_AT_DIAGRAM] = drag ? drag : tap; /* a free diagram that is away for a moment: a tap still knows where it was */
}

/* ---- on the worker: the keys of the viewfinder ---- */

/* The focus goes to the next place that has a button, and around at the ends */
static void move_focus(uint32_t right)
{
    const uint32_t look = current_look(cine_quick_row_state.display, cine_quick_row_state.row), places = cine_quick_row_places_count(look);
    uint32_t to = cine_quick_row_state.focus;
    for (uint32_t i = 0u; i < places; ++i) {
        to = right ? (to + 1u < places ? to + 1u : 0u) : (to ? to : places) - 1u;
        if (cine_quick_row_button_at(look, to) != QUICK_NONE)
            break;
    }
    cine_quick_row_state.focus = to;
}

/* Does what a key of the viewfinder does: moves the diagram, goes through the panel, or moves the focus and presses a button.
 * key: enum quick_key. was_held: SET had already gone on by itself, so its release presses nothing. */
static void apply_key(uint32_t key, uint32_t was_held)
{
    if (cine_quick_row_can_move_diagram()) {
        if (key == QUICK_KEY_SET || key == QUICK_KEY_MENU)
            cine_quick_row_state.free = 0u;
        else
            cine_quick_drag_move_by_key(key);
        return;
    }
    if (key == QUICK_KEY_MENU) /* SET was faster */
        return;
    if (cine_quick_row_state.row == QUICK_PANEL)
        follow_panel(cine_video_panel_key_press(key));
    else if (key != QUICK_KEY_SET)
        move_focus(key == QUICK_KEY_RIGHT);
    else if (!was_held)
        press_at(cine_quick_row_state.focus, current_look(cine_quick_row_state.display, cine_quick_row_state.row));
}

/* Takes all keys that have come since the last tick, and does what they say. there: the row is on the display in use, with nothing over it.
 * Otherwise the keys are only thrown away, so that they do nothing later. */
static void take_keys(uint32_t there)
{
    for (uint32_t key; (key = cine_quick_keys_next_take(cine_quick_row_state.row == QUICK_PANEL ? QUICK_KEYS_LIST : cine_quick_row_can_move_diagram()
            ? QUICK_KEYS_MOVE
            : QUICK_KEYS_ROW)) != QUICK_KEY_NONE;) {
        /* Accepted: when the release of a held SET gets lost, a tap right after it counts as that release, once */
        const uint32_t was_held = key == QUICK_KEY_SET && cine_quick_line_hold_end(QUICK_BY_KEY);
        cine_quick_row_state.idle = 0u;
        if (there && !cine_quick_row_state.closing && key != QUICK_KEY_PART) /* a row that closes chooses nothing more */
            apply_key(key, was_held);
    }
}

/* ---- on the worker: a button that is held ---- */

/* 1 + the place that a finger or SET holds down in the row of Select Line, 0: none */
static uint32_t find_held_place(uint32_t by)
{
    if (by == QUICK_BY_KEY)
        return cine_quick_keys_set_is_down() ? cine_quick_row_state.focus + 1u : 0u;
    BARRIER(); /* a point with the number of this contact is not older than it */
    const uint32_t point = cine_quick_touch_state.point, area = by & 7u << 29, place = find_place(by);
    if (!(point & QUICK_FINGER_DOWN) || QUICK_CONTACT_NUMBER(point) != QUICK_CONTACT_NUMBER(by) || by == cine_quick_row_state.old)
        return 0u;
    return place == find_place((point & ~(7u << 29)) | area) && QUICK_CONTACT_Y(point) - QUICK_TOP < QUICK_HEIGHT ? place : 0u;
}

/* The next step waits until the last one is on the screen, so a finger or SET never runs ahead of the number. At the first and the last line it moves
 * nothing any more, and then the row can close by itself: the release of SET may be lost. */
static void repeat_held_button(uint32_t there)
{
    uint32_t view[LIVE_VIEW_WORDS];
    const uint32_t by = cine_quick_row_state.display == FINDER ? QUICK_BY_KEY : cine_quick_touch_state.contact;
    const uint32_t place = there && cine_quick_row_state.row == QUICK_LINE_NUMBER && !cine_quick_row_state.closing ? find_held_place(by) : 0u;
    if (!cine_quick_line_hold_count(place, by) || !picture_is_current(view))
        return;
    const uint32_t button = cine_quick_row_button_at(cine_quick_row_state.row, place - 1u);
    if (button < QUICK_UP_10 || button == QUICK_MIDDLE)
        return;
    const uint32_t line = cine_line_read();
    cine_quick_line_repeat(button);
    if (cine_line_read() != line)
        cine_quick_row_state.idle = 0u;
}

/* ---- on the worker: opening and closing ---- */

/* The button, on the display in use */
static void toggle_row(uint32_t display)
{
    if (cine_quick_row_state.row) {
        cine_quick_row_state.closing = 1u;
        return;
    }
    if (!row_is_possible(display))
        return;
    cine_quick_keys_clear();
    (void)cine_quick_line_hold_end(QUICK_BY_KEY); /* a SET that was held when the row closed */
    cine_quick_row_state.idle = 0u;
    cine_quick_row_state.display = display;
    open_row(QUICK_FIRST);
    if (display == FINDER) /* who has found the button needs no hint any more */
        choose_setting(CINE_SET_QUICK_HINT, CINE_OFF);
}

/* The button works where the row does. The markers are also drawn over the live view for photos, and false color when it is on for photos: then their
 * button works there too */
static uint32_t button_works_here(uint32_t display)
{
    const uint32_t what = cine_setting_read(CINE_SET_BUTTON_SWITCHES);
    if (what < CINE_SWITCHES_COLOUR || !cine_quick_row_api.photo())
        return row_is_possible(display);
    return display <= FINDER && cine_live_dialog_picture_is_free(display) && (what == CINE_SWITCHES_MARKERS || !cine_page_why_refused(CINE_SET_FALSE_COLOR));
}

/* The button that was chosen in the menu, held for a second. In the row for the line a held SET goes on by itself, so there it stays a key of the row, in the
 * viewfinder, where keys choose */
static uint32_t watch_button(uint32_t display)
{
    static const uint8_t codes[] = {[CINE_BUTTON_OFF] = 0u, [CINE_BUTTON_DOF] = 0u, [CINE_BUTTON_MAGNIFY] = QUICK_CODE_MAGNIFY,
        [CINE_BUTTON_SET] = QUICK_CODE_SET};
    const uint32_t button = cine_setting_read(CINE_SET_QUICK_BUTTON), code = codes[button];
    const uint32_t line = code == QUICK_CODE_SET && cine_quick_row_state.row == QUICK_LINE_NUMBER && cine_quick_row_state.display == FINDER;
    const uint32_t level = cine_quick_keys_long_press_check(), key = cine_quick_hold_tick(!line && button_works_here(display) ? code : 0u);
    return code ? key : level && button == CINE_BUTTON_DOF;
}

/* What it does: the row; or the diagram on one display or on both, false color or the markers go away and come back */
static void switch_tool(uint32_t display)
{
    const uint32_t what = cine_setting_read(CINE_SET_BUTTON_SWITCHES);
    const uint32_t rear = cine_setting_read(CINE_SET_SCOPE_REAR) == CINE_ON, finder = cine_setting_read(CINE_SET_SCOPE_FINDER) == CINE_ON;
    if (what == CINE_SWITCHES_BAR) {
        toggle_row(display);
        return;
    }
    if (!button_works_here(display) || cine_video_page_is_busy())
        return;
    if (what >= CINE_SWITCHES_COLOUR) {
        cine_page_tool_switch(what == CINE_SWITCHES_COLOUR ? CINE_SET_FALSE_COLOR : CINE_SET_MARKERS);
        return;
    }
    const uint32_t to = (what == CINE_SWITCHES_ALL ? rear || finder : what == CINE_SWITCHES_REAR ? rear : finder) ? CINE_OFF : CINE_ON;
    if (what != CINE_SWITCHES_FINDER)
        choose_setting(CINE_SET_SCOPE_REAR, to);
    if (what != CINE_SWITCHES_REAR)
        choose_setting(CINE_SET_SCOPE_FINDER, to);
}

/* Has the diagram that is chosen the size Fullscreen? Then it cannot be moved. */
static uint32_t is_fullscreen(void)
{
    const uint32_t vector = CINE_KIND_LIKE_VECTOR(cine_setting_read(CINE_SET_SCOPE_KIND));
    return cine_setting_read(vector ? CINE_SET_VECTOR_SIZE : CINE_SET_WAVEFORM_SIZE) == CINE_FULLSCREEN;
}

/* One step of the quick row: the button, keys, fingers, the panel, the hint, and the dialog. Our task calls this at each tick. Nothing happens
 * when Canon's program is not the known one. */
void cine_quick_row_tick(void)
{
    if (!cine_quick_row_api.active())
        return; /* Canon's program is another one, and no finger is ours */
    const uint32_t display = cine_quick_row_api.read(CANON_GUI_DISPLAY), contact = cine_quick_touch_tick();
    const uint32_t there = cine_quick_row_state.row && display == cine_quick_row_state.display && row_is_possible(display);
    cine_quick_row_state.away = !cine_quick_row_state.row || there ? 0u : cine_quick_row_state.away + 1u;
    if (cine_quick_row_state.away >= AWAY)
        cine_quick_row_state.closing = 1u;
    cine_quick_row_state.unseen = cine_quick_row_state.unseen || !there; /* until the next picture: note_new_picture() */
    if (watch_button(display))
        switch_tool(display);
    if (cine_quick_row_state.row && cine_quick_row_state.display == FINDER)
        take_keys(there);
    if (cine_quick_row_state.row && (cine_quick_row_state.display == FINDER || cine_quick_row_state.row == QUICK_PANEL) && ++cine_quick_row_state.idle >= IDLE)
        cine_quick_row_state.closing = 1u;
    follow_touch(contact);
    repeat_held_button(there);
    if (cine_quick_row_state.row == QUICK_PANEL)
        cine_video_panel_tick(cine_quick_row_state.display);
    if (cine_quick_row_state.closing) {
        cine_quick_row_state.row = QUICK_CLOSED;
        cine_quick_row_state.closing = 0u;
    }
    /* locked again when the row closes, and Fullscreen has one place */
    cine_quick_row_state.free = cine_quick_row_state.free && cine_quick_row_state.row && !is_fullscreen();
    cine_quick_drag_tick(cine_quick_row_state.free);
    if (contact && QUICK_CONTACT_AREA(contact) == QUICK_AT_DIAGRAM) /* after the step, which says whether this contact has moved the diagram */
        cine_quick_tap_resize(contact);
    cine_quick_menu_tick();
    cine_quick_hint_tick(display == FINDER && !cine_quick_row_state.row && row_is_possible(FINDER) && !cine_quick_row_api.read(CINE_CLIP));
    write_boxes(); /* before the request for the dialog */
    cine_live_dialog_tick(&cine_quick_row_state.live, &owner);
}
