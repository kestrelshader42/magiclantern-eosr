/* No hardware: works with Canon's functions and memory.
 * Fields and words in the form in which Canon's window system keeps a dialog (cine_dialog.h).
 *
 * A dialog has a head, its window, and then its items one after the other. An item is a kind with four numbers for number and place, and
 * behind them its properties: number, form and value. The properties are those that Canon gives the same kinds in its own dialogs.
 * Items are numbered from 2 on, as Canon does it. */
#include "cine_dialog.h"

#define ROM_START 0xE0000000u
#define ROM_BYTES 0x04000000u
#define HEAD_WORDS (LIVE_DIALOG_HEAD_BYTES / 4u)
#define FIRST_ITEM 2u

#define KIND_PICTURE 1u
#define KIND_RECTANGLE 10u
#define KIND_TEXT 14u
#define FIELD_PROPERTIES 7u
#define WORD_PROPERTIES 9u
#define BUTTON_PROPERTIES 8u
#define PICTURE_PROPERTIES 9u
/* Forms of a value */
#define FLAG 0u
#define NUMBER 1u
#define LETTERS 2u
#define COLOUR 3u
#define PICTURE 4u
#define SIZE 9u
#define SMALL 10u
/* Colours: this bit and a number in Canon's table */
#define COLOURS 0x40000000u
#define WHITE (COLOURS | 1u)
#define BLACK (COLOURS | 2u)
#define GREY (COLOURS | 0x34u)
#define BUTTON_INSIDE (COLOURS | 0x19u)
#define BUTTON_EDGE (COLOURS | 0x77u)
#define CHOSEN_INSIDE (COLOURS | 0x5Au)
#define CHOSEN_EDGE (COLOURS | 0x59u)
#define PICTURE_EDGE (COLOURS | 0x86u)
#define ROUND_CORNERS (COLOURS | 11u) /* a picture in the same table */
/* The numbers of the properties. The same number means something else in another kind */
#define ANY_OFF_1 0x03u /* two things that Canon switches off in each of these items */
#define ANY_OFF_2 0x04u
#define FIELD_FILLED 0x09u
#define FIELD_EDGE_WIDTH 0x0Bu
#define FIELD_ROUND 0x0Du
#define FIELD_CORNERS 0x0Fu
#define FIELD_INSIDE 0x10u
#define FIELD_LEFT_AND_TOP 0x11u /* the edge */
#define FIELD_RIGHT_AND_BOTTOM 0x12u
#define PICTURE_NUMBER 0x0Eu
#define PICTURE_COLOUR 0x0Fu
#define PICTURE_WITH_EDGE 0x14u
#define PICTURE_EDGE_WIDTH 0x15u
#define PICTURE_EDGE_COLOUR 0x16u
#define PICTURE_WIDTH 0x19u
#define PICTURE_HEIGHT 0x1Au
#define TEXT_COLOUR 0x08u
#define TEXT_LETTERS 0x09u
#define TEXT_PLACE 0x0Du
#define TEXT_EDGE 0x0Fu
#define TEXT_EDGE_COLOUR 0x15u
#define TEXT_IN_POINTS 0x16u /* the size is given in points */
#define TEXT_POINTS 0x17u
#define IN_THE_MIDDLE 1u /* TEXT_PLACE */

/* Reads a word of Canon's memory. */
static uint32_t word(uint32_t address)
{
    return cine_live_dialog_api.read(address);
}

/* Two numbers of 16 bits in one word */
static uint32_t pair(uint32_t low, uint32_t high)
{
    return (low & 0xFFFFu) | high << 16;
}

/* Adds one property of an item: its number, the form of the value and the value. Returns the place for the next one, as all functions here do that
 * write something. */
static uint32_t *write_property(uint32_t *out, uint32_t number, uint32_t form, uint32_t value)
{
    *out++ = number << 8 | form << 16 | 4u << 24; /* 4: the bytes of the value */
    *out++ = value;
    return out;
}

/* Begins an item: what it is, how many properties follow, its number in the dialog, and its place and size. */
static uint32_t *write_head(uint32_t *out, uint32_t kind, uint32_t properties, uint32_t number, const struct live_dialog_item *item)
{
    *out++ = pair(kind, properties);
    *out++ = number;
    *out++ = pair((uint16_t)item->x, (uint16_t)item->y);
    *out++ = pair(item->w, item->h);
    out = write_property(out, ANY_OFF_1, FLAG, 0u);
    return write_property(out, ANY_OFF_2, FLAG, 0u);
}

