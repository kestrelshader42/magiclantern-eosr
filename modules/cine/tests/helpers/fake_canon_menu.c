/* See fake_canon_menu.h: the pages of the menu, what the user does there and what is seen */
#include <stdio.h>
#include <string.h>
#include "fake_canon_menu.h"
#include "cine_menu.h"

#define PAGES_AT 0x2F0000u              /* the numbers of the pages */
#define FUNCTION_ROWS 0xE0794001u       /* what Canon puts into a state for touch */
#define FUNCTION_TARGETS 0xE0794101u

/* ---- the properties of items ---- */

static struct { uint32_t dialog, item, property, bytes; union { uint8_t data[120]; uint32_t number; }; } sets[3000];  /* dialog: canon_dialog.made */
static uint32_t sets_many;
static uint32_t made(uint32_t dialog) { const struct canon_dialog *const d = canon_dialog_at(dialog); return d ? d->made : 0; }
/* Those of dialogs that are gone make room */
static void sweep(void)
{
    uint32_t kept = 0;
    for (uint32_t i = 0; i < sets_many; i++)
        for (uint32_t p = 0; p < canon.pages; p++)
            if (sets[i].dialog == canon.page[p].dialog->made || sets[i].dialog == canon.page[p].title->made)
            {
                sets[kept++] = sets[i];
                break;
            }
    sets_many = kept;
}

