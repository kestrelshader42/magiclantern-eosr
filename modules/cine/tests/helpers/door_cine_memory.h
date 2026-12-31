/* The memory check and its log use the test camera for the clock, screen, memory and build names. */
#ifndef CINE_DOOR_CINE_MEMORY_H
#define CINE_DOOR_CINE_MEMORY_H

#include "fake_ml_headers.h"
#include "dryos.h"
#include "menu.h"
#include "property.h"
#include "version.h"
#include "cine_ml.h"
#include "cine_waveform.h"

extern char camera_name[], firmware[];
#undef CINE_CAMERA
#undef CINE_FIRMWARE
#define CINE_CAMERA camera_name
#define CINE_FIRMWARE firmware

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

int camera_time_ms(void);
void camera_sleep(int ms);
int camera_shows_own_menu(void);
int camera_gui_mode(int playback, int menu);
int camera_is_recording(void);
const volatile uint32_t *camera_read_block(uint32_t address);

#define get_ms_clock camera_time_ms
#define msleep camera_sleep
#define gui_menu_shown camera_shows_own_menu
#undef GUIMODE_PLAY
#define GUIMODE_PLAY CINE_GUI_PLAYBACK
#undef GUIMODE_MENU
#define GUIMODE_MENU 0x2003
#undef CURRENT_GUI_MODE
#define CURRENT_GUI_MODE camera_gui_mode(GUIMODE_PLAY, GUIMODE_MENU)
#undef lv
#define lv (!CURRENT_GUI_MODE)
#undef RECORDING
#define RECORDING camera_is_recording()
#define CINE_MEMORY_AT camera_read_block

#endif
