/* See fake_magic_lantern.h. Nothing here says yes to something that the camera refuses: what can fail there can be told to fail here */
#include <stdarg.h>
#include <stdio.h>
#include "bmp.h"
#include "config.h"
#include "property.h"
#include "lens.h"
#include "zebra.h"
#include "cine_ml.h"
#include "fake_magic_lantern.h"

struct ml ml;
struct ml_wants ml_wants;
volatile uint32_t pc_display;
volatile int pc_gui_mode;
int lv, __recording, __recording_custom;
struct font font_dynamic[MAX_DYN_FONTS + 1];
const char build_version[] = "test", build_id[] = "0";
int config_dirty;
struct overlay_takeover overlay_takeover;
/* The first rows of the page Overlay, as in zebra.c and vectorscope.c */
struct menu_entry zebra_menus[] = {
    { .name = "Zebras", .next = &zebra_menus[1] }, { .name = "False color", .next = &zebra_menus[2] }, { .name = "Histogram", .next = &zebra_menus[3] },
    { .name = "Waveform", .next = &zebra_menus[4] }, { .name = "Vectorscope" },
};
int ml_row_hidden(const char *name)
{
    for (const struct menu_entry *row = zebra_menus; row; row = row->next)
        if (!strcmp(row->name, name))
            return row->shidden;
    return -1;
}

void ml_begin(void)
{
    memset(&ml, 0, sizeof(ml));
    memset(&ml_wants, 0, sizeof(ml_wants));
    memset(&overlay_takeover, 0xFF, sizeof(overlay_takeover));      /* -1: the user's settings count */
    ml_wants.hooks = 1;
    ml.clock = 1000;
    ml.movie = ml.idle = ml.global_draw = 1;
    lv = 1;
    __recording = __recording_custom = 0;
    pc_display = 0;
    pc_gui_mode = 0;
}

int get_ms_clock(void) { return ml.clock; }
void msleep(int ms)
{
    ml.clock += ms;
    if (ml.slept)
        ml.slept();
}
bool is_movie_mode(void) { return ml.movie; }
int streq(const char *a, const char *b) { return !strcmp(a, b); }
int gui_menu_shown(void) { return ml.menu_open; }

/* Static storage keeps the address small enough for a module's 32-bit callback argument. */
struct event *ml_event(int type, int code)
{
    static struct event event;
    event = (struct event){ .type = type, .param = code };
    return &event;
}
int *ml_event_code(struct event *event) { return &event->param; }
int ml_event_type(const struct event *event) { return event->type; }
void *ml_event_object(const struct event *event) { return event->obj; }
int ml_event_argument(const struct event *event) { return event->arg; }

void gui_stop_menu(void) { ml.menus_closed++; ml.menu_open = 0; }
int liveview_display_idle(void) { return ml.idle; }
int get_global_draw_setting(void) { return ml.global_draw; }
void redraw(void) { ml.redraws++; }
void menu_open_submenu(void) { }

/* As the real one in menu.c, for steps of 1 */
void menu_numeric_toggle(int *value, int delta, int min, int max)
{
    const int next = *value + delta;
    *value = next < min ? max : next > max ? min : next;
}

char ml_log[240];       /* the last line for DEBUG.LOG */
void cine_log_write(const char *format, ...)
{
    va_list ap;
    va_start(ap, format);
    vsnprintf(ml_log, sizeof(ml_log), format, ap);
    va_end(ap);
}

void NotifyBox(int ms, char *format, ...)
{
    va_list ap;
    (void)ms;
    va_start(ap, format);
    vsnprintf(ml.box, sizeof(ml.box), format, ap);
    va_end(ap);
    ml.boxes++;
}

int bmp_printf(uint32_t font, int x, int y, const char *format, ...)
{
    va_list ap;
    (void)font; (void)x;
    memmove(ml.printed[1], ml.printed[0], sizeof(ml.printed) - sizeof(ml.printed[0]));
    va_start(ap, format);
    vsnprintf(ml.printed[0], sizeof(ml.printed[0]), format, ap);
    va_end(ap);
    ml.print_y = y;
    ml.prints++;
    return 0;
}

void bmp_fill(uint8_t colour, int x, int y, int w, int h)
{
    (void)y; (void)w; (void)h;
    ml.fill_colour = colour;
    ml.fill_x = x;
    ml.fills++;
}

/* ---- the camera's side ----
 * The headers of these functions are left out on purpose: so this file is the same while the page grows from commit to commit. */

struct cine_marker_settings;
void cine_waveform_want(uint32_t level, uint32_t choice, uint32_t no_histogram);
void cine_false_color_want(uint32_t show, uint32_t levels);
void cine_markers_want(const struct cine_marker_settings *settings);
void cine_menu_want(uint32_t entry, uint32_t row);
uint32_t cine_waveform_status(void), cine_false_color_status(void), cine_markers_status(void), cine_menu_status(void), cine_menu_is_hooked(void);
void cine_quick_menu_open(void);

