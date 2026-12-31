/* No hardware: works with Canon's functions and memory.
 * Magic Lantern's Canon-style menu: the entry, opening them, and what Canon calls while they are open (cine_menu.h).
 *
 * All of it but cine_video_page_tick() runs on Canon's task for its GUI, one call after the other. Canon can take a page away at any time, for
 * example when the shutter button is pressed. So each function that Canon calls asks first whether its page still has a dialog. */
#include "cine_dialog.h"
#include "cine_menu_number.h"
#include "cine_menu.h"
#include "cine_menu_settings.h"

struct cine_menu_state cine_menu_state;
_Static_assert(LIVE_MENU_PAGES == CINE_PAGES, "a place in the table for each page");
/* The descriptions, one behind the other. Two pages have tabs. There is room for all; cine_video_page_form_make() looks all the same. */
#define FORMS_WORDS ((CINE_ROW_PAGES * CINE_FORM_HEAD_BYTES + NUMBER_FORM_BYTES + CINE_LIST_ROWS * CINE_FORM_LIST_BYTES + \
                      (CINE_PLAIN_ROWS + 2u * CINE_TABS) * CINE_FORM_PLAIN_BYTES) / 4u)
static uint32_t *forms;     /* 11 KB, taken once and kept: Canon can read them at any time */

/* The other task sees what was written before this point first */
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)
/* Ticks of the worker, 20 ms each */
#define SECOND 50u
#define TITLE "Assistance Functions"
#define ENTRY_NUMBER 0x7FFFFFFFu /* Canon leaves out the first bit too */
#define CINE_NOT_STARTED 0x19u /* and one that has opened none */
#define PAGE_IS_OPEN 0u          /* what an entry answers when it has opened a page */
/* Canon's groups of colours for title, rows and the field "MENU", in the order of the row "Menu Color": a menu function of the group, which stands in
 * CANON_MENU_COLOURS, and the number of its dark colour, on which the open tab stands. A Cinema EOS is orange; here that is the group of the Custom Functions. */
static const struct { uint32_t function, dark; } menu_colours[] = {
    {0xAEu, 0x400000A9u}, /* orange: Clear all Custom Func. */
    {0x01u, 0x40000061u}, /* red: what Canon has when no function was started */
    {0x23u, 0x400000F9u}, /* magenta: AF method */
    {0x4Cu, 0x40000079u}, /* blue: Protect images */
    {0x56u, 0x400001D2u}, /* purple: Image transfer */
    {0x71u, 0x40000091u}, /* yellow: Battery info. */
    {0x86u, 0x400000C1u}, /* green: Menu display */
};
_Static_assert(sizeof menu_colours / sizeof *menu_colours == CINE_MENU_COLOURS, "one for each value of the setting");
#define COLOURS_OURS menu_colours[cine_menu_state.shade].function
/* Canon's events and the answers to them */
#define EVENT_ON_TOP 0x800u /* the page is the uppermost one again */
#define NOT_OURS 100u       /* the page goes on with its own work */
#define USED 101u           /* it was for us */
#define GOES_ON 102u        /* the page does nothing, the event goes on */
#define TAKEN 1u            /* why a list closes: a value was taken */
#define LIST_ANSWER 1u      /* after another answer the screen would stand still */
#define KIND_ROW 6u         /* touch: this field is a row */
/* The text of an item that is only a text, as the title of a page and the sentence on Canon's screen with a reason. The long numbers below belong
 * to rows only. */
#define PLAIN_TEXT 0x0000000Bu
#define TITLE_ITEM 3u
#define REASON_ITEM 4u
#define REASON_ONE 1u /* the state "cannot be used". The two reasons that go with it: CANON_REASON_OTHER */
/* Properties of a row with a list */
#define ROW_NAME 0x010C0D00u
#define ROW_VALUE_TEXT 0x011C7D00u /* + the number of the value */
#define ROW_ROOM 0x001D3100u       /* for how many values */
#define ROW_VALUES 0x001E2100u     /* how many there are */
#define ROW_VALUE 0x001F2200u      /* the one in use */
#define ROW_LIST_PLACE 0x050C2300u
#define ROW_PAGE_LINES 0x000C2700u
#define ROW_NO_SCROLL 0x0B0C6500u
#define ROW_SIZE_GREY 0x0C0C6700u /* one step smaller letters, so that names and values fit */
#define ROW_SIZE_USUAL 0x0C0C6B00u
#define ROW_SIZE_FOCUS 0x0C0C6F00u
#define ROW_SIZE_VALUE 0x0C1C8800u /* + the number of the value */
/* and of one without */
#define PLAIN_ROW_NAME 0x010C0B00u
#define PLAIN_ROW_VALUE 0x010C4300u
#define PLAIN_ROW_SIZE 0x0C0C3200u /* grey, usual, in focus, value: 0x400 from one to the next */
#define PLAIN_ROW_LEFT 0x000C0D00u /* free space left and right of the name */
#define PLAIN_ROW_RIGHT 0x000C1300u
#define PLAIN_ROW_FOCUS 0x030C0200u /* 0: the focus never comes here */
#define PLAIN_ROW_GROUND 0x090C1D00u /* the colour behind the name, and that of its letters */
#define PLAIN_ROW_LETTERS 0x090C1F00u
/* Canon's numbers of the colours of a tab. Open: white on the dark colour of the group. Closed: grey on black */
#define WHITE 0x40000118u
#define GREY 0x40000119u
#define BLACK 0x4000019Au
#define KIND_BUTTON 0u /* touch: this field is a button */
#define TAPPED 1u      /* the answer of its function: a finger came down on it and went up again */
#define ROM_START 0xE0000000u