static uint32_t set_at(uint32_t address, uint32_t item, uint32_t property)
{
    const uint32_t dialog = made(address);
    uint32_t i = 0;
    while (i < sets_many && (sets[i].dialog != dialog || sets[i].item != item || sets[i].property != property))
        i++;
    return i;
}
/* How many bytes this property has on this kind of item: 0, a text; 99, Canon does not know it there */
static uint32_t bytes_of(const struct canon_item *i, uint32_t property)
{
    static const struct { uint32_t kind, property, bytes; } all[] = {
        { 7, 0x010C0D00, 0 }, { 7, 0x001D3100, 4 }, { 7, 0x001E2100, 4 }, { 7, 0x001F2200, 4 }, { 7, 0x050C2300, 8 }, { 7, 0x000C2700, 4 },
        { 7, 0x0B0C6500, 1 }, { 7, 0x0C0C6700, 1 }, { 7, 0x0C0C6B00, 1 }, { 7, 0x0C0C6F00, 1 },
        { 23, 0x010C0B00, 0 }, { 23, 0x010C4300, 0 }, { 23, 0x0C0C3200, 1 }, { 23, 0x0C0C3600, 1 }, { 23, 0x0C0C3A00, 1 }, { 23, 0x0C0C3E00, 1 },
        { 23, 0x000C0D00, 4 }, { 23, 0x000C1300, 4 }, { 23, 0x030C0200, 4 }, { 23, 0x090C1D00, 4 }, { 23, 0x090C1F00, 4 },
        { 3, 0x000C2300, 4 }, { 3, 0x000C2400, 4 }, { 14, 0x0B, 0 },
    };
    if (i->kind == 7 && property - 0x011C7D00u < i->room)
        return 0;
    if (i->kind == 7 && property - 0x0C1C8800u < i->room)
        return 1;
    for (uint32_t n = 0; n < sizeof(all) / sizeof(all[0]); n++)
        if (all[n].kind == i->kind && all[n].property == property)
            return all[n].bytes;
    return 99;
}
static void set(uint32_t dialog, uint32_t property, const void *value, uint32_t bytes, uint32_t item)
{
    struct canon_item *const i = canon_known_item(dialog, item, "set");
    if (!i)
        return;
    const uint32_t right = bytes_of(i, property), at = set_at(dialog, item, property);
    if (right == 99 || (right && right != bytes) || bytes > 120 || at >= 3000)
    {
        CANON_FAULT("property %08x with %u bytes on item %u of kind %u, room %u", property, bytes, item, i->kind, i->room);
        return;
    }
    if (!right && (!bytes || strlen(value) != bytes - 1))
        CANON_FAULT("item %u: a text without its end", item);
    sets[at].dialog = made(dialog); sets[at].item = item; sets[at].property = property; sets[at].bytes = bytes;
    memset(sets[at].data, 0, sizeof(sets[at].data));
    memcpy(sets[at].data, value, bytes);
    if (at == sets_many)
        sets_many++;
    const uint32_t number = sets[at].number;
    if (property == 0x001D3100) i->room = number;
    if (property == 0x001E2100 && (i->values = number) > i->room) CANON_FAULT("item %u: %u values, room for %u", item, number, i->room);
    if (property == 0x000C2400 && number > 9) CANON_FAULT("item %u: digit %u", item, number);
}
const char *canon_text(const struct canon_dialog *dialog, uint32_t item, uint32_t property)
{
    const uint32_t at = dialog ? set_at(dialog->address, item, property) : sets_many;
    return at < sets_many ? (const char *)sets[at].data : 0;
}
uint32_t canon_number(const struct canon_dialog *dialog, uint32_t item, uint32_t property)
{
    const uint32_t at = dialog ? set_at(dialog->address, item, property) : sets_many;
    return at < sets_many ? sets[at].number : 0xBAD;
}
static void get(uint32_t dialog, uint32_t property, const void **value, uint16_t *bytes, uint32_t item)
{
    struct canon_item *const i = canon_known_item(dialog, item, "get");
    if (!i || i->kind != 7 || property != 0x001F2200)
    {
        CANON_FAULT("get %08x of item %u", property, item);
        return;
    }
    if (canon_refuses(&canon.get))
    {
        *bytes = canon.get.answer;      /* nothing, or something of another length */
        *value = canon.get.answer ? &i->value : 0;
        return;
    }
    *value = &i->value;
    *bytes = 4;
}
static void list_value(uint32_t dialog, uint32_t item, uint32_t value)
{
    struct canon_item *const i = canon_known_item(dialog, item, "value");
    if (i && (i->kind != 7 || value >= i->values))
        CANON_FAULT("item %u: value %u of %u", item, value, i->values);
    else if (i)
        i->value = value;
}
static void grey(uint32_t dialog, uint32_t item, uint32_t values, uint32_t is_grey)
{
    struct canon_item *const i = canon_known_item(dialog, item, "grey");
    if (!i)
        return;
    if (i->kind == 7 && values > i->room)
        CANON_FAULT("item %u: %u values, room for %u", item, values, i->room);
    for (uint32_t p = 0; p < canon.pages; p++)
        if (canon.page[p].dialog->address == dialog && canon.page[p].list == item)
            CANON_FAULT("item %u changes while its list is open", item);
    i->values = values;
    i->grey = is_grey;
}
static void visible(uint32_t dialog, uint32_t item, uint32_t is_visible)
{
    struct canon_item *const i = canon_known_item(dialog, item, "visible");
    if (i)
        i->visible = is_visible;
}
/* ---- pages ---- */

#define drawing canon.drawing
static void lock(void) { if (drawing) CANON_FAULT("lock at %u", drawing); drawing = 1; }
static void hold(void) { if (drawing != 1) CANON_FAULT("hold at %u", drawing); drawing = 2; }
static void unlock(void) { if (drawing != 2) CANON_FAULT("unlock at %u", drawing); drawing = 3; }
static void resume(void) { if (drawing != 3) CANON_FAULT("resume at %u", drawing); drawing = 0; canon.screens++; }

static struct canon_page *page_at(uint32_t handle)
{
    for (uint32_t i = 0; i < canon.pages; i++)
        if (canon.page[i].handle == handle)
            return &canon.page[i];
    return 0;
}
static struct canon_page *known_page(uint32_t handle, const char *what)
{
    struct canon_page *const p = page_at(handle);
    if (!p)
        CANON_FAULT("%s of page %x, which is not open", what, handle);
    return p;
}
struct canon_page *canon_top(void) { return canon.pages ? &canon.page[canon.pages - 1] : 0; }