/* Adds a filled rectangle with an edge. inside, edge: their colors. */
static uint32_t *write_rectangle(uint32_t *out, uint32_t number, const struct live_dialog_item *item, uint32_t inside, uint32_t edge)
{
    out = write_head(out, KIND_RECTANGLE, FIELD_PROPERTIES, number, item);
    out = write_property(out, FIELD_FILLED, FLAG, 1u);
    out = write_property(out, FIELD_EDGE_WIDTH, NUMBER, 1u);
    out = write_property(out, FIELD_INSIDE, COLOUR, inside);
    out = write_property(out, FIELD_LEFT_AND_TOP, COLOUR, edge);
    return write_property(out, FIELD_RIGHT_AND_BOTTOM, COLOUR, edge);
}

/* As Canon draws the ground of its touch icons over the live picture, in the same colours and with the same round corners */
static uint32_t *write_button(uint32_t *out, uint32_t number, const struct live_dialog_item *item)
{
    const uint32_t chosen = item->colour == LIVE_BUTTON_CHOSEN, edge = chosen ? CHOSEN_EDGE : BUTTON_EDGE;
    out = write_head(out, KIND_RECTANGLE, BUTTON_PROPERTIES, number, item);
    out = write_property(out, FIELD_FILLED, FLAG, 1u);
    out = write_property(out, FIELD_ROUND, FLAG, 1u);
    out = write_property(out, FIELD_CORNERS, PICTURE, ROUND_CORNERS);
    out = write_property(out, FIELD_INSIDE, COLOUR, item->colour == LIVE_BUTTON_SOLID ? BLACK : chosen ? CHOSEN_INSIDE : BUTTON_INSIDE);
    out = write_property(out, FIELD_LEFT_AND_TOP, COLOUR, edge);
    return write_property(out, FIELD_RIGHT_AND_BOTTOM, COLOUR, edge);
}

/* Adds one of Canon's pictures, white with a dark edge, as large as the item says. */
static uint32_t *write_picture(uint32_t *out, uint32_t number, const struct live_dialog_item *item)
{
    out = write_head(out, KIND_PICTURE, PICTURE_PROPERTIES, number, item);
    out = write_property(out, PICTURE_NUMBER, PICTURE, COLOURS | item->colour);
    out = write_property(out, PICTURE_COLOUR, COLOUR, WHITE);
    out = write_property(out, PICTURE_WITH_EDGE, FLAG, 1u);
    out = write_property(out, PICTURE_EDGE_WIDTH, SIZE, 2u);
    out = write_property(out, PICTURE_EDGE_COLOUR, COLOUR, PICTURE_EDGE);
    out = write_property(out, PICTURE_WIDTH, SIZE, item->w);
    return write_property(out, PICTURE_HEIGHT, SIZE, item->h);
}

/* Counts the letters of a line, up to the most that a dialog may have. */
static uint32_t text_length(const volatile char *line)
{
    uint32_t n = 0u;
    while (n < LIVE_TEXT_LETTERS && line[n])
        ++n;
    return n;
}

/* A zero at the end and then zeros up to the next whole word */
#define PADDED(n) (((n) + 4u) & ~3u)
/* Adds one line of text: its color, its letters, and where it stands in its room. */
static uint32_t *write_line(uint32_t *out, uint32_t number, const struct live_dialog_item *item)
{
    const uint32_t n = text_length(item->text);
    out = write_head(out, KIND_TEXT, WORD_PROPERTIES, number, item);
    out = write_property(out, TEXT_COLOUR, COLOUR, item->colour & LIVE_TEXT_GREY ? GREY : WHITE);
    *out++ = TEXT_LETTERS << 8 | LETTERS << 16 | PADDED(n) << 24;
    for (uint32_t i = 0u; i <= n; i += 4u) {
        uint32_t four = 0u;
        for (uint32_t k = 0u; k < 4u && i + k < n; ++k)
            four |= (uint32_t)(uint8_t)item->text[i + k] << (8u * k);
        *out++ = four;
    }
    return write_property(out, TEXT_PLACE, NUMBER, item->colour & 3u);
}

/* Adds words with a black edge: a line of text, or a short word of up to seven letters in the middle. */
static uint32_t *write_text(uint32_t *out, uint32_t number, const struct live_dialog_item *item)
{
    if (item->kind == LIVE_ITEM_TEXT)
        out = write_line(out, number, item);
    else
    {
        uint32_t letters[2] = {0u, 0u}, end = 0u;
        for (uint32_t i = 0u; i < 7u && !end; ++i) {
            letters[i / 4u] |= (uint32_t)(uint8_t)item->word[i] << (8u * (i % 4u));
            end = !item->word[i];
        }
        out = write_head(out, KIND_TEXT, WORD_PROPERTIES, number, item);
        out = write_property(out, TEXT_COLOUR, COLOUR, WHITE);
        *out++ = TEXT_LETTERS << 8 | LETTERS << 16 | sizeof letters << 24;
        *out++ = letters[0];
        *out++ = letters[1];
        out = write_property(out, TEXT_PLACE, NUMBER, IN_THE_MIDDLE);
    }
    out = write_property(out, TEXT_EDGE, SMALL, 3u);
    out = write_property(out, TEXT_EDGE_COLOUR, COLOUR, BLACK);
    out = write_property(out, TEXT_IN_POINTS, FLAG, 1u);
    return write_property(out, TEXT_POINTS, SMALL, item->points);
}