void cine_waveform_want(uint32_t level, uint32_t choice, uint32_t no_histogram)
{
    ml_wants.level = level;
    ml_wants.choice = choice;
    ml_wants.no_histogram = no_histogram;
    ml_wants.times++;
}
void cine_false_color_want(uint32_t show, uint32_t levels) { ml_wants.colours = show; ml_wants.levels = levels; }
void cine_markers_want(const struct cine_marker_settings *settings) { ml_wants.markers = settings; }
void cine_menu_want(uint32_t entry, uint32_t row) { ml_wants.entry = entry; ml_wants.row = row; }
uint32_t cine_waveform_status(void) { return ml_wants.status; }
uint32_t cine_false_color_status(void) { return ml_wants.colours_status; }
uint32_t cine_markers_status(void) { return ml_wants.markers_status; }
uint32_t cine_menu_status(void) { return ml_wants.menu_status; }
uint32_t cine_menu_is_hooked(void) { return ml_wants.hooks; }
/* The real ones, when a test has them: cine_selftest.c, cine_quick_menu.c */
int cine_testkit_running __attribute__((weak));
/* modules/cine/src/selftest/cine_testkit.c: the row "Memory Check" starts it in a task of its own */
void __attribute__((weak)) cine_memory_check_task(void) { }
void __attribute__((weak)) cine_testkit_request(void *what, int unused) { ml.started = what; ml.starts++; }
void __attribute__((weak)) run_in_separate_task(void *routine, int argument) { ml.started = routine; ml.starts++; }
__attribute__((weak)) void cine_quick_menu_open(void) { ml.menu_presses++; }

/* ---- the menu ---- */

struct ml_page ml_pages[8];
uint32_t ml_pages_many;

void menu_add(const char *name, struct menu_entry *rows, int count)
{
    ml_pages[ml_pages_many++ % 8] = (struct ml_page){ name, rows, count };
}

static struct menu_entry *find(struct menu_entry *rows, int count, const char *name)
{
    for (int i = 0; count ? i < count : !MENU_IS_EOL(&rows[i]); i++)
    {
        if (!strcmp(rows[i].name, name))
            return &rows[i];
        struct menu_entry *const below = rows[i].children ? find(rows[i].children, 0, name) : 0;
        if (below)
            return below;
    }
    return 0;
}

struct menu_entry *ml_row(const struct menu_entry *from, const char *name)
{
    if (from)
        return from->children ? find(from->children, 0, name) : 0;
    struct menu_entry *row = 0;
    for (uint32_t i = 0; i < ml_pages_many && !row; i++)
        row = find(ml_pages[i].rows, ml_pages[i].count, name);
    return row;
}

int ml_cine_row_hidden(const char *name)
{
    const struct menu_entry *row = ml_row(0, name);
    return row ? row->shidden : -1;
}

const char *ml_row_help(const char *name)
{
    const struct menu_entry *row = ml_row(0, name);
    return row ? row->help : 0;
}

/* One line of a help text with a line for each value; a text with one line is for all values */
static void line_of(const char *text, int n, char *out, uint32_t room)
{
    const char *line = text;
    for (; n > 0 && strchr(line, '\n'); n--)
        line = strchr(line, '\n') + 1;
    snprintf(out, room, "%.*s", (int)strcspn(line, "\n"), line);
}

uint32_t ml_row_faults;
void ml_row_look(struct menu_entry *row, struct ml_look *look)
{
    char name[MENU_MAX_NAME_LEN], other[4][MENU_MAX_HELP_LEN];
    struct menu_display_info info = { .name = name, .value = look->value, .short_name = other[0], .short_value = other[1], .help = other[2],
                                      .warning = look->warning, .rinfo = other[3] };
    const int value = row->priv ? *(int *)row->priv : 0;
    memset(look, 0, sizeof(*look));
    if (row->choices && value >= row->min && value <= row->max)
        snprintf(look->value, sizeof(look->value), "%s", row->choices[value - row->min]);
    else
        snprintf(look->value, sizeof(look->value), "%d", value);
    if (row->help)
        line_of(row->help, row->choices ? value - row->min : 0, look->help, sizeof(look->help));
    look->level = 0;
    if (row->update)
    {
        /* a row that is not selected has the same level, but no text; and a warning that weighs more stays */
        row->selected = 0;
        row->update(row, &info);
        const int level = info.warning_level;
        ml_row_faults += look->warning[0] != 0;
        row->selected = 1;
        info.warning_level = MENU_WARN_NOT_WORKING;
        row->update(row, &info);
        ml_row_faults += look->warning[0] != 0;
        info.warning_level = 0;
        row->update(row, &info);
        look->level = info.warning_level;
        ml_row_faults += look->level != level || !look->level != !look->warning[0];
    }
}

static struct menu_entry *row_of(const char *below, const char *name)
{
    struct menu_entry *const row = ml_row(below ? ml_row(0, below) : 0, name);
    if (!row)
        printf("  there is no row \"%s\"\n", name);
    return row;
}
int *ml_value(const char *below, const char *name)
{
    static int none;
    struct menu_entry *const row = row_of(below, name);
    return row && row->priv ? row->priv : &none;
}
const char *ml_warning(const char *below, const char *name)
{
    static struct ml_look look;
    struct menu_entry *const row = row_of(below, name);
    if (!row)
        return "no such row";
    ml_row_look(row, &look);
    return look.level ? look.warning : "";
}

static struct { int *at, first; } settings[400];
static uint32_t settings_many;
static void keep(struct menu_entry *rows, int count)
{
    for (int i = 0; count ? i < count : !MENU_IS_EOL(&rows[i]); i++)
    {
        if (rows[i].priv && rows[i].icon_type != IT_ACTION && settings_many < 400)     /* an action has a function there, not a setting */
        {
            settings[settings_many].at = rows[i].priv;
            settings[settings_many++].first = *(int *)rows[i].priv;
        }
        if (rows[i].children)
            keep(rows[i].children, 0);
    }
}
void ml_keep_settings(void)
{
    for (uint32_t i = 0; i < ml_pages_many; i++)
        keep(ml_pages[i].rows, ml_pages[i].count);
}
void ml_first_settings(void)
{
    for (uint32_t i = 0; i < settings_many; i++)
        *settings[i].at = settings[i].first;
}
