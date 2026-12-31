/* Only the private pickbox_draw prints the choices. Give it a screen and collect each line it prints. */
#include "dryos.h"
#include "bmp.h"
#include "menu.h"
#include "tasks.h"
#include <stdarg.h>
#include <stdio.h>
#include "../../../../src/menu.c"

struct font font_large;
int bmp_color_scheme, y_times_BMPPITCH_cache[BMP_H_PLUS - BMP_H_MINUS];

uint8_t *bmp_vram(void)
{
    static uint8_t screen[BMP_VRAM_SIZE + 0x10000];
    return screen + 0x8000;
}

void bmp_fill(uint8_t color, int x, int y, int w, int h) {}

extern void record_line(const char *text);

int bmp_printf(uint32_t font, int x, int y, const char *format, ...)
{
    char line[60];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    record_line(line);
    return 0;
}

void show_choices(const char *first, const char *second, const char *third)
{
    static int value = 1;
    struct menu_entry entry = {
        .name = "Lines", .priv = &value, .max = 2,
        .choices = CHOICES(first, second, third)
    };
    pickbox_draw(&entry, 400, 100);
}
