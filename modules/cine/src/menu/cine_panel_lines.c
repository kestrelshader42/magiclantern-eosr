/* Only calculation: no hardware, nothing of Canon's is read or called.
 * The rows of the menu as lines over the live picture (cine_panel.h). The finger counts from the corner of the panel. */
#include "cine_quick.h"
#include "cine_panel.h"

#define WIDTH CINE_PANEL_WIDTH
#define PITCH CINE_PANEL_PITCH
#define BACK 58u
#define BUTTON 44u
#define CLOSE_LEFT (WIDTH - BUTTON)
#define DOWN_LEFT (CLOSE_LEFT - BUTTON)
#define UP_LEFT (DOWN_LEFT - BUTTON)
#define GAP 2u
#define EDGE 8u
#define LETTERS 20u
#define POINTS 14u
#define MIDDLE ((PITCH - GAP - LETTERS) / 2u)
#define CLOSE_SIZE 30u
#define MARK 10u
#define YELLOW 0xFu /* number in Canon's table of colours */
#define ROOM (WIDTH - GAP - 2u * EDGE) /* for the words of a line */

/* ---- which lines ---- */

/* Reset Position has no line until a diagram has moved, and the color of the Canon-style menu none without that menu */
static uint32_t row_is_hidden(const struct cine_row *row)
{
    return (row->setting == CINE_RESETS && !cine_positions_are_moved()) || (!CINE_HAS_MENU && row->setting == CINE_SET_MENU_COLOUR);
}

/* The n-th row of a page, and in "count" how many it has when there is no such row */
static const struct cine_row *find_row(uint32_t page, uint32_t n, uint32_t *count)
{
    static const struct cine_row extended = {CINE_OPENS + CINE_PAGE_EXTENDED, "Extended Settings", 0}; /* the second tab of the menu */
    uint32_t i = 0u, k = 0u;
    for (; page < CINE_ROW_PAGES && i < cine_pages[page].count; ++i) {
        const struct cine_row *const row = &cine_pages[page].rows[i];
        if (!row_is_hidden(row) && k++ == n)
            return row;
    }
    if (page == CINE_PAGE_FIRST && k++ == n)
        return &extended;
    *count = k;
    return 0;
}

/* The n-th row of a page as the panel shows it, without hidden rows. 0: there are fewer. */
const struct cine_row *cine_video_panel_row(uint32_t page, uint32_t n)
{
    uint32_t count;
    return find_row(page, n, &count);
}

/* Which setting does this row change in the panel? CINE_NOTHING: none, the row opens a page or does something. */
uint32_t cine_video_panel_setting(const struct cine_row *row)
{
    if (row->setting < CINE_OPENS)
        return row->setting;
    return CINE_KIND(row->setting) == CINE_LONG ? row->setting - CINE_LONG : CINE_NOTHING;
}

/* How many lines does this view have now: the values that can be chosen, or the rows of the page? They can become fewer while the panel is open. */
uint32_t cine_video_panel_count(union cine_panel_view v)
{
    uint32_t count = 0u;
    if (!v.list) {
        (void)find_row(v.page, CINE_NOTHING, &count);
        return count;
    }
    const struct cine_row *const row = cine_video_panel_row(v.page, v.list - 1u);
    return row ? cine_setting_allowed_count(cine_video_panel_setting(row)) : 0u; /* of a row without a list: 0 */
}

/* Why does this row do nothing in the panel now? Rows that need a page of Canon's menu say that it is set before the clip. 0: it works. */
const char *cine_video_panel_reason(const struct cine_row *row)
{
    const uint32_t setting = row->setting;
    if (setting >= CINE_OPENS + CINE_ROW_PAGES && setting != CINE_NUMBER && setting != CINE_RESETS && CINE_KIND(setting) != CINE_LONG)
        return "Set this in the menu, before the clip.";
    return cine_row_why_disabled(setting);
}

/* ---- where they stand ---- */

/* How many of the lines fit on the panel at once? */
static uint32_t lines_shown(uint32_t count)
{
    return count < CINE_PANEL_LINES ? count : CINE_PANEL_LINES;
}

/* How high is the panel with its head, in steps? */
uint32_t cine_video_panel_height(union cine_panel_view v)
{
    return (1u + lines_shown(cine_video_panel_count(v))) * PITCH;
}

/* Is there a button Back? Not on the first page, unless a list is open there. */
static uint32_t has_back(union cine_panel_view v)
{
    return v.list || v.page != CINE_PAGE_FIRST;
}

/* What is under a finger? x, y: from the upper left corner of the panel, in steps. The arrows are only there when not all lines fit.
 * Returns CINE_PANEL_NOTHING, CINE_PANEL_BACK and so on, or CINE_PANEL_LINE + the number of the line that is shown. */
