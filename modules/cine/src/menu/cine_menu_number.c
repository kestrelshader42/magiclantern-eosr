/* No hardware: works with Canon's functions and memory.
 * The page for a number (cine_menu_number.h): opening it, and what Canon calls while it is open. All of it runs on Canon's task for its GUI.
 *
 * Canon's own code draws the items, moves the focus and says what a finger means. Which key does what is decided here, because the dials and "up" change a
 * digit on this page, where on the other pages they move the focus. */
#include "cine_dialog.h"
#include "cine_menu_number.h"
#include "cine_menu.h"
#include "cine_menu_settings.h"

struct cine_number_state cine_number_state;

/* Canon's events and the answers to them */
#define NOT_OURS 100u
#define USED 101u
#define EVENT_KEYS 0x800u
#define EVENT_SET 0x83Cu
#define EVENT_STICK_PRESSED 0x816u
/* Properties of a digit */
#define DIGIT_HIGHEST 0x000C2300u
#define DIGIT_VALUE 0x000C2400u
#define LINE_OF_TEXT 0x0000000Bu
/* What a finger is on, and what Canon's function answers. For an arrow: pressed, held on, let go */
enum { TOUCH_DIGIT, TOUCH_ARROW, TOUCH_BUTTON, TOUCH_KINDS };
#define TAPPED 1u
#define TAKE_FOCUS 2u
#define ARROW_PRESSED 1u
#define ARROW_REPEATS 6u
#define ARROW_FREE 4u
#define ROM_START 0xE0000000u

/* The places of the focus from left to right: the item with the focus, its field for a finger, its frame */
#define PLACES (CINE_DIGITS + 2u)
static const uint8_t places[PLACES][3] = {
    {NUMBER_DIGIT, NUMBER_FIELD, NUMBER_FRAME},
    {NUMBER_DIGIT + 1, NUMBER_FIELD + 1, NUMBER_FRAME + 1},
    {NUMBER_DIGIT + 2, NUMBER_FIELD + 2, NUMBER_FRAME + 2},
    {NUMBER_DIGIT_4, NUMBER_FIELD_4, NUMBER_FRAME_4},
    {NUMBER_OK, NUMBER_OK, NUMBER_OK},
    {NUMBER_CANCEL, NUMBER_CANCEL, NUMBER_CANCEL},
};
#define PLACE_OK CINE_DIGITS

/* ---- the number ---- */

/* The numbers that can be chosen */
static struct cine_number number_range(void)
{
    if (cine_number_state.of != CINE_NUMBER_OF_LINE)
        return cine_marker_range(cine_number_state.of);
    return cine_line_range();
}

/* The number that is set now, of the line or of a marker. */
static int32_t read_number(void)
{
    if (cine_number_state.of != CINE_NUMBER_OF_LINE)
        return cine_marker_read(cine_number_state.of);
    return (int32_t)cine_line_read();
}

/* Keeps the number of the page as the setting. */
static void store_number(void)
{
    if (cine_number_state.of != CINE_NUMBER_OF_LINE) {
        cine_marker_choose(cine_number_state.of, cine_number_state.number);
        return;
    }
    cine_line_choose((uint32_t)cine_number_state.number);
}

/* The number without its minus. */
static uint32_t absolute(int32_t number)
{
    return number < 0 ? 0u - (uint32_t)number : (uint32_t)number;
}

/* Shows the number of the page: its four digits, and a minus or a point. */
static void write_digits(uint32_t dialog)
{
    for (uint32_t n = 0u; n < CINE_DIGITS; ++n)
        cine_video_page_number_set(dialog, places[n][0], DIGIT_VALUE, cine_video_number_digit(absolute(cine_number_state.number), n));
    cine_video_page_text_set(dialog, NUMBER_SIGN, LINE_OF_TEXT, number_range().point ? "." : cine_number_state.number < 0 ? "-" : "");
}

/* Shows which numbers can be chosen, as "Available Range : 0~1079". */
static void write_range(uint32_t dialog, const struct cine_number *of)
{
    static const char before[] = "Available Range : ";
    char words[sizeof before + 2u * CINE_NUMBER_BYTES];
    uint32_t at = 0u;
    for (; before[at]; ++at)
        words[at] = before[at];
    at += cine_video_number_words(of->lowest, of->point, words + at);
    words[at++] = '~';
    (void)cine_video_number_words(of->highest, of->point, words + at);
    cine_video_page_text_set(dialog, NUMBER_RANGE, LINE_OF_TEXT, words);
}

