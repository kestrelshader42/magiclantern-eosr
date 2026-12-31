/* See fake_cine_page.h */
#include "dryos.h"
#include "bmp.h"
#include "menu.h"
#include "module.h"
#include "config.h"
#include "zebra.h"
#include "fake_magic_lantern.h"
#include "fake_cine_page.h"

_Static_assert((int)SAYS_WHEN == (int)MENU_WARN_INFO && (int)SAYS_ADVICE == (int)MENU_WARN_ADVICE, "as in menu.h");
_Static_assert((int)SAYS_NO_EFFECT == (int)MENU_WARN_NOT_WORKING, "as in menu.h");
_Static_assert(ROOM_FOR_NAME == MENU_MAX_NAME_LEN && ROOM_FOR_VALUE == MENU_MAX_VALUE_LEN && ROOM_FOR_WARNING == MENU_MAX_WARNING_LEN, "as in menu.h");
const int color_of_nothing = COLOR_EMPTY, color_of_first_range = COLOR_FALSE;

static struct page_row facts(const struct menu_entry *from, const char *below)
{
    const int is_setting = !from->children && from->icon_type != IT_ACTION;
    return (struct page_row){
        .below = below, .name = from->name, .help = from->help,
        .kind = from->children ? ROW_SUBMENU : is_setting ? ROW_SETTING : ROW_ACTION,
        .min = from->min, .max = from->max, .has_words = from->choices != 0,
        .value = is_setting ? from->priv : 0, .does_something = from->select != 0,
    };
}

/* Counts "number" down on its way: a row, then the rows below it, then the next one */
static int find(const struct menu_entry *rows, int count, const char *below, uint32_t *number, struct page_row *row)
{
    for (int i = 0; count ? i < count : !MENU_IS_EOL(&rows[i]); i++)
    {
        if (!(*number)--)
        {
            *row = facts(&rows[i], below);
            return 1;
        }
        if (rows[i].children && find(rows[i].children, 0, rows[i].name, number, row))
            return 1;
    }
    return 0;
}

int page_row_at(uint32_t number, struct page_row *row)
{
    return find(ml_pages[0].rows, ml_pages[0].count, "", &number, row);
}

void page_row_press(const char *below, const char *name, int delta)
{
    struct menu_entry *const row = ml_row(below ? ml_row(0, below) : 0, name);
    row->select(row->priv, delta);
}

struct own_tools own_tools(void)
{
    const struct overlay_takeover *const now = &overlay_takeover;
    return (struct own_tools){ now->waveform, now->waveform_size, now->vectorscope, now->vectorscope_gain, now->histogram, now->false_color };
}

extern module_config_t __module_config_cine[];
int saved_setting_at(uint32_t number, struct saved_setting *saved)
{
    for (const module_config_t *c = __module_config_cine; c->name; c++)
        if (!number--)
        {
            *saved = (struct saved_setting){ c->ref->name, c->ref->value, c->ref->default_value };
            return 1;
        }
    return 0;
}