uint32_t cine_video_panel_hit_test(union cine_panel_view v, uint32_t x, uint32_t y)
{
    if (x >= WIDTH || y >= cine_video_panel_height(v))
        return CINE_PANEL_NOTHING;
    if (y >= PITCH)
        return CINE_PANEL_LINE + y / PITCH - 1u;
    if (x >= CLOSE_LEFT)
        return CINE_PANEL_CLOSE;
    if (x >= UP_LEFT && cine_video_panel_count(v) > CINE_PANEL_LINES)
        return x < DOWN_LEFT ? CINE_PANEL_UP : CINE_PANEL_DOWN;
    return x < BACK && has_back(v) ? CINE_PANEL_BACK : CINE_PANEL_NOTHING;
}

/* ---- their words ---- */

/* Adds one item to the picture of the panel. Returns the place for the next one, as all add_ functions do. */
static struct live_dialog_item *add_item(struct live_dialog_item *at, uint32_t kind, uint32_t colour, uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    at->kind = (uint16_t)kind;
    at->colour = (uint16_t)colour;
    at->x = (int16_t)x;
    at->y = (int16_t)y;
    at->w = (uint16_t)w;
    at->h = (uint16_t)h;
    return at + 1;
}

/* Adds a line of words. colour: LIVE_TEXT_..., where they stand and whether they are gray. */
static struct live_dialog_item *add_text(struct live_dialog_item *at, const char *text, uint32_t colour, uint32_t x, uint32_t y, uint32_t w)
{
    at->points = POINTS;
    at->text = text;
    return add_item(at, LIVE_ITEM_TEXT, colour, x, y, w, LETTERS);
}

/* Adds the ground of a button or a line. look: enum live_button. */
static struct live_dialog_item *add_button(struct live_dialog_item *at, uint32_t look, uint32_t x, uint32_t y, uint32_t w)
{
    return add_item(at, LIVE_ITEM_BUTTON, look, x, y, w - GAP, PITCH - GAP);
}

/* Adds a button with its words in the middle. */
static struct live_dialog_item *add_label(struct live_dialog_item *at, const char *text, uint32_t look, uint32_t x, uint32_t y, uint32_t w)
{
    return add_text(add_button(at, look, x, y, w), text, LIVE_TEXT_MIDDLE, x, y + MIDDLE, w - GAP);
}

/* Adds the head of the panel: Back, the title, the two arrows and the X. more: 1, not all lines fit, so there are arrows. usual: the look of a button without the
 * focus. */
static struct live_dialog_item *add_head(struct live_dialog_item *at, union cine_panel_view v, const char *title, uint32_t usual, uint32_t more, uint32_t x,
    uint32_t y)
{
    const uint32_t from = has_back(v) ? BACK : 0u, look = v.focus == CINE_PANEL_HEAD ? LIVE_BUTTON_CHOSEN : usual;
    if (from)
        at = add_label(at, "Back", look, x, y, BACK);
    at = add_label(at, title, usual, x + from, y, (more ? UP_LEFT : CLOSE_LEFT) - from);
    if (more) {
        at = add_label(at, "Up", usual, x + UP_LEFT, y, BUTTON);
        at = add_label(at, "Dn", usual, x + DOWN_LEFT, y, BUTTON);
    }
    at = add_button(at, from ? usual : look, x + CLOSE_LEFT, y, BUTTON);
    return add_item(at, LIVE_ITEM_PICTURE, CANON_PICTURE_CLOSE, x + CLOSE_LEFT + (BUTTON - GAP - CLOSE_SIZE) / 2u,
                          y + (PITCH - GAP - CLOSE_SIZE) / 2u, CLOSE_SIZE, CLOSE_SIZE);
}

/* A sentence of up to CINE_PANEL_REASON_MOST letters breaks at the last space that fits: each longer one has a space there. The second line stays in the
 * original text */
static struct live_dialog_item *add_reason(struct live_dialog_item *at, const char *why, char *upper, uint32_t x, uint32_t y)
{
    uint32_t cut = 0u, n = 0u;
    for (; n <= CINE_PANEL_REASON_LETTERS && why[n]; ++n) {
        if (why[n] == ' ')
            cut = n;
        if (n < CINE_PANEL_REASON_LETTERS)
            upper[n] = why[n];
    }
    if (n <= CINE_PANEL_REASON_LETTERS)
        return add_text(at, why, LIVE_TEXT_LEFT, x, y + MIDDLE, ROOM);
    upper[cut] = 0;
    at = add_text(at, upper, LIVE_TEXT_LEFT, x, y, ROOM);
    return add_text(at, why + cut + 1u, LIVE_TEXT_LEFT, x, y + PITCH - LETTERS, ROOM);
}