/* ---- the focus ---- */

/* The two arrows stand above and below the digit with the focus. On a button there are none. While touch is off in the camera only the pictures of the
 * arrows are seen, nearer to the digit. */
static void place_arrows(uint32_t dialog)
{
    static const struct { uint8_t item, always; int8_t x; uint16_t y, y_alone; } parts[] = {
        {NUMBER_UP_FIELD, 0u, -61, 88u, 0u},      {NUMBER_UP_PATCH, 0u, -19, 138u, 0u},     {NUMBER_UP_ARROW, 1u, 11, 159u, 184u},
        {NUMBER_DOWN_FIELD, 0u, -61, 280u, 0u},   {NUMBER_DOWN_PATCH, 0u, -19, 286u, 0u},   {NUMBER_DOWN_ARROW, 1u, 11, 307u, 282u},
    };
    const uint32_t touch = cine_number_api.touch_is_on(), digit = cine_number_state.focus < CINE_DIGITS,
        x = NUMBER_LEFT + NUMBER_STEP * cine_number_state.focus;
    for (uint32_t i = 0u; i < sizeof parts / sizeof *parts; ++i)
        if (digit && (touch || parts[i].always))
            cine_number_api.move(dialog, x + (uint32_t)parts[i].x, touch ? parts[i].y : parts[i].y_alone, parts[i].item);
    for (uint32_t i = 0u; i < sizeof parts / sizeof *parts; ++i)
        cine_menu_api.visible(dialog, parts[i].item, digit && (touch || parts[i].always));
    if (touch) {
        cine_number_api.look(dialog, NUMBER_UP_PATCH, 1u);
        cine_number_api.look(dialog, NUMBER_DOWN_PATCH, 1u);
    }
}

/* Moves the frame to another digit or button. place: 0 to 3 a digit, then OK and Cancel. */
static void set_focus(uint32_t page, uint32_t dialog, uint32_t place)
{
    cine_number_state.focus = place;
    cine_number_api.focus(page, places[place][0]);
    place_arrows(dialog);
}

/* ---- what Canon calls while the page is open ---- */

/* The page goes, inside one picture, and the one with the row stands there again */
static uint32_t close_page(uint32_t page, uint32_t keep)
{
    if (keep && cine_number_state.number != cine_number_state.before) /* an unchanged line keeps its exact place in the picture */
        store_number();
    cine_menu_api.lock();
    cine_menu_api.hold();
    cine_menu_api.remove(page); /* calls forget_number_page() */
    cine_menu_api.unlock();
    cine_menu_api.resume(); /* after it: while the lock is on this one does nothing */
    return USED;
}

/* Changes the digit in the frame by one step and shows the new number. up: 1 up, 0 down. */
static void change_digit(uint32_t dialog, uint32_t up)
{
    const struct cine_number of = number_range();
    cine_number_state.number = cine_video_number_step(&of, cine_number_state.number, cine_number_state.focus, up);
    write_digits(dialog);
}

enum { KEY_UP, KEY_DOWN, KEY_RIGHT, KEY_LEFT, KEY_SET, KEY_NONE };
/* What a key means here. Up, down, right and left each come from the cross keys, the joystick and another button */
static uint32_t key_meaning(uint32_t event)
{
    static const uint8_t numbers_of[4][3] = {{0x0Eu, 0x15u, 0x26u}, {0x10u, 0x17u, 0x2Au}, {0x0Au, 0x19u, 0x28u}, {0x0Cu, 0x13u, 0x2Cu}};
    if (event == EVENT_SET || event == EVENT_STICK_PRESSED)
        return KEY_SET;
    const uint32_t dial = live_dial_direction(event);
    if (dial != LIVE_DIAL_NONE) /* on a digit a step forward is one up, on a button it goes on */
        return (cine_number_state.focus < CINE_DIGITS ? KEY_UP : KEY_RIGHT) + (dial == LIVE_DIAL_BACK);
    for (uint32_t key = KEY_UP; key <= KEY_LEFT; ++key)
        for (uint32_t i = 0u; i < 3u; ++i)
            if (event == EVENT_KEYS + numbers_of[key][i])
                return key;
    return KEY_NONE;
}

