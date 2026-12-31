/* See fake_canon_menu.h: memory, descriptions, dialogs and timers */
#include <stdio.h>
#include <string.h>
#include "fake_canon_menu.h"

struct canon canon;
#define RAM_BYTES 0x300000u
#define DIALOGS_AT 0x200000u        /* a dialog every 256 bytes */
#define SETTINGS_AT 0x280000u
#define QUEUE 0x5A0u                /* Canon's queue with the free timers */
#define TAG 0x44494C47u
static uint32_t ram[RAM_BYTES / 4], rom[4096], rom_words;

/* 1: Canon refuses now */
uint32_t canon_refuses(struct refusal *r)
{
    if (r->times > 0)
        r->times--;
    else if (!r->times)
        return 0;
    return 1;
}

/* ---- memory ---- */

uint32_t *canon_ram(uint32_t address) { return &ram[address / 4]; }
uint32_t *canon_rom(uint32_t address) { return &rom[(address - CANON_DIALOGS) / 4]; }
uint32_t *canon_form(uint32_t number) { return &rom[rom[number] / 4]; }
uint32_t canon_read(uint32_t address)
{
    if (address & 3)
        CANON_FAULT("reads at %x, which is no whole word", address);
    if (address < RAM_BYTES)
        return ram[address / 4];
    if (address - CANON_DIALOGS < 4 * rom_words)
        return rom[(address - CANON_DIALOGS) / 4];
    if (address >= 0x400000u && address < 0x80000000u)      /* what the test itself has in its memory */
        return *(const uint32_t *)(uintptr_t)address;
    CANON_FAULT("reads at %x", address);
    return 0;
}
void canon_write(uint32_t address, uint32_t value)
{
    if (address != CANON_DIALOG_TABLE && address != CANON_MENU_COLOURS)
        CANON_FAULT("somebody writes to %x", address);
    else
        ram[address / 4] = value;
}

/* ---- descriptions of Canon's own ---- */

static uint32_t form_begins, items_at, properties_at;
static void put(uint32_t value) { rom[rom_words++] = value; }
static void form(uint32_t number)
{
    rom[number] = 4 * rom_words;
    form_begins = rom_words;
    put(1); put(1); put(0); put(0); put(0); put(0); put(0);
    put(52); put(720u << 16); put(480);
    while (rom_words < form_begins + LIVE_DIALOG_HEAD_BYTES / 4)
        put(0);
    items_at = form_begins + 1;
    properties_at = form_begins + 2;
}
static void item(uint32_t kind, uint32_t properties, uint32_t number, uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    put(kind | properties << 16); put(number); put(x | y << 16); put(w | h << 16);
    rom[items_at] += 1u << 16;
    rom[properties_at] += properties;
}
static void property(uint32_t number, uint32_t bytes)
{
    put(number << 8 | 1u << 16 | bytes << 24);
    for (uint32_t i = 0; i < bytes; i += 4)
        put(0);
}
static void list_row(uint32_t number, uint32_t y)
{
    item(7, 16, number, 0, y, 720, 52);
    property(0x1F, 8); property(0x23, 8); property(0x24, 8); property(0x26, 4);
    for (uint32_t i = 0; i < 12; i++) property(0x40 + i, 4);
}
static void plain_row(uint32_t number, uint32_t y)
{
    item(23, 6, number, 0, y, 720, 52);
    property(0x0F, 8);
    for (uint32_t i = 0; i < 5; i++) property(0x40 + i, 4);
}
static void number_page(void)
{
    static const uint8_t kinds[17] = { 2, 2, 22, 22, 22, 10, 10, 10, 3, 3, 3, 22, 10, 1, 22, 10, 1 };
    form(CANON_DIALOG_NUMBER_PAGE);
    for (uint32_t i = 0; i < 17; i++)
    {
        const uint32_t k = kinds[i], many = k == 2 ? 4 : k == 22 ? 1 : k == 10 ? (i < 11 ? 4 : 3) : k == 1 ? 6 : 16;
        item(k, many, 2 + i, 40, 100, 62, 100);
        for (uint32_t p = 0; p < many; p++)
            property(0x40 + p, k == 3 && (p == 5 || p == 6 || p == 12 || p == 13) ? 8 : 4);
    }
}
static void line_page(void)
{
    form(CANON_DIALOG_LINE_PAGE);
    for (uint32_t i = 0; i < 6; i++) { item(22, 1, 2 + i, 0, 0, 100, 100); property(0x40, 4); }
    item(14, 2, 8, 100, 400, 520, 40);
    property(0x08, 4); property(0x0D, 4);
    for (uint32_t i = 0; i < 32; i++) { item(22, 1, 9 + i, 0, 0, 100, 100); property(0x40, 4); }
}
static void write_rom(void)
{
    memset(rom, 0, sizeof(rom));
    rom[0] = CANON_DIALOG_COUNT;
    rom_words = 1 + CANON_DIALOG_COUNT;
    form(LIVE_DIALOG_MODEL);
    for (uint32_t i = 1; i <= CANON_DIALOG_COUNT; i++) rom[i] = rom[LIVE_DIALOG_MODEL];
    form(CANON_DIALOG_MENU_PAGE);
    list_row(2, 92); list_row(3, 144); plain_row(4, 196); plain_row(5, 248);
    number_page();
    line_page();
}

