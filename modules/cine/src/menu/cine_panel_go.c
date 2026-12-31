/* Only calculation: no hardware, nothing of Canon's is read or called.
 * The way through the panel (cine_panel.h). The caller makes the change after a choice. */
#include "cine_panel.h"
#include "cine_menu_settings.h"

/* Keeps the focus in sight, and the last screen full, also when a line went away */
void cine_video_panel_focus_fit(struct cine_panel_way *w)
{
    const uint32_t count = cine_video_panel_count(w->now), last = count > CINE_PANEL_LINES ? count - CINE_PANEL_LINES : 0u;
    uint32_t first = w->now.first, focus = w->now.focus;
    if (w->now.note > count)
        w->now.note = 0u;
    if (!count)
        focus = CINE_PANEL_HEAD;
    if (focus != CINE_PANEL_HEAD) {
        if (focus >= count)
            focus = count - 1u;
        if (first > focus)
            first = focus;
        if (focus >= first + CINE_PANEL_LINES)
            first = focus + 1u - CINE_PANEL_LINES;
    }
    w->now.focus = focus;
    w->now.first = first > last ? last : first;
}

/* A list or a page back; on the first page nothing */
static uint32_t go_back(struct cine_panel_way *w)
{
    if (w->now.list) {
        w->now.focus = w->now.list - 1u;
        w->now.list = 0u;
    } else if (w->depth) {
        --w->depth;
        w->now.page = w->before[w->depth].page;
        w->now.focus = w->before[w->depth].focus;
    } else {
        return CINE_PANEL_GOES_ON;
    }
    w->now.first = 0u;
    cine_video_panel_focus_fit(w);
    return CINE_PANEL_GOES_ON;
}

/* Goes to another page, with the first row in focus, and keeps the way back. A page deeper than CINE_PANEL_DEPTH is not opened. */
static void enter_page(struct cine_panel_way *w, uint32_t page)
{
    if (w->depth >= CINE_PANEL_DEPTH)
        return;
    w->before[w->depth].page = (uint8_t)w->now.page;
    w->before[w->depth].focus = (uint8_t)w->now.focus;
    ++w->depth;
    w->now.page = page;
    w->now.first = w->now.focus = 0u;
}

/* Chooses a setting in the panel. Up to three values: the next one is taken at once. More: the list opens, with the focus on the value in use.
 * Returns CINE_PANEL_CHOOSES with "setting" and "value", or CINE_PANEL_GOES_ON. */
static uint32_t press_setting(struct cine_panel_way *w, uint32_t setting)
{
    const uint32_t count = cine_setting_allowed_count(setting), chosen = cine_setting_read(setting);
    if (count > 3u) {
        w->now.list = w->now.focus + 1u;
        w->now.focus = chosen;
        w->now.first = 0u;
        cine_video_panel_focus_fit(w);
        return CINE_PANEL_GOES_ON;
    }
    w->setting = setting;
    w->value = chosen + 1u < count ? chosen + 1u : 0u;
    return CINE_PANEL_CHOOSES;
}

/* Does what SET does on the line with the focus: Back or the X, a value, a page, a setting, or the reason of a gray row.
 * Returns what is left to do for the caller: enum cine_panel_does. */
uint32_t cine_video_panel_focus_press(struct cine_panel_way *w)
{
    w->now.note = 0u;
    cine_video_panel_focus_fit(w);
    const uint32_t list = w->now.list, focus = w->now.focus;
    if (focus == CINE_PANEL_HEAD)
        return list || w->depth ? go_back(w) : CINE_PANEL_CLOSES;
    const struct cine_row *const row = cine_video_panel_row(w->now.page, list ? list - 1u : focus);
    if (!row)
        return CINE_PANEL_GOES_ON;
    const uint32_t setting = cine_video_panel_setting(row);
    if (list)
        (void)go_back(w);
    if (cine_video_panel_reason(row)) {
        w->now.note = w->now.focus + 1u;
        return CINE_PANEL_GOES_ON;
    }
    if (list) {
        w->setting = setting;
        w->value = focus;
        return CINE_PANEL_CHOOSES;
    }
    if (row->setting == CINE_RESETS)
        return CINE_PANEL_RESETS;
    if (row->setting == CINE_NUMBER)
        return CINE_PANEL_OPENS_LINE;
    if (setting != CINE_NOTHING)
        return press_setting(w, setting);
    enter_page(w, row->setting - CINE_OPENS);
    return CINE_PANEL_GOES_ON;
}

/* Moves the focus one line down or up. After the last line comes the head with Back or the X, and after it the first line again. */
void cine_video_panel_focus_move(struct cine_panel_way *w, uint32_t down)
{
    const uint32_t count = cine_video_panel_count(w->now), focus = w->now.focus;
    w->now.note = 0u;
    if (focus == CINE_PANEL_HEAD)
        w->now.focus = down || !count ? 0u : count - 1u;
    else if (down)
        w->now.focus = focus + 1u < count ? focus + 1u : CINE_PANEL_HEAD;
    else
        w->now.focus = focus ? focus - 1u : CINE_PANEL_HEAD;
    cine_video_panel_focus_fit(w);
}

/* An arrow turns a whole screen. At an end some lines can be the same as before */
static void turn_screen(struct cine_panel_way *w, uint32_t down)
{
    const uint32_t count = cine_video_panel_count(w->now), first = w->now.first;
    if (count <= CINE_PANEL_LINES)
        return;
    const uint32_t last = count - CINE_PANEL_LINES, to = down ? first + CINE_PANEL_LINES : first > CINE_PANEL_LINES ? first - CINE_PANEL_LINES : 0u;
    w->now.first = w->now.focus = to > last ? last : to;
}

/* Does what a finger on the panel does: the X, Back, an arrow, or a line, which is then chosen as with SET. at: what is there, from
 * cine_video_panel_hit_test(). Returns enum cine_panel_does. */
uint32_t cine_video_panel_place_tap(struct cine_panel_way *w, uint32_t at)
{
    w->now.note = 0u;
    if (at == CINE_PANEL_CLOSE)
        return CINE_PANEL_CLOSES;
    if (at == CINE_PANEL_BACK)
        return go_back(w);
    if (at == CINE_PANEL_UP || at == CINE_PANEL_DOWN)
        turn_screen(w, at == CINE_PANEL_DOWN);
    if (at >= CINE_PANEL_LINE && at < CINE_PANEL_LINE + CINE_PANEL_LINES) {
        const uint32_t line = w->now.first + at - CINE_PANEL_LINE;
        if (line < cine_video_panel_count(w->now)) {
            w->now.focus = line;
            return cine_video_panel_focus_press(w);
        }
    }
    return CINE_PANEL_GOES_ON;
}
