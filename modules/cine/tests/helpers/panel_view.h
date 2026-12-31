// What the tests of the settings as a panel (cine_panel*.c) have in common: which page it shows, and a page Cine that
// is only plain numbers.
#ifndef CINE_PANEL_VIEW_H
#define CINE_PANEL_VIEW_H
#include <gmock/gmock.h>
#include <map>
#include "fake_cine_settings.h"

#define _Static_assert static_assert  // its name in C
extern "C" {
#include "cine_panel.h"
#include "cine_menu.h"

// The page Cine can say of a setting that its tool cannot work now
inline std::map<uint32_t, const char *> refused;
const char *cine_page_why_refused(uint32_t setting) { return refused.count(setting) ? refused[setting] : nullptr; }
}

using PanelView = union cine_panel_view;

// The upper end of a page, or of the list of one of its rows. Rows count from 1 here, as in the view, 0 is no list.
inline PanelView view_of(uint32_t page, uint32_t list = 0)
{
    PanelView view = {CINE_PANEL_WORD};
    view.page = page;
    view.list = list;
    return view;
}

constexpr uint32_t REAR = 0, FINDER = 1;

inline void move_diagram(uint32_t which) { cine_position_choose(which, CINE_PLACE(400u, 200u)); }

#endif
