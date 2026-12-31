/* No hardware: works with Canon's functions and memory.
 * The description of the page for a number (cine_menu_number.h).
 *
 * Canon has a page for a number of three digits, and another one with a line of text above such digits. Both are copied in the camera, from Canon's own ROM,
 * after a check of their form, so that this file holds none of them. The last digit is taken twice, all digits get their places, and the line of text a
 * number of its own. The digits and the words of the line come later, when the page is open (cine_menu_number.c).
 *
 * An item is a head of 16 bytes and its properties one after the other: a word with number, form and length, then the value. */
#include "cine_dialog.h"
#include "cine_menu_number.h"
#include "cine_menu.h"

#define DIGITS_ITEMS 17u /* what Canon's page with three digits has, CANON_DIALOG_NUMBER_PAGE */
#define DIGITS_PROPERTIES 91u
#define DIGITS_WORDS 281u
#define LINE_ITEMS 39u      /* and the one with a line of text, CANON_DIALOG_LINE_PAGE */
#define LINE_PLACE 6u       /* so many items stand before the line */
#define LINE_ITEM 8u
#define LINE_WORDS 8u
#define ITEMS (DIGITS_ITEMS + 5u) /* the fourth digit with its field and frame, the line and the sign */
#define KIND_LINE_OF_TEXT 14u
#define HEAD_WORDS (CINE_FORM_HEAD_BYTES / 4u)
#define ITEM_WORDS 4u
#define ITEM_WORDS_MOST 40u
#define WINDOW_BYTES 52u
#define ROM_START 0xE0000000u
#define ROM_BYTES 0x04000000u
#define PAGE_BYTES 0x800u /* so much of a page of Canon's is read at the most */
/* A field for a finger reaches over the gap to the next digits: 12 steps. The last one ends with its digit */
#define GAP 12u
#define FIELD_AT_END 62u

/* Reads a word of Canon's memory. */
static uint32_t word(uint32_t address)
{
    return cine_live_dialog_api.read(address);
}

/* The address of a page of Canon's with so many items, whose head is one whole screen, or 0 */
static uint32_t find_canon_page(uint32_t number, uint32_t items)
{
    const uint32_t page = CANON_DIALOGS + word(CANON_DIALOGS + 4u * number);
    if ((page & 3u) || page - ROM_START > ROM_BYTES - PAGE_BYTES)
        return 0u;
    return word(page) == 1u && word(page + 4u) == (1u | items << 16) && (word(page + 28u) & 0xFFFFu) == WINDOW_BYTES ? page : 0u;
}

/* The words of the item at this address, found by going through its properties, or 0: that is no item */
static uint32_t item_length(uint32_t item)
{
    uint32_t words = ITEM_WORDS;
    for (uint32_t left = word(item) >> 16; left; --left) {
        const uint32_t bytes = words < ITEM_WORDS_MOST ? word(item + 4u * words) >> 24 : 1u;
        if (bytes & 3u)
            return 0u;
        words += 1u + bytes / 4u;
    }
    return words <= ITEM_WORDS_MOST ? words : 0u;
}

/* Copies words from Canon's description of a page. Returns the place behind them. */
static uint32_t *copy_words(uint32_t *to, uint32_t from, uint32_t words)
{
    for (uint32_t i = 0u; i < words; ++i)
        to[i] = word(from + 4u * i);
    return to + words;
}

/* Digit n with its field and its frame gets its place */
static void place_digit(uint32_t *item, uint32_t n, uint32_t is_field)
{
    const uint32_t x = NUMBER_LEFT + NUMBER_STEP * n, from = is_field && n ? GAP : 0u;
    item[2] = (item[2] & 0xFFFF0000u) | (x - from);
    if (is_field)
        item[3] = (item[3] & 0xFFFF0000u) | (n && n < 3u ? NUMBER_STEP : FIELD_AT_END);
}