/* When one of our pages goes, Canon's menu behind it is the uppermost one for a moment and writes its own group, the red one: also between our two tabs. A
 * new page would then be red, and so would the row in focus, which takes its colour at each step. So our group is written again before each page is made and
 * before Canon does anything with a key or a finger. What Canon has written is what it gets back at the end. */
void cine_video_page_colors_reapply(void)
{
    const uint32_t now = cine_menu_api.read(CANON_MENU_COLOURS);
    if (!cine_menu_state.colour_ours || now == COLOURS_OURS)
        return;
    cine_menu_state.colour = now;
    cine_menu_api.write(CANON_MENU_COLOURS, COLOURS_OURS);
}

/* 1: this dialog was made from the description of this page */
static uint32_t page_has_dialog(uint32_t n, uint32_t dialog)
{
    return cine_menu_api.read(dialog + LIVE_DIALOG_NUMBER) == cine_live_table_number(LIVE_MENU_PAGE + n);
}

/* The dialog of this page of ours, or 0: the page is gone. Canon can give the number of a page that went without a word to a page of its own. So a
 * dialog that had our number when it was made must still have it. */
uint32_t cine_video_page_dialog(uint32_t n)
{
    const uint32_t dialog = cine_menu_state.page[n] ? cine_menu_api.dialog(cine_menu_state.page[n]) : 0u;
    return dialog && (!cine_menu_state.sure[n] || page_has_dialog(n, dialog)) ? dialog : 0u;
}

/* Does Canon open a list of values for this row? 0: the row opens a page, or does something. */
static uint32_t has_list(const struct cine_row *row)
{
    return row->setting < CINE_OPENS;
}

/* What this row means now: the pages of a user marker are the same for all three */
static uint32_t row_setting(const struct cine_row *row)
{
    return cine_row_setting_for_marker(row->setting, cine_menu_state.user);
}

/* Gives an item of a page a number: a value, a color or a size. property: which one, as Canon numbers them. */
void cine_video_page_number_set(uint32_t dialog, uint32_t item, uint32_t property, uint32_t value)
{
    cine_menu_api.set(dialog, property, &value, sizeof value, item);
}

/* Makes a text of an item one step smaller, so that names and values fit into Canon's row. property: which text. */
static void set_smaller_letters(uint32_t dialog, uint32_t item, uint32_t property)
{
    const int8_t smaller = -1;
    cine_menu_api.set(dialog, property, &smaller, sizeof smaller, item);
}

/* Gives an item of a page its words. property: which text of the item. */
void cine_video_page_text_set(uint32_t dialog, uint32_t item, uint32_t property, const char *text)
{
    uint32_t bytes = 1u; /* and the zero at its end */
    while (text[bytes - 1u])
        ++bytes;
    cine_menu_api.set(dialog, property, text, bytes, item);
}

/* ---- the rows ---- */

/* The open list begins at its row, but ends with the last row of the page at the latest: below them is Canon's field "MENU". A list that is
 * longer than the page begins with the first row. */
static uint32_t list_top(uint32_t page, uint32_t n, uint32_t values)
{
    const uint32_t count = cine_pages[page].count, last = values < count ? count - values : 0u;
    return CINE_ROWS_TOP + (n < last ? n : last) * cine_video_row_height(page);
}

/* Fills a row that has a list: its name, all its values, and where the open list stands. n: which row of the page. */
static void fill_list_row(uint32_t dialog, uint32_t page, uint32_t n)
{
    const struct cine_row *row = &cine_pages[page].rows[n];
    const uint32_t item = CINE_FIRST_ITEM + n, values = cine_setting_choices_count(row_setting(row)), count = cine_pages[page].count;
    const uint32_t place[2] = {cine_video_page_columns(page).list, list_top(page, n, values)};
    cine_video_page_text_set(dialog, item, ROW_NAME, row->name);
    cine_video_page_number_set(dialog, item, ROW_ROOM, values); /* before the texts: Canon keeps no text behind this number */
    cine_video_page_number_set(dialog, item, ROW_VALUES, values);
    for (uint32_t i = 0u; i < values; ++i) {
        cine_video_page_text_set(dialog, item, ROW_VALUE_TEXT + i, row->values[i]);
        set_smaller_letters(dialog, item, ROW_SIZE_VALUE + i);
    }
    cine_menu_api.set(dialog, ROW_LIST_PLACE, place, sizeof place, item);
    cine_video_page_number_set(dialog, item, ROW_PAGE_LINES, values > count ? values : count); /* what the open list has to clear away behind itself */
    set_smaller_letters(dialog, item, ROW_SIZE_GREY);
    set_smaller_letters(dialog, item, ROW_SIZE_USUAL);
    set_smaller_letters(dialog, item, ROW_SIZE_FOCUS);
    const uint8_t yes = 1u;
    cine_menu_api.set(dialog, ROW_NO_SCROLL, &yes, sizeof yes, item);
}

/* It has no list. Some have a value: write_values() */
static void fill_plain_row(uint32_t dialog, uint32_t page, uint32_t n)
{
    const uint32_t item = CINE_FIRST_ITEM + n;
    cine_video_page_text_set(dialog, item, PLAIN_ROW_NAME, cine_pages[page].rows[n].name);
    cine_video_page_text_set(dialog, item, PLAIN_ROW_VALUE, "");
    for (uint32_t i = 0u; i < 4u; ++i)
        set_smaller_letters(dialog, item, PLAIN_ROW_SIZE + 0x400u * i);
}