/* Does what a key does on this page. SET on OK or Cancel closes it; up and down change the digit in the frame; left and right move the frame; SET
 * on a digit goes on to the next one.
 * pressed: KEY_... Returns USED, or what closing the page answers. */
static uint32_t press_key(uint32_t page, uint32_t dialog, uint32_t pressed)
{
    uint32_t to = cine_number_state.focus;
    if (pressed == KEY_SET && cine_number_state.focus >= PLACE_OK)
        return close_page(page, cine_number_state.focus == PLACE_OK);
    if (pressed == KEY_UP || pressed == KEY_DOWN) {
        if (cine_number_state.focus < CINE_DIGITS)
            change_digit(dialog, pressed == KEY_UP);
    } else {
        to = pressed == KEY_LEFT ? (to ? to : PLACES) - 1u : to + 1u < PLACES ? to + 1u : 0u;
        set_focus(page, dialog, to);
    }
    cine_menu_api.draw(dialog);
    return USED;
}

/* A finger is on an arrow. Its function says when the number changes: at once, and again and again while it is held */
static void touch_arrow(uint32_t dialog, uint32_t up, uint32_t action)
{
    uint32_t *const state = cine_number_state.touch[TOUCH_ARROW];
    const uint32_t does = cine_number_api.arrow(state[5], action, state);
    if ((does == ARROW_PRESSED || does == ARROW_REPEATS) && cine_number_state.focus < CINE_DIGITS)
        change_digit(dialog, up);
    if (does == ARROW_PRESSED || does == ARROW_FREE)
        cine_number_api.look(dialog, up ? NUMBER_UP_PATCH : NUMBER_DOWN_PATCH, does == ARROW_FREE);
    cine_menu_api.draw(dialog);
}

/* Does what a finger on a digit, an arrow or a button does. Canon's own function says what the finger means.
 * item: what is under the finger. action: what the finger does, as Canon tells it. Returns USED, or what closing the page answers. */
static uint32_t touch_item(uint32_t page, uint32_t dialog, uint32_t item, uint32_t action)
{
    const uint32_t arrow = item == NUMBER_UP_FIELD || item == NUMBER_DOWN_FIELD;
    uint32_t place = 0u;
    while (!arrow && places[place][1] != item)
        ++place;
    uint32_t *const state = cine_number_state.touch[arrow ? TOUCH_ARROW : place < CINE_DIGITS ? TOUCH_DIGIT : TOUCH_BUTTON];
    if (!(state[5] & 1u) || state[5] < ROM_START) /* touch was off in the camera when the page was opened */
        return USED;
    if (arrow) {
        touch_arrow(dialog, item == NUMBER_UP_FIELD, action);
        return USED;
    }
    const uint32_t does = cine_number_api.finger(state[5], places[cine_number_state.focus][1], item, action, state);
    if (place >= PLACE_OK)
        return does == TAPPED ? close_page(page, place == PLACE_OK) : USED;
    if (does == TAKE_FOCUS) {
        set_focus(page, dialog, place);
        cine_menu_api.draw(dialog);
    }
    return USED;
}

/* 1: this event is the number of an item that a finger or SET can press */
static uint32_t is_pressable(uint32_t event)
{
    for (uint32_t place = 0u; place < PLACES; ++place)
        if (event == places[place][1])
            return 1u;
    return event == NUMBER_UP_FIELD || event == NUMBER_DOWN_FIELD;
}

/* All that is not for a digit, a button or an arrow is for Canon: above all the end of the page, which Canon does with it */
static uint32_t take_number_event(uint32_t event, uint32_t a, uint32_t b)
{
    const uint32_t dialog = cine_video_page_dialog(CINE_PAGE_NUMBER), page = cine_menu_state.page[CINE_PAGE_NUMBER];
    if (!dialog)
        return NOT_OURS;
    cine_video_page_colors_reapply();
    if (is_pressable(event)) {
        if (b)
            return touch_item(page, dialog, event, a);
        return event == NUMBER_OK || event == NUMBER_CANCEL ? close_page(page, event == NUMBER_OK) : USED; /* SET on a button */
    }
    const uint32_t pressed = key_meaning(event);
    return pressed == KEY_NONE ? NOT_OURS : press_key(page, dialog, pressed);
}

/* Canon calls this when the page closes, whoever closes it. */
static void forget_number_page(void)
{
    cine_video_page_forget(CINE_PAGE_NUMBER);
}

/* ---- opening ---- */