/* ---- dialogs ---- */

static struct canon_dialog dialogs[24];

struct canon_dialog *canon_dialog_at(uint32_t address)
{
    const uint32_t n = (address - DIALOGS_AT) / 0x100;
    return n < 24 && !(address & 0xFF) && dialogs[n].address && ram[address / 4] == TAG ? &dialogs[n] : 0;
}
struct canon_dialog *canon_living(uint32_t address, const char *what)
{
    struct canon_dialog *const d = canon_dialog_at(address);
    if (!d)
        CANON_FAULT("%s of %x, which is no dialog", what, address);
    return d;
}
uint32_t canon_dialogs(void)
{
    uint32_t many = 0;
    for (uint32_t i = 0; i < 24; i++)
        many += dialogs[i].address && ram[dialogs[i].address / 4] == TAG;
    return many;
}
struct canon_item *canon_item_of(struct canon_dialog *d, uint32_t number)
{
    for (uint32_t i = 0; d && i < d->items; i++)
        if (d->item[i].number == number)
            return &d->item[i];
    return 0;
}
struct canon_item *canon_known_item(uint32_t dialog, uint32_t number, const char *what)
{
    struct canon_dialog *const d = canon_living(dialog, what);
    struct canon_item *const i = canon_item_of(d, number);
    if (d && !i)
        CANON_FAULT("%s: dialog %u has no item %u", what, d->number, number);
    return i;
}
struct canon_dialog *canon_new_dialog(uint32_t number)
{
    uint32_t n = 0;
    while (n < 23 && dialogs[n].address && ram[dialogs[n].address / 4] == TAG)
        n++;
    struct canon_dialog *const d = &dialogs[n];
    memset(d, 0, sizeof(*d));
    d->address = DIALOGS_AT + 0x100 * n;
    d->number = number;
    d->made = ++canon.made;
    ram[d->address / 4] = TAG;
    ram[(d->address + LIVE_DIALOG_NUMBER) / 4] = canon.other_layout ? 0 : number;
    return d;
}
void canon_add_item(struct canon_dialog *d, uint32_t kind, uint32_t number)
{
    d->item[d->items++] = (struct canon_item){ .kind = kind, .number = number, .visible = 1 };
}

/* Goes through a description as Canon does. Each length has to be right, or Canon would read something else as the next item */
static void read_form(struct canon_dialog *d, uint32_t address)
{
    const uint32_t many = canon_read(address + 4) >> 16, properties = canon_read(address + 8);
    uint32_t at = address + LIVE_DIALOG_HEAD_BYTES, seen = 0;
    if (canon_read(address) != 1 || (canon_read(address + 4) & 0xFFFF) != 1 || many > 48)
    {
        CANON_FAULT("dialog %u: head %x %x", d->number, canon_read(address), canon_read(address + 4));
        return;
    }
    for (uint32_t n = 0; n < many; n++)
    {
        const uint32_t head = canon_read(at), place = canon_read(at + 8), size = canon_read(at + 12);
        canon_add_item(d, head & 0xFFFF, canon_read(at + 4));
        struct canon_item *const i = &d->item[d->items - 1];
        i->form = at;
        i->x = (int16_t)place; i->y = (int16_t)(place >> 16); i->w = size & 0xFFFF; i->h = size >> 16;
        if (i->x < 0 || i->y < 0 || i->x + i->w > 720 || i->y + i->h > 540 || head >> 16 > 20 || !i->kind)
            CANON_FAULT("dialog %u, item %u: %d %d %d %d", d->number, i->number, i->x, i->y, i->w, i->h);
        for (uint32_t k = 0; k + 1 < d->items; k++)
            if (d->item[k].number == i->number)
                CANON_FAULT("dialog %u has two items %u", d->number, i->number);
        at += 16;
        for (uint32_t p = head >> 16; p; p--, seen++)
        {
            const uint32_t what = canon_read(at), bytes = what >> 24;
            if ((bytes & 3) || !bytes)
                CANON_FAULT("dialog %u, item %u: a property of %u bytes", d->number, i->number, bytes);
            if ((what >> 16 & 0xFF) == 2 && canon_read(at + bytes) >> 24)
                CANON_FAULT("dialog %u, item %u: a text without an end", d->number, i->number);
            at += 4 + bytes;
        }
    }
    if (seen != properties)
        CANON_FAULT("dialog %u says %u properties and has %u", d->number, properties, seen);
}
/* Looks the number up in the one table that Canon knows. With an unknown number the dialog is empty, and Canon says nothing */
struct canon_dialog *canon_dialog_from_table(uint32_t number)
{
    struct canon_dialog *const d = canon_new_dialog(number);
    const uint32_t table = ram[CANON_DIALOG_TABLE / 4];
    if (!table || !number || number > canon_read(table))
        CANON_FAULT("no description for dialog %u", number);
    else
        read_form(d, table + canon_read(table + 4 * number));
    return d;
}