/* Name, values and form of all rows, before the page is shown: else the words of Canon's own page would be seen for a moment */
static void fill_rows(uint32_t dialog, uint32_t page)
{
    for (uint32_t n = 0u; n < cine_pages[page].count; ++n)
        (has_list(&cine_pages[page].rows[n]) ? fill_list_row : fill_plain_row)(dialog, page, n);
}

/* A row with a number, or with one of many values. While it has no effect it says nothing, so there are dashes, and the row is grey */
static void write_or_disable(uint32_t dialog, uint32_t item, uint32_t setting, const char *words)
{
    const uint32_t grey = cine_row_why_disabled(setting) != 0;
    cine_video_page_text_set(dialog, item, PLAIN_ROW_VALUE, grey ? "---" : words);
    cine_menu_api.grey(dialog, item, 0u, grey);
}

/* Writes the value at the right of a row without a list: a number that is typed, or the value of the setting behind it. */
static void write_plain_value(uint32_t dialog, uint32_t item, const struct cine_row *row)
{
    const uint32_t setting = row_setting(row);
    char words[CINE_NUMBER_BYTES];
    if (setting == CINE_NUMBER) {
        (void)cine_video_number_text(cine_line_read(), words);
        write_or_disable(dialog, item, setting, words);
    }
    if (CINE_KIND(setting) == CINE_TYPED) {
        (void)cine_video_number_words(cine_marker_read(setting - CINE_TYPED), cine_marker_range(setting - CINE_TYPED).point, words);
        write_or_disable(dialog, item, setting, words);
    }
    const uint32_t shown = cine_row_value_setting(setting);
    if (shown != CINE_NOTHING)
        write_or_disable(dialog, item, setting, row->values[cine_setting_read(shown)]);
}

/* The page with the values of a long list: six of them, the one in use with a word beside it */
static void write_choices(uint32_t dialog)
{
    const uint32_t now = cine_setting_read(cine_row_value_setting(row_setting(cine_menu_state.choices)));
    for (uint32_t i = 0u; i < CINE_CHOICES; ++i) {
        cine_video_page_text_set(dialog, CINE_FIRST_ITEM + i, PLAIN_ROW_NAME, cine_menu_state.choices->values[cine_menu_state.first_choice + i]);
        cine_video_page_text_set(dialog, CINE_FIRST_ITEM + i, PLAIN_ROW_VALUE, cine_menu_state.first_choice + i == now ? "Selected" : "");
    }
}

/* The six values that begin with this one. The last six are full too: some of them are those of the page before */
static void choose_first_value(uint32_t first)
{
    const uint32_t values = cine_setting_choices_count(cine_row_value_setting(row_setting(cine_menu_state.choices)));
    cine_menu_state.first_choice = first >= values ? 0u : first + CINE_CHOICES <= values ? first : values - CINE_CHOICES;
}

/* The value in use of each list, how many can be chosen, and whether the row has an effect now. Never while a list is open: that would change the
 * open list. A grey row counts no values, so the value goes in before. */
static void write_values(uint32_t dialog, uint32_t page)
{
    for (uint32_t n = 0u; n < cine_pages[page].count; ++n) {
        const struct cine_row *row = &cine_pages[page].rows[n];
        const uint32_t setting = row_setting(row);
        if (!has_list(row)) {
            write_plain_value(dialog, CINE_FIRST_ITEM + n, row);
            continue;
        }
        cine_menu_api.grey(dialog, CINE_FIRST_ITEM + n, cine_setting_allowed_count(setting), 0u);
        cine_menu_api.value(dialog, CINE_FIRST_ITEM + n, cine_setting_read(setting));
        if (cine_row_why_disabled(setting))
            cine_menu_api.grey(dialog, CINE_FIRST_ITEM + n, 0u, 1u);
    }
}

/* The row behind an item of Canon's dialog, or 0 */
static const struct cine_row *row_at(uint32_t page, uint32_t item)
{
    return item - CINE_FIRST_ITEM < cine_pages[page].count ? &cine_pages[page].rows[item - CINE_FIRST_ITEM] : 0;
}

/* Canon says of a list only that it closes. Its row is the one with the focus, and the row has the new value already. */
static void accept_value(uint32_t dialog, uint32_t page)
{
    uint16_t item = 0u, bytes = 0u;
    const void *value = 0;
    cine_menu_api.focus(dialog, &item);
    const struct cine_row *row = row_at(page, item);
    if (!row || !has_list(row))
        return;
    cine_menu_api.get(dialog, ROW_VALUE, &value, &bytes, item);
    if (value && bytes == sizeof(uint32_t))
        cine_setting_choose(row_setting(row), *(const uint32_t *)value);
}

/* ---- why a row is grey ----
 * Canon has a screen for it: a title, a sentence, and OK. It closes it by itself. */

/* Writes our words into the title of a page or a screen of Canon's. page: Canon's number of it. */
void cine_video_page_title_draw(uint32_t page, const char *words)
{
    const uint32_t title = cine_menu_api.title_dialog(page);
    if (!title)
        return;
    cine_video_page_text_set(title, TITLE_ITEM, PLAIN_TEXT, words);
    cine_menu_api.draw(title);
}

/* Tells the user why a gray row has no effect now, on Canon's own screen for that. It opens with Canon's title and sentences, so our words go over
 * them and the other sentences are hidden.
 * name: the title, the name of the row. why: the sentence. */
