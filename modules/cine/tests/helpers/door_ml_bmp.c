/* The display's YCbCr colors are private to Cine. Read one to compare it with the key drawn by Magic Lantern. */
#include "dryos.h"
#include "bmp.h"
#include "menu.h"
#include "tasks.h"
#include <stdarg.h>
#include <stdio.h>
#include "../../../../src/bmp.c"
#include "../../src/overlays/cine_level_ranges_driver.c"

int key_ends_palette(void) { return COLOR_FALSE + CINE_FALSE_RANGES == RGB_LUT_SIZE; }
uint32_t key_color(int range) { return indexed2rgb(COLOR_FALSE + range); }
uint32_t recording_frame_color(void) { return indexed2rgb(COLOR_REC_FRAME); }
uint32_t first_missing_color(void) { return indexed2rgb(RGB_LUT_SIZE); }

void picture_color(int range, int *y, int *cb, int *cr)
{
    *y = colours[range][0];
    *cb = colours[range][1];
    *cr = colours[range][2];
}