static struct canon_page *new_page(struct canon_dialog *dialog, struct canon_dialog *title)
{
    uint32_t handle = PAGES_AT;
    while (page_at(handle))         /* the number of a page that is gone is used again */
        handle += 8;
    struct canon_page *const p = &canon.page[canon.pages++];
    *p = (struct canon_page){ .handle = handle, .dialog = dialog, .title = title };
    return p;
}
static uint32_t make(uint32_t number, cine_menu_event event, void (*end)(void))
{
    if (canon_refuses(&canon.make))
        return canon.make.answer;
    sweep();
    struct canon_dialog *const d = canon_dialog_from_table(number), *const title = canon_new_dialog(1);
    canon_add_item(title, 14, 3);
    struct canon_page *const p = new_page(d, title);
    p->event = event;
    p->end = end;
    return p->handle;
}
static uint32_t page_dialog(uint32_t handle)
{
    const struct canon_page *const p = page_at(handle);
    return p && !canon_refuses(&canon.page_dialog) ? p->dialog->address : 0;
}
static uint32_t title_dialog(uint32_t handle)
{
    const struct canon_page *const p = page_at(handle);
    return p && !canon_refuses(&canon.title_dialog) ? p->title->address : 0;
}
/* The uppermost page goes. Canon's menu behind the last one writes its own colours, or the page below hears that it is on top again */
static void goes(uint32_t with_call)
{
    const struct canon_page p = *canon_top();
    canon.pages--;
    (*canon_ram(p.dialog->address)) = (*canon_ram(p.title->address)) = 0;
    if (with_call && p.end)
        p.end();
    if (!canon.pages)
        (*canon_ram(CANON_MENU_COLOURS)) = 1;
    else if (with_call && canon_top()->event)
        (void)canon_top()->event(0x800, 0, 0);
}
static void remove_page(uint32_t handle)
{
    struct canon_page *const p = known_page(handle, "remove");
    if (p && p != canon_top())
        CANON_FAULT("remove: page %x is not the uppermost one", handle);
    else if (p)
        goes(1);
}
static void title(uint32_t handle, uint32_t text)
{
    struct canon_page *const p = known_page(handle, "title");
    const char *const ours = cine_video_menu_text(text), *const words = ours ? ours : "Battery info.";   /* through the change in Canon's program */
    if (p)
        set(p->title->address, 0x0B, words, strlen(words) + 1, 3);
}
static void menu_field(uint32_t handle, uint32_t zero)
{
    struct canon_page *const p = known_page(handle, "menu field");
    if (p && !zero)
        p->menu_field = 1;
}
static void empty_state(const uint32_t *state, uint32_t words)
{
    for (uint32_t i = 0; i < words; i++)
        if (state[i])
            CANON_FAULT("a state that is not empty: word %u is %x", i, state[i]);
}
static void touch(uint32_t handle, uint32_t state[6], uint32_t six, uint32_t zero, uint32_t zero2, uint32_t zero3, cine_menu_press press)
{
    struct canon_page *const p = known_page(handle, "touch");
    empty_state(state, 6);
    if (!p || six != 6 || zero || zero2 || zero3)
        return;
    state[5] = canon.touch ? FUNCTION_ROWS : 0;
    p->press = press;
}
static void rows(uint32_t handle, const uint16_t *items, uint32_t count, uint32_t zero)
{
    struct canon_page *const p = known_page(handle, "rows");
    for (uint32_t i = 0; p && i < count; i++)
        if (!canon_item_of(p->dialog, items[i]) || zero)
            CANON_FAULT("rows: no item %u", items[i]);
    if (p)
        p->rows = count;
}
static void touch_fields(uint32_t handle, const struct cine_menu_touch *fields, uint32_t count)
{
    struct canon_page *const p = known_page(handle, "touch fields");
    if (!p)
        return;
    if (count && !p->press)
        CANON_FAULT("touch fields before touch");
    for (uint32_t i = 0; i < count; i++)
        if (!canon_item_of(p->dialog, fields[i].item))
            CANON_FAULT("touch fields: no item %u", fields[i].item);
    for (uint32_t i = 0; i < sets_many; i++)        /* it sets all colours anew */
        if (sets[i].dialog == p->dialog->made && (sets[i].property == 0x090C1D00 || sets[i].property == 0x090C1F00))
            sets[i].item = 0;
    p->fields = count;
    p->focus = count ? fields[0].item : p->focus;
}
static void show_page(uint32_t handle)
{
    struct canon_page *const p = known_page(handle, "show");
    if (p)
        p->shown = 1;
    canon.screens++;
}
static uint32_t row_event(uint32_t handle, uint32_t item, uint32_t a, uint32_t b)
{
    struct canon_page *const p = known_page(handle, "row event");
    struct canon_item *const i = p ? canon_item_of(p->dialog, item) : 0;
    (void)a;
    if (!i || p->list)
    {
        CANON_FAULT("event of row %u", item);
        return 100;
    }
    p->focus = item;
    if (i->kind != 7 || i->grey)
    {
        if (p->press)
            p->press(item, b);
        return 101;
    }
    if (!p->opens)
        CANON_FAULT("nobody hears that the list of row %u opens", item);
    p->list = item;
    if (p->opens && p->opens() != 1)
        CANON_FAULT("the screen would stand still");
    return 101;
}
static void list_opens(uint32_t handle) { struct canon_page *const p = known_page(handle, "list opens"); if (p) p->menu_field = 0; }
static void list_closes(uint32_t handle) { struct canon_page *const p = known_page(handle, "list closes"); if (p) p->menu_field = 1; }
static void lists(uint32_t dialog, uint32_t (*opens)(void), uint32_t (*closes)(uint32_t reason), const struct cine_menu_list *of, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++)
    {
        const struct canon_item *const row = canon_known_item(dialog, of[i].item, "lists");
        if (row && (row->kind != 7 || of[i].two != 2))
            CANON_FAULT("lists: item %u has none", of[i].item);
    }
    for (uint32_t i = 0; i < canon.pages; i++)
        if (canon.page[i].dialog->address == dialog)
        {
            canon.page[i].opens = opens;
            canon.page[i].closes = closes;
        }
}
static void focus_of(uint32_t dialog, uint16_t *item)
{
    for (uint32_t i = 0; i < canon.pages; i++)
        if (canon.page[i].dialog->address == dialog)
            *item = canon.page[i].focus;
}