static void show_reason(const char *name, const char *why)
{
    static const uint8_t others[] = {2u, 3u, 5u, 6u}; /* Canon's sentences on this screen */
    for (uint32_t i = 0u; i < sizeof cine_menu_state.reason / sizeof *cine_menu_state.reason; ++i)
        cine_menu_state.reason[i] = 0u;
    cine_menu_api.reason_make(cine_menu_state.reason, REASON_ONE, CANON_REASON_OTHER, CANON_REASON_TIMELAPSE);
    cine_menu_api.reason_open(CANON_TEXT_ID_BATTERY_INFO, 0u, cine_menu_state.reason);
    const uint32_t page = cine_menu_api.read(CANON_REASON_PAGE), dialog = page && !(page & 1u) ? cine_menu_api.dialog(page) : 0u;
    if (!dialog)
        return; /* it did not open, and the row stays as it is */
    cine_video_page_title_draw(page, name);
    cine_video_page_text_set(dialog, REASON_ITEM, PLAIN_TEXT, why);
    for (uint32_t i = 0u; i < sizeof others; ++i)
        cine_menu_api.visible(dialog, others[i], 0u);
    cine_menu_api.draw(dialog);
}

/* ---- what Canon calls while a page is open ---- */

static uint32_t open_page(uint32_t n);
static void change_tab(uint32_t from, uint32_t to);

/* 1: Canon's function says that a finger tapped this tab. Without touch in the camera there is none. */
static uint32_t check_tab_tap(uint32_t item, uint32_t action)
{
    const uint32_t function = cine_menu_state.tab_touch[5];
    return (function & 1u) && function >= ROM_START && cine_menu_api.ask(function, item, action, cine_menu_state.tab_touch) == TAPPED;
}

/* 1: another page of ours lies above this one with tabs. One that went without a word does not count, or the tabs would stand still for good */
static uint32_t page_is_covered(uint32_t n)
{
    for (uint32_t other = 0u; other < CINE_PAGES; ++other)
        if (other != n && cine_video_page_dialog(other))
            return 1u;
    return 0u;
}

/* A dial at the top or a finger, on a page with tabs: the main dial and quick control dial 2 do the same, the dial on the rear stays Canon's for the rows.
 * At the last tab a dial does nothing, and the focus stays where it is. While a list is open the keys belong to the list. Under another page nothing is
 * for the tabs: they change by taking their page away, and Canon allows that for the uppermost one only. */
static uint32_t take_tab_event(uint32_t n, uint32_t event, uint32_t a, uint32_t b)
{
    const uint32_t tab = event - CINE_TAB_ITEM, dial = event & ~1u;
    uint32_t to = n;
    if (cine_menu_state.list_open || page_is_covered(n))
        return NOT_OURS;
    if (dial == LIVE_DIAL_MAIN || dial == LIVE_DIAL_TOP)
        to = live_dial_direction(event) == LIVE_DIAL_FORWARD ? CINE_PAGE_EXTENDED : CINE_PAGE_FIRST;
    else if (tab < CINE_TABS)
        to = b && check_tab_tap(event, a) ? (tab ? CINE_PAGE_EXTENDED : CINE_PAGE_FIRST) : n;
    else
        return NOT_OURS;
    if (to != n)
        change_tab(n, to);
    return USED;
}

/* A value of the long list was taken: its page goes, inside one picture, and the one with the row stands there again. Only now: press_row() runs inside a
 * function of Canon's that still needs the page. */
static uint32_t close_choices(uint32_t answer)
{
    if (!cine_menu_state.chosen || !cine_video_page_dialog(CINE_PAGE_CHOICES))
        return answer;
    cine_menu_state.chosen = 0u;
    cine_menu_api.lock();
    cine_menu_api.hold();
    cine_menu_api.remove(cine_menu_state.page[CINE_PAGE_CHOICES]); /* calls cine_video_page_forget() */
    cine_menu_api.unlock();
    cine_menu_api.resume(); /* after it: while the lock is on this one does nothing */
    return USED;
}

/* Something happened on one of our pages: a key, a dial, a finger, or the page is the uppermost one again. Canon calls it through the functions of
 * CALLS_OF.
 * n: which page. event: the item of a row, or Canon's number of the event.
 * Returns what Canon does next: NOT_OURS, USED, GOES_ON, or for a row the answer of Canon's own function. */
static uint32_t take_page_event(uint32_t n, uint32_t event, uint32_t a, uint32_t b)
{
    const uint32_t dialog = cine_video_page_dialog(n);
    if (!dialog)
        return NOT_OURS;
    cine_video_page_colors_reapply();
    if (row_at(n, event)) { /* SET or a finger on a row: Canon opens its list, or calls press_row() */
        const uint32_t answer = cine_menu_api.row_event(cine_menu_state.page[n], event, a, b);
        if (n == CINE_PAGE_CHOICES)
            return close_choices(answer);
        return answer;
    }
    if (event != EVENT_ON_TOP)
        return CINE_HAS_TABS(n) ? take_tab_event(n, event, a, b) : NOT_OURS;
    if (!cine_menu_state.list_open) {
        write_values(dialog, n);
        cine_menu_api.draw(dialog);
    }
    return GOES_ON;
}

/* "Reset Position": both diagrams go back to the side of their row Position. This row says so, and is away when the page opens the next time. */
static void reset_positions(uint32_t dialog, uint32_t item)
{
    cine_positions_reset();
    cine_video_page_text_set(dialog, item, PLAIN_ROW_VALUE, "Done");
    cine_menu_api.draw(dialog);
}

