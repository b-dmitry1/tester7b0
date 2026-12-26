#ifndef LOADER_DISPLAY_H
#define LOADER_DISPLAY_H

#include <stdint.h>
#include "loader_api.h"

extern const uint8_t font8x8[FONT8X8_COUNT * FONT8X8_HEIGHT];

void display_init(void);
void screen_clear(uint8_t color);
void screen_pixel(int x, int y, uint8_t color);
void screen_line(int x0, int y0, int x1, int y1, uint8_t color);
void screen_fill_rect(int x, int y, int width, int height, uint8_t color);
void screen_text(int x, int y, const char *text, uint8_t color);
void screen_set_color(uint8_t index, uint8_t r, uint8_t g, uint8_t b);
void screen_set_default_palette(void);

#endif
