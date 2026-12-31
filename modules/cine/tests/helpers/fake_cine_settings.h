// The settings of the page Cine as plain numbers, for the sources that read and change them without the page itself.
// As on the page, 1 is "on" in a list that begins with "On". All are 0 at the start of a test.
#ifndef CINE_FAKE_CINE_SETTINGS_H
#define CINE_FAKE_CINE_SETTINGS_H
#include <cstdint>
extern "C" {
#include "cine_waveform.h"
#include "cine_markers.h"
#include "cine_menu_settings.h"
}

inline int settings[CINE_SETTINGS];
// The line of Select Line, and what a finger has moved: CINE_OTHER_...
inline int others[CINE_OTHERS];
// For each user marker, and for all markers together behind them
inline int marker_numbers[MARKER_USERS + 1][MARKER_SETTINGS + MARKERS_COMMON];

extern "C" {
int *cine_page_setting_find(uint32_t setting) { return &settings[setting]; }
int *cine_page_extra_setting_find(uint32_t other) { return &others[other]; }
int *cine_page_marker_setting_find(uint32_t user, uint32_t setting) { return &marker_numbers[user][setting]; }
// Its height: lines of the live picture, 0 before the first one
struct cine_waveform_state cine_waveform_state;
}

#endif