/* On the page with the values of a long list: one was taken, or the next ones are to be seen */
static void press_choice(uint32_t dialog, uint32_t place)
{
    if (place < CINE_CHOICES) {
        cine_setting_choose(cine_row_value_setting(row_setting(cine_menu_state.choices)), cine_menu_state.first_choice + place);
        cine_menu_state.chosen = 1u;
        return;
    }
    const uint32_t values = cine_setting_choices_count(cine_row_value_setting(row_setting(cine_menu_state.choices)));
    choose_first_value(cine_menu_state.first_choice + CINE_CHOICES >= values ? 0u : cine_menu_state.first_choice + CINE_CHOICES);
    write_choices(dialog);
    cine_menu_api.draw(dialog);
}

/* It opens where the value in use stands */
static void open_choices(const struct cine_row *row)
{
    cine_menu_state.choices = row;
    cine_menu_state.chosen = 0u;
    const uint32_t now = cine_setting_read(cine_row_value_setting(row_setting(row)));
    uint32_t first = 0u;
    while (first + CINE_CHOICES <= now)
        first += CINE_CHOICES;
    choose_first_value(first);
    (void)open_page(CINE_PAGE_CHOICES);
}

/* A row that opens something else than a list. When that page cannot be made, this one stays */
static void open_row_page(const struct cine_row *row)
{
    const uint32_t setting = row_setting(row);
    if (setting == CINE_NUMBER) {
        cine_video_number_open(CINE_NUMBER_OF_LINE, row->name);
        return;
    }
    if (CINE_KIND(setting) == CINE_TYPED) {
        cine_video_number_open(setting - CINE_TYPED, row->name);
        return;
    }
    if (CINE_KIND(setting) == CINE_LONG) {
        open_choices(row);
        return;
    }
    if (CINE_KIND(setting) == CINE_USER) {
        cine_menu_state.user = setting - CINE_USER;
        (void)open_page(CINE_PAGE_USER);
        return;
    }
    (void)open_page(setting - CINE_OPENS);
}

/* A row without a list, or a grey one */
static void press_row(uint32_t n, uint32_t item)
{
    const struct cine_row *row = row_at(n, item);
    const uint32_t dialog = cine_video_page_dialog(n);
    if (!row || !dialog)
        return;
    cine_video_page_colors_reapply();
    if (row->setting == CINE_RESETS) {
        reset_positions(dialog, item);
        return;
    }
    if (n == CINE_PAGE_CHOICES) {
        press_choice(dialog, row->setting - CINE_CHOICE);
        return;
    }
    const char *why = cine_row_why_disabled(row_setting(row));
    if (why)
        show_reason(row->name, why);
    else if (!has_list(row))
        open_row_page(row);
}

/* Canon locks the drawing around the next two and draws once after them */
static uint32_t note_list_opening(uint32_t n)
{
    if (cine_video_page_dialog(n)) {
        cine_video_page_colors_reapply();
        cine_menu_state.list_open = n + 1u;
        cine_menu_api.list_opens(cine_menu_state.page[n]); /* hides the field "MENU": all keys are the list's now */
    }
    return LIST_ANSWER;
}

/* The list of this page is not open any more. A late call for a page that is gone says nothing about the list of another one. */
static void forget_list(uint32_t n)
{
    if (cine_menu_state.list_open == n + 1u)
        cine_menu_state.list_open = 0u;
}

/* The list of a row closes: takes the new value, if one was chosen, and shows all values as they are now. Canon calls it through CALLS_OF.
 * reason: TAKEN when the user chose a value, otherwise the old one stays. */
static uint32_t note_list_closing(uint32_t n, uint32_t reason)
{
    const uint32_t dialog = cine_video_page_dialog(n);
    forget_list(n);
    if (dialog) {
        cine_video_page_colors_reapply();
        if (reason == TAKEN)
            accept_value(dialog, n); /* before the values are written, or the old one would go over the new one */
        write_values(dialog, n);
        cine_menu_api.list_closes(cine_menu_state.page[n]); /* for each reason: without it the page stays without its field "MENU" */
    }
    return LIST_ANSWER;
}

/* The colours are Canon's again, but only if ours are still there: Canon can have written its own number since. With "Red" both have the number 1. Then
 * the older one of Canon's comes back, until Canon's menu writes 1 again, as it does each time it is the uppermost one. */
static void restore_canon_colors(void)
{
    if (cine_menu_state.colour_ours && cine_menu_api.read(CANON_MENU_COLOURS) == COLOURS_OURS)
        cine_menu_api.write(CANON_MENU_COLOURS, cine_menu_state.colour);
    cine_menu_state.colour_ours = 0u;
}

/* Whoever closes a page, Canon calls this first. The colours belong to all pages, so they go with the lowest one, unless the other tab follows. */
void cine_video_page_forget(uint32_t n)
{
    cine_menu_state.page[n] = 0u;
    forget_list(n);
    if (CINE_HAS_TABS(n) && !cine_menu_state.changing)
        restore_canon_colors();
}

/* Canon's calls do not say which page they mean, so each page has functions of its own that pass them on */
#define CALLS_OF(n)                                                                                                                              \
    static uint32_t event_##n(uint32_t event, uint32_t a, uint32_t b) { return take_page_event(n, event, a, b); }                                \
    static void end_##n(void) { cine_video_page_forget(n); }                                                                                              \
    static void press_##n(uint32_t item, uint32_t b) { (void)b; press_row(n, item); }                                                      \
    static uint32_t opens_##n(void) { return note_list_opening(n); }                                                                               \
    static uint32_t closes_##n(uint32_t reason) { return note_list_closing(n, reason); }
