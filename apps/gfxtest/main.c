#include <stdint.h>
#include "loader_api.h"

#define COL_BLACK   0x00
#define COL_WHITE   0x3F
#define COL_RED     0x30
#define COL_GREEN   0x0C
#define COL_BLUE    0x03
#define COL_YELLOW  0x3C
#define COL_CYAN    0x0F
#define COL_MAGENTA 0x33

static void draw_test_screen(void)
{
	LOADER->screen_clear(COL_BLACK);
	LOADER->screen_text(8, 4, "GFX TEST - press any UART key to exit", COL_WHITE);

	// Palette bars: 64 unique colors (4x4x4)
	for (int i = 0; i < 64; i++)
		LOADER->screen_fill_rect(16 + i * 12, 24, 12, 32, (uint8_t)i);
	LOADER->screen_text(8, 60, "palette 0..63 (4x4x4)", COL_WHITE);

	// Lines
	LOADER->screen_line(20, 84, 780, 84, COL_RED);
	LOADER->screen_line(20, 92, 780, 92, COL_GREEN);
	LOADER->screen_line(20, 100, 780, 100, COL_BLUE);
	LOADER->screen_line(20, 120, 780, 260, COL_YELLOW);
	LOADER->screen_line(780, 120, 20, 260, COL_CYAN);
	LOADER->screen_line(400, 112, 400, 270, COL_MAGENTA);

	// Filled rectangles, including clipped ones
	LOADER->screen_fill_rect(40, 150, 150, 70, COL_RED);
	LOADER->screen_fill_rect(210, 150, 150, 70, COL_GREEN);
	LOADER->screen_fill_rect(380, 150, 150, 70, COL_BLUE);
	LOADER->screen_fill_rect(-20, 230, 80, 40, COL_YELLOW);
	LOADER->screen_fill_rect(760, 230, 80, 40, COL_CYAN);

	// Pixels
	for (int i = 0; i < 32; i++)
		LOADER->screen_pixel(560 + i * 6, 190, COL_WHITE);

	// Text
	LOADER->screen_text(8, 280, "ABCDEFGHIJKLMNOPQRSTUVWXYZ", COL_WHITE);
	LOADER->screen_text(8, 290, "abcdefghijklmnopqrstuvwxyz 0123456789", COL_WHITE);
	LOADER->screen_text(8, 300, "!@#$%^&*()_+-=[]{};:'\",.<>/?\\|", COL_WHITE);

	// Extended characters 128..255
	for (int ch = 128; ch < 256; ch++)
	{
		int idx = ch - 128;
		char s[2] = { (char)ch, 0 };
		LOADER->screen_text(8 + (idx % 32) * 24, 320 + (idx / 32) * 12, s, COL_WHITE);
	}
}

int main(int argc, char **argv)
{
	multitouch_t mt;
	uint8_t id[4] = { 0, 0, 0, 0 };
	uint8_t cfg[7] = { 0, 0, 0, 0, 0, 0, 0 };
	uint8_t raw_status = 0;
	int last_count = -1;
	int last_status = -1;
	int last_int = -1;
	int probe_ok, id_ok, cfg_ok, status_ok;
	uint16_t last_x[2] = { 0, 0 };
	uint16_t last_y[2] = { 0, 0 };

	(void)argc;
	(void)argv;

	if (LOADER->version < APP_API_VERSION)
	{
		LOADER->printf("Loader API is too old\n");
		return 1;
	}

	draw_test_screen();

	LOADER->gt911_reset();
	probe_ok = LOADER->gt911_probe();
	id_ok = LOADER->gt911_read_regs(0x8140, id, 4);
	cfg_ok = LOADER->gt911_read_regs(0x8047, cfg, 7);

	for (;;)
	{
		int changed = 0;
		int int_level;
		char line[64];

		status_ok = LOADER->gt911_read_regs(0x814E, &raw_status, 1);
		int_level = LOADER->pin_get(PC0) ? 1 : 0;

		LOADER->gt911_get_multitouch(&mt);

		if (mt.count != last_count)
			changed = 1;
		if (raw_status != (uint8_t)last_status)
			changed = 1;
		if (int_level != last_int)
			changed = 1;

		for (int i = 0; i < mt.count && i < 2; i++)
		{
			if (mt.points[i].x != last_x[i] || mt.points[i].y != last_y[i])
				changed = 1;
		}

		if (changed)
		{
			LOADER->screen_fill_rect(0, 388, SCREEN_WIDTH, 92, COL_BLACK);

			LOADER->snprintf(line, sizeof(line), "GT911: %s  INT: %d  STAT: %s%02X",
								probe_ok ? "OK" : "FAIL",
								int_level,
								status_ok ? "0x" : "err ",
								(unsigned)raw_status);
			LOADER->screen_text(8, 392, line, probe_ok ? COL_GREEN : COL_RED);

			LOADER->snprintf(line, sizeof(line), "ID:  %s%02X %02X %02X %02X",
								id_ok ? "" : "err ",
								(unsigned)id[0], (unsigned)id[1],
								(unsigned)id[2], (unsigned)id[3]);
			LOADER->screen_text(8, 404, line, COL_WHITE);

			LOADER->snprintf(line, sizeof(line), "CFG: %s%02X %02X %02X %02X %02X %02X %02X",
								cfg_ok ? "" : "err ",
								(unsigned)cfg[0], (unsigned)cfg[1],
								(unsigned)cfg[2], (unsigned)cfg[3],
								(unsigned)cfg[4], (unsigned)cfg[5],
								(unsigned)cfg[6]);
			LOADER->screen_text(8, 416, line, COL_WHITE);

			if (mt.count == 0)
			{
				LOADER->screen_text(8, 428, "Touch: none", COL_WHITE);
			}
			else
			{
				for (int i = 0; i < mt.count && i < 2; i++)
				{
					LOADER->snprintf(line, sizeof(line), "Touch %d: id=%u x=%u y=%u",
										i + 1,
										(unsigned)mt.points[i].id,
										(unsigned)mt.points[i].x,
										(unsigned)mt.points[i].y);
					LOADER->screen_text(8, 428 + i * 12, line, COL_WHITE);
				}
			}

			for (int i = 0; i < mt.count && i < 2; i++)
			{
				int x = (int)mt.points[i].x;
				int y = (int)mt.points[i].y;
				LOADER->screen_fill_rect(x - 4, y - 4, 9, 9, COL_WHITE);
			}

			last_count = mt.count;
			last_status = (int)raw_status;
			last_int = int_level;
			for (int i = 0; i < 2; i++)
			{
				last_x[i] = (i < mt.count) ? mt.points[i].x : 0;
				last_y[i] = (i < mt.count) ? mt.points[i].y : 0;
			}
		}

		if (LOADER->console_getc() >= 0)
			return 0;

		LOADER->task_delay_ms(30);
	}
}