static void reason_make(uint32_t *state, uint32_t one, uint32_t kind, uint32_t kind2)
{
    empty_state(state, 456 / 4);
    state[0] = one == 1 && kind == 30 && kind2 == 33 ? 0x600D : 0;
}
static void reason_open(uint32_t text, uint32_t zero, uint32_t *state)
{
    if (state[0] != 0x600D || zero)
        CANON_FAULT("a screen with a reason, without its state");
    (*canon_ram(CANON_REASON_PAGE)) = canon.reason.answer;
    if (canon_refuses(&canon.reason))
        return;
    struct canon_dialog *const d = canon_new_dialog(2), *const t = canon_new_dialog(1);
    for (uint32_t i = 2; i < 7; i++) canon_add_item(d, 14, i);
    canon_add_item(t, 14, 3);
    struct canon_page *const p = new_page(d, t);
    p->shown = 1;
    title(p->handle, text);
    (*canon_ram(CANON_REASON_PAGE)) = p->handle;
}

static void targets(uint32_t dialog, const struct cine_menu_touch *fields, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++)
        (void)canon_known_item(dialog, fields[i].item, "touch");
}
static void touch_state(uint32_t dialog, uint32_t kind, uint32_t state[6], uint32_t bytes, const struct cine_menu_touch *fields, uint32_t count)
{
    struct canon_dialog *const d = canon_living(dialog, "touch state");
    empty_state(state, 6);
    targets(dialog, fields, count);
    if (!d || bytes != 24)
        return;
    d->touch_kinds |= 1u << kind;
    state[5] = canon.touch ? FUNCTION_TARGETS + 4 * kind : 0;
}
static void touch_more(uint32_t dialog, const struct cine_menu_touch *fields, uint32_t count)
{
    struct canon_dialog *const d = canon_living(dialog, "touch");
    targets(dialog, fields, count);
    if (d)
        d->touch_fields += count;
}
/* The functions behind a state: only when Canon has put them there */
static uint32_t ask(uint32_t function, uint32_t item, uint32_t action, uint32_t *state)
{
    (void)item; (void)action;
    if (function != state[5] || function < FUNCTION_TARGETS || function > FUNCTION_TARGETS + 4 * 16)
        CANON_FAULT("calls %x for a finger", function);
    return canon.finger;
}