static uint32_t form_property(const struct canon_item *item, uint32_t property)
{
    uint32_t at = item->form + 16;
    for (uint32_t p = item->form ? canon_read(item->form) >> 16 : 0; p; p--)
    {
        if ((canon_read(at) >> 8 & 0xFF) == property)
            return at + 4;
        at += 4 + (canon_read(at) >> 24);
    }
    return 0;
}
uint32_t canon_form_value(const struct canon_item *item, uint32_t property, uint32_t none)
{
    const uint32_t at = form_property(item, property);
    return at ? canon_read(at) : none;
}
const char *canon_word(const struct canon_item *item)
{
    const uint32_t at = item->kind == 14 ? form_property(item, 0x09) : 0;
    return at && (canon_read(at - 4) >> 16 & 0xFF) == 2 ? (const char *)(uintptr_t)at : "";
}

void canon_draw(uint32_t dialog)
{
    struct canon_dialog *const d = canon_living(dialog, "draw");
    if (d)
        d->drawn++;
}

/* ---- timers, and dialogs over the live picture ---- */

static struct { live_dialog_call run, cancelled; uint32_t request; } timers[30];
static uint32_t timers_many;
static uint32_t count_timers(uint32_t queue, uint32_t *messages)
{
    if (queue != QUEUE)
        CANON_FAULT("counts the queue %x", queue);
    if (canon_refuses(&canon.count))
    {
        *messages = 20;             /* a number that would be fine */
        return canon.count.answer;
    }
    *messages = canon.spare - timers_many;
    return 0;
}
static uint32_t timer(uint32_t ms, live_dialog_call run, live_dialog_call cancelled, uint32_t request)
{
    if (canon_refuses(&canon.timer))
        return canon.timer.answer;
    if (timers_many >= canon.spare || timers_many >= 30 || !ms || ms > 1000)
    {
        CANON_FAULT("no timer is free");
        return 1;
    }
    timers[timers_many].run = run;
    timers[timers_many].cancelled = cancelled;
    timers[timers_many++].request = request;
    return 0x24;                    /* a good one is even and not 0 */
}
static uint32_t all_timers(uint32_t cancel)
{
    const uint32_t many = timers_many;
    for (uint32_t i = 0; i < many; i++)
        (cancel ? timers[i].cancelled : timers[i].run)(0, timers[i].request);
    memmove(timers, timers + many, (timers_many - many) * sizeof(timers[0]));
    timers_many -= many;
    return many;
}
uint32_t canon_timers(void) { return all_timers(0); }
uint32_t canon_timers_cancel(void) { return all_timers(1); }
uint32_t canon_timers_wait(void) { return timers_many; }

static uint32_t create(uint32_t zero, uint32_t zero2, live_dialog_handler event, uint32_t number, uint32_t context)
{
    if (canon_refuses(&canon.create))
        return canon.create.answer;
    if (zero || zero2 || context)
        CANON_FAULT("create %u %u %u", zero, zero2, context);
    struct canon_dialog *const d = canon_dialog_from_table(number);
    d->event = event;
    ram[(d->address + 0x54) / 4] = (uint32_t)(uintptr_t)event;
    return d->address;
}
static void pass_keys(uint32_t dialog, uint32_t zero) { struct canon_dialog *const d = canon_living(dialog, "keys"); if (d) d->passes_keys = !zero; }
static void place(uint32_t dialog, uint32_t display) { struct canon_dialog *const d = canon_living(dialog, "place"); if (d) d->display = display; }
static void show(uint32_t dialog) { struct canon_dialog *const d = canon_living(dialog, "show"); if (d) d->shown = 1; }
static void destroy(uint32_t dialog)
{
    if (canon_living(dialog, "delete"))
        ram[dialog / 4] = 0;        /* number and function stay there, as on the camera */
}
void canon_delete(uint32_t dialog) { ram[dialog / 4] = 0; }

const struct live_dialog_api cine_live_dialog_api =
    { canon_read, canon_write, count_timers, timer, create, pass_keys, place, show, canon_draw, destroy };

void canon_begin(void)
{
    const uint32_t table = ram[CANON_DIALOG_TABLE / 4];     /* our table stays: it is made once in the life of the program */
    memset(&canon, 0, sizeof(canon));
    memset(ram, 0, sizeof(ram));
    memset(dialogs, 0, sizeof(dialogs));
    timers_many = 0;
    write_rom();
    canon.known = canon.movie = canon.touch = 1;
    canon.spare = 20;
    ram[CANON_DIALOG_TABLE / 4] = table ? table : CANON_DIALOGS;
    ram[CINE_DIALOG_TAG / 4] = TAG;
    ram[CANON_GUI_TIMERS / 4] = QUEUE;
    ram[CANON_LIVE_VIEW_DIALOG / 4] = 0x1234;
    ram[CINE_CANON_SETTINGS / 4] = SETTINGS_AT;
    ram[CANON_INFO_PAGES / 4] = ram[CANON_INFO_PAGES / 4 + 1] = 1;      /* INFO page 0 has displays */
    ram[CANON_MENU_COLOURS / 4] = 1;
}
