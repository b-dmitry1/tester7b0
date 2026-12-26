#include "loader_api.h"
#include "display.h"

static inline void fb_put(int x, int y, uint8_t color)
{
	if ((unsigned int)x < (unsigned int)SCREEN_WIDTH &&
		(unsigned int)y < (unsigned int)SCREEN_HEIGHT)
	{
		((volatile uint8_t *)SCREEN_FB_ADDR)[(uint32_t)y * SCREEN_WIDTH + (uint32_t)x] = color;
	}
}

void screen_set_color(uint8_t index, uint8_t r, uint8_t g, uint8_t b)
{
	uint32_t d = 0;

	if (r & 0x55) d |= 1UL << 15;
	if (r & 0xAA) d |= 1UL << 2;
	if (g & 0x55) d |= 1UL << 18;
	if (g & 0xAA) d |= 1UL << 0;
	if (b & 0x55) d |= 1UL << 8;
	if (b & 0xAA) d |= 1UL << 9;

	LTDC_Layer1->CLUTWR = ((uint32_t)index << 24) | d;
}

void screen_set_default_palette(void)
{
	for (int i = 0; i < 256; i++)
		screen_set_color((uint8_t)i,
			(uint8_t)((i >> 4) & 3),
			(uint8_t)((i >> 2) & 3),
			(uint8_t)(i & 3));
}

void display_init(void)
{
	// MPU: framebuffer + AXI tail are non-cacheable.
	mpu_config_region(0, SCREEN_FB_ADDR, MPU_SIZE_128KB, MPU_MEM_NOCACHE, MPU_EXEC_NEVER);
	mpu_config_region(1, SCREEN_FB_ADDR + 128UL * 1024UL, MPU_SIZE_256KB, MPU_MEM_NOCACHE, MPU_EXEC_NEVER);
	mpu_enable();

	// TFT pins (AF14).
	pin_conf(PA1,  14, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_VERYHIGH); // R2
	pin_conf(PE4,  14, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_VERYHIGH); // B0
	pin_conf(PE5,  14, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_VERYHIGH); // G0
	pin_conf(PE6,  14, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_VERYHIGH); // G1
	pin_conf(PD6,  14, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_VERYHIGH); // B2
	pin_conf(PD3,  14, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_VERYHIGH); // G7
	pin_conf(PC6,  14, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_VERYHIGH); // HSYNC
	pin_conf(PA4,  14, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_VERYHIGH); // VSYNC
	pin_conf(PC5,  14, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_VERYHIGH); // DE
	pin_conf(PE14, 14, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_VERYHIGH); // DCLK

	ltdc_init(&vga800x480x8, SCREEN_FB_ADDR);
	screen_set_default_palette();
}

void screen_pixel(int x, int y, uint8_t color)
{
	fb_put(x, y, color);
}

void screen_clear(uint8_t color)
{
	volatile uint32_t *p = (volatile uint32_t *)SCREEN_FB_ADDR;
	uint32_t v = (uint32_t)color * 0x01010101UL;
	uint32_t count = SCREEN_FB_SIZE / 4U;

	while (count--)
		*p++ = v;
}

void screen_fill_rect(int x, int y, int width, int height, uint8_t color)
{
	int x0 = x;
	int y0 = y;
	int x1 = x + width;
	int y1 = y + height;

	if (width <= 0 || height <= 0)
		return;

	if (x0 < 0) x0 = 0;
	if (y0 < 0) y0 = 0;
	if (x1 > SCREEN_WIDTH) x1 = SCREEN_WIDTH;
	if (y1 > SCREEN_HEIGHT) y1 = SCREEN_HEIGHT;
	if (x0 >= x1 || y0 >= y1)
		return;

	for (int yy = y0; yy < y1; yy++)
	{
		volatile uint8_t *p = (volatile uint8_t *)SCREEN_FB_ADDR + (uint32_t)yy * SCREEN_WIDTH + x0;
		for (int xx = x0; xx < x1; xx++)
			*p++ = color;
	}
}

void screen_line(int x0, int y0, int x1, int y1, uint8_t color)
{
	int dx = x1 - x0;
	int dy = y1 - y0;
	int sx = (dx >= 0) ? 1 : -1;
	int sy = (dy >= 0) ? 1 : -1;
	int err;

	if (dx < 0) dx = -dx;
	if (dy < 0) dy = -dy;
	err = dx - dy;

	for (;;)
	{
		int e2;

		fb_put(x0, y0, color);
		if (x0 == x1 && y0 == y1)
			break;

		e2 = 2 * err;
		if (e2 > -dy)
		{
			err -= dy;
			x0 += sx;
		}
		if (e2 < dx)
		{
			err += dx;
			y0 += sy;
		}
	}
}

void screen_text(int x, int y, const char *text, uint8_t color)
{
	int start_x = x;

	if (!text)
		return;

	while (*text)
	{
		unsigned char ch = (unsigned char)*text++;
		const uint8_t *glyph;
		int row, col;

		if (ch == '\n')
		{
			x = start_x;
			y += FONT8X8_HEIGHT;
			continue;
		}
		if (ch == '\r')
			continue;
		if (ch < FONT8X8_FIRST_CHAR)
			ch = '.';

		glyph = &font8x8[(ch - FONT8X8_FIRST_CHAR) * FONT8X8_HEIGHT];
		for (row = 0; row < FONT8X8_HEIGHT; row++)
		{
			uint8_t d = glyph[row];
			for (col = 0; col < FONT8X8_WIDTH; col++)
			{
				if (d & 0x80)
					fb_put(x + col, y + row, color);
				d <<= 1;
			}
		}
		x += FONT8X8_WIDTH;
	}
}