CALLS_OF(0)
CALLS_OF(1)
CALLS_OF(2)
CALLS_OF(3)
CALLS_OF(4)
CALLS_OF(5)
CALLS_OF(6)
CALLS_OF(7)
CALLS_OF(8)
CALLS_OF(9)
CALLS_OF(10)
CALLS_OF(11)
CALLS_OF(12)
CALLS_OF(13)
CALLS_OF(14)
#define ENTRY_OF(n) {event_##n, end_##n, press_##n, opens_##n, closes_##n}
static const struct {
    cine_menu_event event;
    void (*end)(void);
    cine_menu_press press;
    uint32_t (*opens)(void);
    uint32_t (*closes)(uint32_t reason);
} calls[] = {
    ENTRY_OF(0), ENTRY_OF(1), ENTRY_OF(2), ENTRY_OF(3), ENTRY_OF(4),
    ENTRY_OF(5),
    ENTRY_OF(6),
    ENTRY_OF(7), ENTRY_OF(8), ENTRY_OF(9), ENTRY_OF(10), ENTRY_OF(11), ENTRY_OF(12),
    ENTRY_OF(13),
    ENTRY_OF(14),
};
_Static_assert(sizeof calls / sizeof *calls == CINE_ROW_PAGES, "functions for each page with rows");

/* ---- opening ---- */

/* Pages that still count as open go away, the uppermost first. Those that Canon took without a word are only forgotten: their numbers are
 * Canon's again. So is one of which nobody can say whether it is ours. */
static void remove_old_pages(void)
{
    const uint32_t ours = cine_video_page_is_open();
    for (uint32_t n = CINE_PAGES; n-- > 0u;) {
        if (ours && cine_menu_state.sure[n] && cine_video_page_dialog(n))
            cine_menu_api.remove(cine_menu_state.page[n]); /* calls cine_video_page_forget() */
        cine_video_page_forget(n);
    }
}

/* Puts the color of the user's choice into Canon's menu, and keeps Canon's own to give it back later. Title and rows take their colors when the
 * page is made, so it is called before that. */
static void set_own_colors(void)
{
    cine_menu_state.colour = cine_menu_api.read(CANON_MENU_COLOURS);
    cine_menu_state.colour_ours = 1u;
    cine_menu_state.shade = cine_setting_read(CINE_SET_MENU_COLOUR);
    cine_menu_api.write(CANON_MENU_COLOURS, COLOURS_OURS);
}

/* How many rows of this page there are now. "Reset Position" is hidden when there is nothing to put back. */
static uint32_t show_needed_rows(uint32_t n, uint32_t dialog)
{
    const uint32_t count = cine_pages[n].count;
    if (cine_pages[n].rows[count - 1u].setting == CINE_RESETS && !cine_positions_are_moved()) {
        cine_menu_api.visible(dialog, CINE_FIRST_ITEM + count - 1u, 0u);
        return count - 1u;
    }
    return count;
}

/* Tells Canon which items of a page are rows, and what a finger can touch. page: Canon's number of the page. count: how many rows there are now. */
static void set_rows_and_touch(uint32_t n, uint32_t page, uint32_t count)
{
    static const uint16_t items[CINE_ROWS_MOST] = {2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u};
    static const struct cine_menu_touch fields[CINE_ROWS_MOST] = {
        {2u, KIND_ROW, 0u}, {3u, KIND_ROW, 0u}, {4u, KIND_ROW, 0u}, {5u, KIND_ROW, 0u},
        {6u, KIND_ROW, 0u}, {7u, KIND_ROW, 0u}, {8u, KIND_ROW, 0u}, {9u, KIND_ROW, 0u},
    };
    _Static_assert(CINE_FIRST_ITEM == 2u && CINE_ROWS_MOST == 8u, "the items of the rows");
    for (uint32_t i = 0u; i < sizeof cine_menu_state.touch[n] / sizeof *cine_menu_state.touch[n]; ++i)
        cine_menu_state.touch[n][i] = 0u;
    cine_menu_api.touch(page, cine_menu_state.touch[n], KIND_ROW, 0u, 0u, 0u, calls[n].press);
    cine_menu_api.rows(page, items, count, 0u);
    cine_menu_api.touch_fields(page, fields, count); /* the last of the three: it uses "touch" and puts the focus on the first row */
}

/* Tells Canon who hears when a list of this page opens and closes */
static void register_lists(uint32_t n, uint32_t dialog)
{
    uint32_t count = 0u;
    for (uint32_t i = 0u; i < cine_pages[n].count; ++i)
        if (has_list(&cine_pages[n].rows[i]))
            cine_menu_state.lists[n][count++] = (struct cine_menu_list){CINE_FIRST_ITEM + i, 2u};
    cine_menu_api.lists(dialog, calls[n].opens, calls[n].closes, cine_menu_state.lists[n], count);
}

/* Names and colours of the tabs, and then their fields for a finger: the fields of the rows, which come before this, set all colours anew. Canon adds
 * the new fields to those of the rows. */