/* ---- the page with a number ---- */

static uint32_t finger(uint32_t function, uint32_t focus, uint32_t item, uint32_t action, uint32_t *state)
{
    (void)focus;
    return ask(function, item, action, state);
}
static uint32_t arrow(uint32_t function, uint32_t action, uint32_t *state) { return ask(function, 0, action, state); }
static void frames(uint32_t handle, uint32_t (*of)[4], uint32_t count)
{
    struct canon_page *const p = known_page(handle, "frames");
    for (uint32_t i = 0; p && i < count; i++)
        if (!canon_item_of(p->dialog, of[i][0]) || !canon_item_of(p->dialog, of[i][2]))
            CANON_FAULT("frames: no item %u or %u", of[i][0], of[i][2]);
    if (p) { p->frames = of; p->frames_many = count; }
}
static void focus_on(uint32_t handle, uint32_t item)
{
    struct canon_page *const p = known_page(handle, "focus");
    if (p && !canon_item_of(p->dialog, item))
        CANON_FAULT("focus on item %u", item);
    else if (p)
        p->focus = item;
}
static uint32_t touch_is_on(void) { return canon.touch; }
static void only_touch(uint32_t dialog, const struct cine_number_pair *items, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++)
    {
        struct canon_item *const it = canon_known_item(dialog, items[i].item, "only touch");
        if (it && items[i].how == 1 && !canon.touch)
            it->visible = 0;
    }
}
static void look(uint32_t dialog, uint32_t item, uint32_t free)
{
    struct canon_item *const i = canon_known_item(dialog, item, "look");
    if (i)
        i->look = free;
}
static void move(uint32_t dialog, uint32_t x, uint32_t y, uint32_t item)
{
    struct canon_item *const i = canon_known_item(dialog, item, "move");
    if (!i)
        return;
    i->x = (int)x;
    i->y = (int)y;
    if (i->x < 0 || i->x > 720 || i->y < 0 || i->y > 480)
        CANON_FAULT("item %u moves to %d %d", item, i->x, i->y);
}

/* ---- the quick row ---- */

static uint32_t known(void) { return canon.known; }
static uint32_t movie(void) { return canon.movie; }
static uint32_t photo(void) { return canon.photo; }
static void post(uint32_t event_class, uint32_t code, uint32_t zero, uint32_t one)
{
    if (zero || one != 1)
        CANON_FAULT("posts %u %u %u %u", event_class, code, zero, one);
    canon.posted[canon.posts % 64].event_class = event_class;
    canon.posted[canon.posts++ % 64].code = code;
}
static void handle_event(const uint32_t *slot)
{
    memcpy(canon.handled, slot, sizeof(canon.handled));
    canon.handles++;
}

const struct cine_menu_api cine_menu_api = {
    .read = canon_read, .write = canon_write, .ask = ask, .active = known, .make = make, .dialog = page_dialog, .title = title, .menu_field = menu_field,
    .touch = touch, .rows = rows, .touch_fields = touch_fields, .show = show_page, .remove = remove_page, .row_event = row_event,
    .list_opens = list_opens, .list_closes = list_closes, .lists = lists, .set = set, .get = get, .focus = focus_of, .value = list_value, .draw = canon_draw,
    .grey = grey, .visible = visible, .title_dialog = title_dialog, .reason_make = reason_make, .reason_open = reason_open,
    .touch_state = touch_state, .touch_more = touch_more, .lock = lock, .hold = hold, .unlock = unlock, .resume = resume,
};
const struct cine_number_api cine_number_api = { finger, arrow, frames, focus_on, touch_is_on, only_touch, look, move };
const struct quick_row_api cine_quick_row_api = { .read = canon_read, .active = known, .movie = movie, .photo = photo, .post = post, .handle = handle_event };