/* The items of the page of digits as they are, but in our places. "last": where those of the last digit stand. 0: the page has another form */
static uint32_t copy_digits(uint32_t *out, uint32_t page, uint32_t *last[3])
{
    static const uint8_t kinds[DIGITS_ITEMS] = {2u, 2u, 22u, 22u, 22u, 10u, 10u, 10u, 3u, 3u, 3u, 22u, 10u, 1u, 22u, 10u, 1u};
    uint32_t at = HEAD_WORDS;
    (void)copy_words(out, page, HEAD_WORDS);
    for (uint32_t i = 0u; i < DIGITS_ITEMS; ++i) {
        const uint32_t words = item_length(page + 4u * at), n = i - (NUMBER_FIELD - NUMBER_OK);
        if (!words || at + words > DIGITS_WORDS)
            return 0u;
        (void)copy_words(out + at, page + 4u * at, words);
        if ((out[at] & 0xFFFFu) != kinds[i] || out[at + 1u] != NUMBER_OK + i)
            return 0u;
        if (n < 9u) { /* three fields, three frames, three digits */
            const uint32_t group = n < 3u ? 0u : n < 6u ? 1u : 2u;
            place_digit(out + at, n - 3u * group, !group);
            last[group] = out + at;
        }
        at += words;
    }
    return at == DIGITS_WORDS && out[2] == DIGITS_PROPERTIES;
}

/* The line of text from the other page, if there is room for it before "end". Returns the end of the description, or 0 */
static uint32_t *copy_line(uint32_t *to, const uint32_t *end, uint32_t page)
{
    uint32_t at = page + CINE_FORM_HEAD_BYTES;
    for (uint32_t i = 0u; i < LINE_PLACE; ++i) {
        const uint32_t words = item_length(at);
        if (!words)
            return 0;
        at += 4u * words;
    }
    if (word(at) != (KIND_LINE_OF_TEXT | 2u << 16) || word(at + 4u) != LINE_ITEM || item_length(at) != LINE_WORDS || end - to < (int32_t)LINE_WORDS)
        return 0;
    (void)copy_words(to, at, LINE_WORDS);
    to[1] = NUMBER_RANGE;
    return to + LINE_WORDS;
}

/* Writes the description of the page for a number, from two of Canon's pages: the digits from one, the line with the range from the other. Canon's
 * page has three digits, so the fourth is a copy of the last one.
 * out, room: where it goes, and how many words there are.
 * Returns how many words it has. 0: Canon's pages have another form, or there is no room; then "out" has nothing to use. */
uint32_t cine_video_number_form_make(uint32_t *out, uint32_t room)
{
    const uint32_t digits = find_canon_page(CANON_DIALOG_NUMBER_PAGE, DIGITS_ITEMS), line = find_canon_page(CANON_DIALOG_LINE_PAGE, LINE_ITEMS);
    const uint32_t *const end = out + NUMBER_FORM_BYTES / 4u;
    uint32_t *last[3], *to = out + DIGITS_WORDS, properties = DIGITS_PROPERTIES + 2u;
    if (!digits || !line || room < NUMBER_FORM_BYTES / 4u || !copy_digits(out, digits, last))
        return 0u;
    for (uint32_t group = 0u; group < 3u; ++group) { /* the fourth digit */
        const uint32_t *const from = last[group];
        const uint32_t words = item_length(digits + 4u * (uint32_t)(from - out));
        if (!words || words > (uint32_t)(end - to)) /* a longer digit than the one that we know, and shorter items before it */
            return 0u;
        for (uint32_t i = 0u; i < words; ++i)
            to[i] = from[i];
        to[1] = NUMBER_FIELD_4 + group;
        place_digit(to, 3u, !group);
        properties += to[0] >> 16;
        to += words;
    }
    to = copy_line(to, end, line);
    if (!to)
        return 0u;
    if (end - to < (int32_t)LINE_WORDS)
        return 0u;
    for (uint32_t i = 0u; i < LINE_WORDS; ++i) /* the text of the line once more, for the sign */
        to[i] = to[(int32_t)i - (int32_t)LINE_WORDS];
    to[1] = NUMBER_SIGN;
    to[2] = NUMBER_SIGN_X | NUMBER_SIGN_Y << 16;
    to[3] = (to[3] & 0xFFFF0000u) | NUMBER_SIGN_WIDTH;
    to += LINE_WORDS;
    properties += 2u;
    if (to != end) /* it has to fill its room exactly */
        return 0u;
    out[1] = 1u | ITEMS << 16;
    out[2] = properties;
    return NUMBER_FORM_BYTES / 4u;
}