static void write_tabs(uint32_t n, uint32_t dialog)
{
    static const struct cine_menu_touch targets[CINE_TABS] = {{CINE_TAB_ITEM, KIND_BUTTON, 0u}, {CINE_TAB_ITEM + 1u, KIND_BUTTON, 0u}};
    for (uint32_t tab = 0u; tab < CINE_TABS; ++tab) {
        const uint32_t item = CINE_TAB_ITEM + tab, page = tab ? CINE_PAGE_EXTENDED : CINE_PAGE_FIRST;
        cine_video_page_text_set(dialog, item, PLAIN_ROW_NAME, tab ? cine_pages[page].title : TITLE);
        cine_video_page_text_set(dialog, item, PLAIN_ROW_VALUE, "");
        for (uint32_t i = 0u; i < 4u; ++i)
            set_smaller_letters(dialog, item, PLAIN_ROW_SIZE + 0x400u * i);
        cine_video_page_number_set(dialog, item, PLAIN_ROW_LEFT, CINE_TAB_SPACE);
        cine_video_page_number_set(dialog, item, PLAIN_ROW_RIGHT, 0u);
        cine_video_page_number_set(dialog, item, PLAIN_ROW_FOCUS, 0u);
        cine_video_page_number_set(dialog, item, PLAIN_ROW_GROUND, page == n ? menu_colours[cine_menu_state.shade].dark : BLACK);
        cine_video_page_number_set(dialog, item, PLAIN_ROW_LETTERS, page == n ? WHITE : GREY);
    }
    for (uint32_t i = 0u; i < sizeof cine_menu_state.tab_touch / sizeof *cine_menu_state.tab_touch; ++i)
        cine_menu_state.tab_touch[i] = 0u;
    cine_menu_api.touch_state(dialog, KIND_BUTTON, cine_menu_state.tab_touch, sizeof cine_menu_state.tab_touch, targets, CINE_TABS);
    cine_menu_api.touch_more(dialog, targets, CINE_TABS);
}

/* 1: Canon finds our descriptions. Until then the entry is Canon's, with its own name and its own page. */
static uint32_t forms_are_ready(void)
{
    return cine_menu_state.ready && cine_live_table_is_active();
}

/* Makes a page that is not seen yet. 0: Canon made none, and what was on the screen stays */
uint32_t cine_video_page_make(uint32_t n, cine_menu_event event, void (*end)(void), uint32_t *dialog)
{
    if (!forms_are_ready()) /* right before the call: with an unknown number Canon makes an empty page and says nothing */
        return 0u;
    cine_video_page_colors_reapply();
    const uint32_t page = cine_menu_api.make(cine_live_table_number(LIVE_MENU_PAGE + n), event, end);
    *dialog = page && !(page & 1u) ? cine_menu_api.dialog(page) : 0u;
    if (!*dialog)
        return 0u;
    cine_menu_state.sure[n] = page_has_dialog(n, *dialog);
    cine_menu_state.page[n] = page;
    return page;
}

/* The words in the title line of this page. Empty for a page with tabs, because the tabs stand there. */
static const char *page_title(uint32_t n)
{
    if (n == CINE_PAGE_USER)
        return cine_pages[CINE_PAGE_USERS].rows[cine_menu_state.user].name;
    if (n == CINE_PAGE_CHOICES)
        return cine_menu_state.choices->name;
    return CINE_HAS_TABS(n) ? "" : cine_pages[n].title; /* the tabs stand in its place */
}

/* Makes a page with rows and shows it. 0: as above */
static uint32_t open_page(uint32_t n)
{
    uint32_t dialog;
    const uint32_t page = cine_video_page_make(n, calls[n].event, calls[n].end, &dialog);
    if (!page)
        return 0u;
    cine_menu_api.title(page, CANON_TEXT_ID_BATTERY_INFO); /* Canon asks cine_video_menu_text() for it */
    cine_video_page_title_draw(page, page_title(n)); /* after it: the title has its form and its colours now */
    cine_menu_api.menu_field(page, 0u);
    set_rows_and_touch(n, page, show_needed_rows(n, dialog));
    fill_rows(dialog, n);
    write_values(dialog, n);
    if (n == CINE_PAGE_CHOICES)
        write_choices(dialog);
    register_lists(n, dialog);
    if (CINE_HAS_TABS(n))
        write_tabs(n, dialog);
    cine_menu_api.show(page);
    return 1u;
}

/* From one page with tabs to the other, inside one picture: else Canon's menu behind them would be seen for a moment. When Canon does not make the new
 * page, the old one comes back, and when it refuses that too, the user is in Canon's menu. "entering" says to the worker that a page is open all the
 * time, so the values of the rows stay where they are. */
static void change_tab(uint32_t from, uint32_t to)
{
    /* it could be a page of Canon's by now, and this one takes it away. Such a page has no second tab */
    if (!cine_menu_state.sure[from] || !cine_video_page_dialog(from))
        return;
    cine_menu_state.entering = cine_menu_state.changing = 1u;
    BARRIER();
    cine_menu_api.lock();
    cine_menu_api.hold();
    cine_menu_api.remove(cine_menu_state.page[from]); /* calls cine_video_page_forget() */
    cine_video_page_forget(from);
    cine_video_page_colors_reapply(); /* first with the old group, or it would count as one that Canon has written */
    cine_menu_state.shade = cine_setting_read(CINE_SET_MENU_COLOUR); /* the row for it stands on one of these two pages */
    if (cine_menu_state.colour_ours)
        cine_menu_api.write(CANON_MENU_COLOURS, COLOURS_OURS);
    const uint32_t opened = open_page(to) || open_page(from);
    cine_menu_state.changing = 0u;
    if (!opened)
        restore_canon_colors();
    cine_menu_api.unlock();
    cine_menu_api.resume(); /* after it: while the lock is on this one does nothing */
    BARRIER();
    cine_menu_state.entering = 0u;
}

/* Opens the first page anew, after old pages have gone and with the user's color. Returns what the entry of Canon's menu answers: PAGE_IS_OPEN, or
 * CINE_NOT_STARTED when there is no page. */