/* Tells Canon which frame belongs to which digit or button, and has the frames made ready. */
static void write_frames(uint32_t page)
{
    for (uint32_t n = 0u; n < PLACES; ++n) {
        cine_number_state.frames[n][0] = places[n][2];
        cine_number_state.frames[n][1] = 0u;
        cine_number_state.frames[n][2] = places[n][0];
        cine_number_state.frames[n][3] = n < CINE_DIGITS;
    }
    /* before the next one, which makes them ready. That one runs once only, or the frames get smaller again */
    cine_number_api.frames(page, cine_number_state.frames, PLACES);
    cine_menu_api.touch_fields(page, 0, 0u);
}

/* Canon keeps the address of "targets" and of the states */
static void set_touch_fields(uint32_t dialog)
{
    static const uint32_t kinds[TOUCH_KINDS] = {16u, 9u, 0u}; /* Canon's numbers of digit, arrow and button; behind them, the group */
    static const struct cine_menu_touch targets[] = {
        {NUMBER_FIELD, 16u, 0u}, {NUMBER_FIELD + 1, 16u, 0u}, {NUMBER_FIELD + 2, 16u, 0u}, {NUMBER_FIELD_4, 16u, 0u},
        {NUMBER_DOWN_FIELD, 9u, 1u}, {NUMBER_UP_FIELD, 9u, 1u}, {NUMBER_CANCEL, 0u, 2u}, {NUMBER_OK, 0u, 2u},
    };
    static const struct cine_number_pair with_touch[] = {
        {NUMBER_FIELD, 1u}, {NUMBER_FIELD + 1, 1u}, {NUMBER_FIELD + 2, 1u}, {NUMBER_FIELD_4, 1u}, {NUMBER_FRAME, 1u}, {NUMBER_FRAME + 1, 1u},
        {NUMBER_FRAME + 2, 1u}, {NUMBER_FRAME_4, 1u}, {NUMBER_DOWN_FIELD, 1u}, {NUMBER_DOWN_PATCH, 1u}, {NUMBER_DOWN_ARROW, 1u}, {NUMBER_UP_FIELD, 1u},
        {NUMBER_UP_PATCH, 1u}, {NUMBER_UP_ARROW, 1u},
    };
    const uint32_t touch = cine_number_api.touch_is_on(), count = sizeof targets / sizeof *targets;
    for (uint32_t kind = 0u; kind < TOUCH_KINDS; ++kind) {
        for (uint32_t i = 0u; i < 6u; ++i)
            cine_number_state.touch[kind][i] = 0u;
        if (touch)
            cine_menu_api.touch_state(dialog, kinds[kind], cine_number_state.touch[kind], sizeof cine_number_state.touch[kind], targets, count);
    }
    if (touch)
        cine_menu_api.touch_more(dialog, targets, count);
    cine_number_api.only_touch(dialog, with_touch, sizeof with_touch / sizeof *with_touch); /* before the focus, which shows its frame again */
}

/* Opens the page on which a number is typed digit by digit. A row of the menu calls this on Canon's GUI task.
 * number: enum cine_marker_number, or CINE_NUMBER_OF_LINE. title: the words at the top. When Canon makes no page, the one before stays. */
void cine_video_number_open(uint32_t number, const char *title)
{
    uint32_t dialog;
    const uint32_t page = cine_video_page_make(CINE_PAGE_NUMBER, take_number_event, forget_number_page, &dialog);
    if (!page)
        return;
    cine_number_state.of = number;
    const struct cine_number of = number_range();
    const uint32_t largest = absolute(of.lowest) > absolute(of.highest) ? absolute(of.lowest) : absolute(of.highest);
    cine_number_state.number = cine_number_state.before = read_number();
    write_frames(page);
    cine_menu_api.title(page, CANON_TEXT_ID_BATTERY_INFO); /* it gives the title its form and colours; then our own words */
    cine_video_page_title_draw(page, title);
    set_touch_fields(dialog);
    set_focus(page, dialog, 0u);
    cine_video_page_number_set(dialog, NUMBER_DIGIT, DIGIT_HIGHEST, cine_video_number_digit(largest, 0u));
    cine_number_api.move(dialog, of.point ? NUMBER_POINT_X : NUMBER_SIGN_X, NUMBER_SIGN_Y, NUMBER_SIGN);
    write_digits(dialog);
    write_range(dialog, &of);
    cine_menu_api.show(page);
}
