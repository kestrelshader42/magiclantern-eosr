#ifndef _cine_page_h_
#define _cine_page_h_

/* Between cine_page.c, which has the settings of the page Cine and works with them, and cine_page_rows.c, which has its rows. Every other file asks for a
 * setting through cine_menu_settings.h. */

#include <stdint.h>
#include "cine_markers.h"

extern int cine_on_lcd, cine_on_vf, cine_function, cine_opacity;
extern int cine_waveform_size, cine_waveform_left, cine_waveform_type, cine_waveform_gain, cine_waveform_light;
extern int cine_waveform_y, cine_waveform_line, cine_waveform_levels, cine_waveform_scale;
extern int cine_vector_size, cine_vector_left, cine_vector_type, cine_vector_gain, cine_vector_lines, cine_vector_scale;
extern int cine_canons_stays;      /* Canon's own histogram is not hidden */
extern int cine_trace_attack, cine_trace_fade;
extern int cine_false_show, cine_false_levels, cine_false_key, cine_false_photos;
extern int cine_menu_entry_on, cine_menu_colour, cine_quick_bar, cine_quick_hint, cine_quick_button, cine_button_switches, cine_scope_tap;
/* Markers, numbered as in cine_markers.h */
extern int cine_marker[MARKERS_COMMON], cine_user_1[MARKER_SETTINGS], cine_user_2[MARKER_SETTINGS], cine_user_3[MARKER_SETTINGS];

int cine_page_has_marker(void);             /* one of them has a color */
extern const char cine_page_no_marker[];    /* the words when none has */
void cine_page_canon_style_request(void);      /* the Canon-style menu, as soon as Magic Lantern's menu is closed and the live view is back */

#endif