static uint32_t reopen_first_page(void)
{
    remove_old_pages();
    if (!forms_are_ready())
        return CINE_NOT_STARTED;
    cine_menu_state.opened = cine_menu_state.opened + 1u;
    BARRIER();      /* so that a page that was lost before does not count for this one */
    set_own_colors(); /* title and rows take their colours while the page is made */
    if (open_page(CINE_PAGE_FIRST))
        return PAGE_IS_OPEN;
    restore_canon_colors();
    return CINE_NOT_STARTED;
}

/* Canon calls it when the entry is chosen */
static uint32_t open_first_page(void)
{
    cine_menu_state.entering = 1u;
    BARRIER();
    const uint32_t opened = reopen_first_page();
    BARRIER(); /* the numbers of the pages before this word */
    cine_menu_state.entering = 0u;
    return opened;
}

/* Opens the first page of the Canon-style menu, as the entry in Canon's menu does. For the quick row, on Canon's GUI task, while Canon's menu
 * stands. */
void cine_video_page_open(void)
{
    (void)open_first_page();
}

/* ---- the entry, from the two changes in cine_menu_canon_api.c ---- */

/* A page that went without cine_video_page_forget() has left our colours. Canon's menu comes back with the next two calls, on the task that may write them. */
static void restore_colors_of_lost_page(void)
{
    if (cine_menu_state.colour_ours && cine_menu_state.lost == cine_menu_state.opened)
        restore_canon_colors();
}

/* Pages of ours have this text as their title too, also when they were opened from the page Cine */
static uint32_t entry_is_active(void)
{
    return forms_are_ready() && (*cine_page_extra_setting_find(CINE_OTHER_ENTRY) || cine_video_page_is_busy());
}

/* Which words does this text of Canon's menu have? The entry "Battery info." is called "Assistance Functions". The change in Canon's program asks
 * here when the menu needs a text.
 * text: Canon's number of the text. Returns our words, or 0: Canon takes its own. */
const char *cine_video_menu_text(uint32_t text)
{
    static const char title[] = TITLE;
    restore_colors_of_lost_page();
    return text == CANON_TEXT_ID_BATTERY_INFO && entry_is_active() ? title : 0;
}

/* Canon looks up here what an entry starts: its number, three words with conditions, and the function. Ours has no condition. */
uint32_t cine_video_menu_record(uint32_t entry, uint32_t *record)
{
    restore_colors_of_lost_page();
    if ((entry & ENTRY_NUMBER) != CANON_MENU_ENTRY_BATTERY_INFO || !entry_is_active())
        return 0u;
    record[0] = entry & ENTRY_NUMBER;
    record[1] = record[2] = record[3] = 0u;
    record[4] = (uint32_t)(uintptr_t)open_first_page;
    return 1u;
}

/* ---- the worker ---- */

/* Is one of our pages open? A page that went without telling us does not count. Can be asked on each task. */
uint32_t cine_video_page_is_open(void)
{
    uint32_t open = 0u;
    for (uint32_t n = 0u; n < CINE_PAGES; ++n)
        open |= cine_menu_state.page[n];
    return open && cine_menu_state.lost != cine_menu_state.opened;
}

/* Is one of our pages open, or is the first one just being opened? The worker asks this before the quick row or a finger changes something. */
uint32_t cine_video_page_is_busy(void)
{
    const uint32_t entering = cine_menu_state.entering;
    BARRIER(); /* in this order: open_first_page() writes the numbers of the pages, then this word */
    return entering || cine_video_page_is_open();
}

/* The descriptions are written once, before their numbers lead to them in Canon's table, and never again: Canon can read them at any time while a
 * page is open */
static void write_descriptions(void)
{
    uint32_t at[CINE_PAGES + 1u];
    if (!forms && !(forms = cine_video_page_memory_take(4u * FORMS_WORDS)))
        return;
    at[0] = 0u;
    for (uint32_t n = 0u; n < CINE_PAGES; ++n) {
        const uint32_t room = FORMS_WORDS - at[n];
        const uint32_t words = n < CINE_ROW_PAGES ? cine_video_page_form_make(n, forms + at[n], room) : cine_video_number_form_make(forms + at[n], room);
        if (!words)
            return; /* the entry stays Canon's, and the next look tries again */
        at[n + 1u] = at[n] + words;
    }
    for (uint32_t n = 0u; n < CINE_PAGES; ++n)
        cine_live_table_entry_write(LIVE_MENU_PAGE + n, forms + at[n]);
    cine_menu_state.ready = 1u;
}

/* Normally Canon calls cine_video_page_forget(). If a page went without it, the live picture says so: it is not there while a page is open. */
static void watch_for_lost_page(void)
{
    cine_menu_state.live = cine_video_page_is_open() && !cine_menu_api.read(CINE_GUI_MODE) ? cine_menu_state.live + 1u : 0u;
    if (cine_menu_state.live >= SECOND)
        cine_menu_state.lost = cine_menu_state.opened;
}

/* The part of the menu that the worker does at each tick: writes the descriptions once, keeps our table in Canon's memory, and notices a page that
 * went without telling us. */
void cine_video_page_tick(void)
{
    if (!cine_menu_api.active())
        return; /* Canon's program is another one */
    watch_for_lost_page();
    if (cine_video_page_is_open())
        (void)cine_live_table_install(); /* Canon has to find their numbers at any time, at a change of the language too (cine_dialog_table.c) */
    if (cine_menu_state.look) {
        --cine_menu_state.look;
        return;
    }
    cine_menu_state.look = SECOND;
    if (cine_live_table_install() && !cine_menu_state.ready) /* the table goes in again when Canon has set it back; "ready" stays */
        write_descriptions();
}