/* Which value stands at the right of this row? line: the number of Select Line. grey: the row has no effect now. number: room for a number in
 * letters.
 * 0: the row has no value. */
static const char *value_text(const struct cine_row *row, uint32_t line, uint32_t grey, char *number)
{
    uint32_t setting = cine_video_panel_setting(row);
    if (setting == CINE_NOTHING)
        setting = cine_row_value_setting(row->setting); /* a row that opens a page and shows a value of it, as in the menu */
    if (setting != CINE_NOTHING)
        return row->values[cine_setting_read(setting)];
    if (row->setting != CINE_NUMBER)
        return 0;
    if (grey)
        return "---";
    (void)cine_video_number_text(line, number);
    return number;
}

/* A line of the list with the values of one row */
static struct live_dialog_item *list_line(struct live_dialog_item *at, const char *value, uint32_t used, uint32_t left, uint32_t y)
{
    if (used)
        at = add_item(at, LIVE_ITEM_FIELD, YELLOW, left, y + (PITCH - GAP - MARK) / 2u, MARK, MARK);
    return add_text(at, value, LIVE_TEXT_LEFT, left + 3u * EDGE, y + MIDDLE, ROOM - 3u * EDGE);
}

/* A line of a page: a row with its value, or the reason why it is grey */
static struct live_dialog_item *row_line(struct live_dialog_item *at, const struct cine_row *row, uint32_t noted, uint32_t line, struct cine_panel_words *words,
    uint32_t left, uint32_t y)
{
    const char *const why = cine_video_panel_reason(row);
    if (why && noted)
        return add_reason(at, why, words->upper, left, y);
    const uint32_t grey = why ? LIVE_TEXT_GREY : 0u;
    const char *const value = value_text(row, line, grey, words->number);
    at = add_text(at, row->name, LIVE_TEXT_LEFT | grey, left, y + MIDDLE, ROOM);
    return value ? add_text(at, value, LIVE_TEXT_RIGHT | grey, left, y + MIDDLE, ROOM) : at;
}

/* Makes all items of the panel for the dialog: the head with its buttons, and up to CINE_PANEL_LINES lines. Canon's GUI task.
 * v: what the panel shows. finder: 1 for the viewfinder, where the ground is always solid. line: the number of Select Line. words: room for words
 * that have no other place. out: gets the items.
 * Returns how many there are. 0: the view does not fit the page any more, and nothing is drawn. */
uint32_t cine_video_panel_items_make(union cine_panel_view v, uint32_t finder, uint32_t line, struct cine_panel_words *words, struct live_dialog_item *out)
{
    const struct cine_row *const list = v.list ? cine_video_panel_row(v.page, v.list - 1u) : 0;
    const uint32_t count = cine_video_panel_count(v), lines = lines_shown(count);
    if (!count || v.first > count - lines)
        return 0u;
    const uint32_t x = finder ? v.right ? CINE_PANEL_FINDER_RIGHT : CINE_PANEL_FINDER_LEFT : v.right ? CINE_PANEL_RIGHT : CINE_PANEL_LEFT;
    const uint32_t usual = v.solid || finder ? LIVE_BUTTON_SOLID : LIVE_BUTTON_USUAL, used = list ? cine_setting_read(cine_video_panel_setting(list)) : 0u;
    uint32_t y = finder ? CINE_PANEL_FINDER_TOP : CINE_PANEL_TOP;
    struct live_dialog_item *at = out;
    if (usual == LIVE_BUTTON_SOLID)
        at = add_item(at, LIVE_ITEM_GROUND, 0u, x, y, WIDTH, (1u + lines) * PITCH);
    at = add_head(at, v, list ? list->name : v.page == CINE_PAGE_FIRST ? "Assistance Functions" : cine_pages[v.page].title, usual, count > CINE_PANEL_LINES,
        x, y);
    for (uint32_t n = v.first; n < v.first + lines; ++n) {
        const uint32_t left = x + EDGE;
        y += PITCH;
        at = add_button(at, n == v.focus ? LIVE_BUTTON_CHOSEN : usual, x, y, WIDTH);
        const struct cine_row *const row = list ? 0 : cine_video_panel_row(v.page, n);
        if (list)
            at = list_line(at, list->values[n], n == used, left, y);
        else if (row) /* Reset Position may just have gone */
            at = row_line(at, row, v.note == n + 1u, line, words, left, y);
    }
    return (uint32_t)(at - out);
}
