/* The menu font is C data. Look up Cine by its negative icon number just as the menu does. */
#include "dryos.h"
#include "bmp.h"
#include "menu.h"
#include "tasks.h"
#include <stdarg.h>
#include <stdio.h>
#include "../../../../src/ico.c"

enum { cine_slot = -ICON_ML_CINE - 1 };

int cine_is_last_icon(void) { return cine_slot == NUM_ML_ICONS - 1; }
int cine_character(void) { return menu_icons_body.charmap[cine_slot]; }

int cine_offset_points_to_icon(void)
{
    const uint8_t *start = (const uint8_t *)menu_icons_body.bitmaps;
    const uint8_t *icon = (const uint8_t *)&menu_icons_body.bitmaps[cine_slot];
    return menu_icons_body.offsets[cine_slot] == icon - start;
}

int icon_width(void) { return menu_icons_body.bitmaps[cine_slot].width; }
int icon_height(void) { return menu_icons_body.bitmaps[cine_slot].height; }
int display_width(void) { return menu_icons_body.bitmaps[cine_slot].display_width; }

int icon_pixel(int x, int y)
{
    const uint8_t *bits = menu_icons_body.bitmaps[cine_slot].bitmap;
    return !!(bits[y * 5 + x / 8] & (0x80 >> (x % 8)));
}