/* How many properties does an item of this kind have? The dialog's head needs their sum before the items are written. */
static uint32_t property_count(uint32_t kind)
{
    switch (kind) {
    case LIVE_ITEM_WORD: return WORD_PROPERTIES;
    case LIVE_ITEM_TEXT: return WORD_PROPERTIES;
    case LIVE_ITEM_BUTTON: return BUTTON_PROPERTIES;
    case LIVE_ITEM_PICTURE: return PICTURE_PROPERTIES;
    default: return FIELD_PROPERTIES;
    }
}
/* 16 bytes in front, 8 for each property, and the letters are 4 longer */
#define BYTES_OF(properties, word) (16u + 8u * (properties) + ((word) ? 4u : 0u))
_Static_assert(BYTES_OF(FIELD_PROPERTIES, 0) == LIVE_FIELD_BYTES && BYTES_OF(WORD_PROPERTIES, 1) == LIVE_WORD_BYTES, "cine_dialog.h");
_Static_assert(BYTES_OF(BUTTON_PROPERTIES, 0) == LIVE_BUTTON_BYTES && BYTES_OF(PICTURE_PROPERTIES, 0) == LIVE_PICTURE_BYTES, "cine_dialog.h");

/* Adds one item, as its kind needs it. number: its number in the dialog. */
static uint32_t *write_item(uint32_t *out, uint32_t number, const struct live_dialog_item *item)
{
    switch (item->kind) {
    case LIVE_ITEM_WORD: return write_text(out, number, item);
    case LIVE_ITEM_TEXT: return write_text(out, number, item);
    case LIVE_ITEM_BUTTON: return write_button(out, number, item);
    case LIVE_ITEM_PICTURE: return write_picture(out, number, item);
    case LIVE_ITEM_GROUND: return write_rectangle(out, number, item, BLACK, BLACK);
    default: return write_rectangle(out, number, item, COLOURS | item->colour, WHITE);
    }
}

/* Where is the description of Canon's histogram dialog, whose head we copy? canon: Canon's table of dialogs. */
static uint32_t model_address(uint32_t canon)
{
    return canon + word(canon + 4u * LIVE_DIALOG_MODEL);
}

/* Does Canon's histogram dialog have the head and the window that we know? Asked before each dialog of ours is written, because we copy its head.
 * canon: Canon's table of dialogs. 1: yes. 0: it is something else, then nothing may be copied. */
uint32_t cine_live_dialog_model_is_known(uint32_t canon)
{
    const uint32_t model = model_address(canon);
    if ((model & 3u) || model - ROM_START > ROM_BYTES - LIVE_DIALOG_HEAD_BYTES) /* also for an address in front of the ROM */
        return 0u;
    return word(model) == 1u && (word(model + 4u) & 0xFFFFu) == 1u && !(word(model + 8u) >> 16) && word(model + 28u) == 52u &&
           word(model + 32u) == pair(0u, CANON_STEPS_WIDE) && (word(model + 36u) & 0xFFFFu) == CANON_STEPS_HIGH;
}

/* Writes the description of a dialog, with which Canon makes it.
 * canon: Canon's table of dialogs. item, count: what stands in the dialog. out, room: where it goes, and how many bytes there are.
 * Returns its size in bytes. 0: there is no room, or Canon's model is another one, and "out" has nothing to use. */
uint32_t cine_live_dialog_write(uint32_t canon, const struct live_dialog_item *item, uint32_t count, uint32_t *out, uint32_t room)
{
    const uint32_t model = model_address(canon);
    uint32_t bytes = LIVE_DIALOG_HEAD_BYTES, properties = 0u;
    for (uint32_t i = 0u; i < count; ++i) {
        const uint32_t of_this = property_count(item[i].kind);
        if (item[i].kind == LIVE_ITEM_TEXT)
            bytes += LIVE_WORD_BYTES - 8u + PADDED(text_length(item[i].text));
        else
            bytes += BYTES_OF(of_this, item[i].kind == LIVE_ITEM_WORD);
        properties += of_this;
    }
    if (bytes > room || !cine_live_dialog_model_is_known(canon))
        return 0u;
    for (uint32_t i = 0u; i < HEAD_WORDS; ++i)
        out[i] = word(model + 4u * i);
    out[1] = pair(1u, count);
    out[2] = properties;
    uint32_t *next = out + HEAD_WORDS;
    for (uint32_t i = 0u; i < count; ++i)
        next = write_item(next, FIRST_ITEM + i, &item[i]);
    return bytes;
}