/* The room for the descriptions: Magic Lantern's memory */
uint32_t *cine_video_page_memory_take(uint32_t bytes)
{
    static uint32_t room[4000];
    if (canon_refuses(&canon.room) || bytes > sizeof(room))
        return 0;
    return room;
}

/* ---- what the user does and sees ---- */

void canon_menu_opens(void)
{
    (*canon_ram(CINE_GUI_MODE)) = CANON_GUI_MODE_IS_MENU;
    (*canon_ram(CANON_LIVE_VIEW_DIALOG)) = 0;
    (*canon_ram(CANON_MENU_COLOURS)) = 1;
}
static void menu_ends(uint32_t with_calls)
{
    for (uint32_t i = 0; i < canon.pages; i++)
        canon.page[i].event = 0;    /* all of them go: none is on top again */
    while (canon.pages)
        goes(with_calls);
    (*canon_ram(CINE_GUI_MODE)) = 0;
    (*canon_ram(CANON_LIVE_VIEW_DIALOG)) = 0x1234;
}
void canon_menu_closes(void) { menu_ends(1); }
void canon_pages_lost(void) { menu_ends(0); }
uint32_t canon_entry(void)
{
    uint32_t record[5] = { 0 };
    if (!cine_video_menu_record(CANON_MENU_ENTRY_BATTERY_INFO | 0x80000000u, record))
        return 0;
    if (record[0] != CANON_MENU_ENTRY_BATTERY_INFO || record[1] || record[2] || record[3])
        CANON_FAULT("a record with a condition");
    return ((uint32_t (*)(void))(uintptr_t)record[4])() == 0;
}
uint32_t canon_event(uint32_t event, uint32_t a, uint32_t b)
{
    const uint32_t answer = canon_top() && canon_top()->event ? canon_top()->event(event, a, b) : 100;
    if (answer < 100 || answer > 102)
        CANON_FAULT("event %x: answer %u", event, answer);
    return answer;
}
static void list_ends(uint32_t taken)
{
    struct canon_page *const p = canon_top();
    p->list = 0;
    if (p->closes(taken) != 1)
        CANON_FAULT("the screen would stand still");
}
void canon_back(void)
{
    if (!canon_top())
        return;
    if (canon_top()->list)
        list_ends(0);
    else if (canon_event(0x801, 0, 0) == 100)
        goes(1);
}
void canon_set(uint32_t item) { (void)canon_event(item, 0, 0); }
void canon_take(uint32_t value)
{
    struct canon_page *const p = canon_top();
    struct canon_item *const i = p ? canon_item_of(p->dialog, p->list) : 0;
    if (!i || value >= i->values)
    {
        CANON_FAULT("no open list with value %u", value);
        return;
    }
    i->value = value;
    list_ends(1);
}
struct canon_item *canon_item(uint32_t number) { return canon_top() ? canon_item_of(canon_top()->dialog, number) : 0; }
const char *canon_name(const struct canon_item *row)
{
    const char *const name = canon_text(canon_top()->dialog, row->number, row->kind == 7 ? 0x010C0D00 : 0x010C0B00);
    return name ? name : "";
}
const char *canon_value(const struct canon_item *row)
{
    const char *const value = canon_text(canon_top()->dialog, row->number, row->kind == 7 ? 0x011C7D00 + row->value : 0x010C4300);
    return value ? value : "";
}
struct canon_item *canon_row(const char *name)
{
    struct canon_page *const p = canon_top();
    for (uint32_t i = 0; p && i < p->dialog->items; i++)
        if (p->dialog->item[i].visible && p->dialog->item[i].number < CINE_TAB_ITEM && !strcmp(canon_name(&p->dialog->item[i]), name))
            return &p->dialog->item[i];
    return 0;
}
const char *canon_title(void)
{
    const char *const words = canon_top() ? canon_text(canon_top()->title, 3, 0x0B) : 0;
    return words ? words : "";
}
uint32_t canon_other_page(uint32_t number)
{
    struct canon_dialog *const d = canon_new_dialog(number), *const t = canon_new_dialog(1);
    canon_add_item(t, 14, 3);
    return new_page(d, t)->handle;
}
