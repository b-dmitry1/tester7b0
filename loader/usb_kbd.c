#include "FreeRTOS.h"
#include "task.h"
#include "loader_api.h"
#include "usb_hid.h"
#include "usb_kbd.h"

// Internal marker in the HID usage -> XT table: the scancode needs an E0
// prefix. XT set 1 scancodes are 7-bit, so bit 7 is free for this flag.
#define XT_EXT 0x80U

#if (LOADER_KBD_QUEUE_SIZE & (LOADER_KBD_QUEUE_SIZE - 1U)) != 0
#error "LOADER_KBD_QUEUE_SIZE must be a power of two"
#endif
#if LOADER_KBD_QUEUE_SIZE > 255U
#error "LOADER_KBD_QUEUE_SIZE must fit into uint8_t"
#endif

// HID keyboard usage (page 0x07) -> XT set 1 scancode, XT_EXT marks E0.
static const uint8_t hid_to_xt[128] =
{
	[0x04] = 0x1E, // a
	[0x05] = 0x30, // b
	[0x06] = 0x2E, // c
	[0x07] = 0x20, // d
	[0x08] = 0x12, // e
	[0x09] = 0x21, // f
	[0x0A] = 0x22, // g
	[0x0B] = 0x23, // h
	[0x0C] = 0x17, // i
	[0x0D] = 0x24, // j
	[0x0E] = 0x25, // k
	[0x0F] = 0x26, // l
	[0x10] = 0x32, // m
	[0x11] = 0x31, // n
	[0x12] = 0x18, // o
	[0x13] = 0x19, // p
	[0x14] = 0x10, // q
	[0x15] = 0x13, // r
	[0x16] = 0x1F, // s
	[0x17] = 0x14, // t
	[0x18] = 0x16, // u
	[0x19] = 0x2F, // v
	[0x1A] = 0x11, // w
	[0x1B] = 0x2D, // x
	[0x1C] = 0x15, // y
	[0x1D] = 0x2C, // z
	[0x1E] = 0x02, // 1 !
	[0x1F] = 0x03, // 2 @
	[0x20] = 0x04, // 3 #
	[0x21] = 0x05, // 4 $
	[0x22] = 0x06, // 5 %
	[0x23] = 0x07, // 6 ^
	[0x24] = 0x08, // 7 &
	[0x25] = 0x09, // 8 *
	[0x26] = 0x0A, // 9 (
	[0x27] = 0x0B, // 0 )
	[0x28] = 0x1C, // Enter
	[0x29] = 0x01, // Esc
	[0x2A] = 0x0E, // Backspace
	[0x2B] = 0x0F, // Tab
	[0x2C] = 0x39, // Space
	[0x2D] = 0x0C, // - _
	[0x2E] = 0x0D, // = +
	[0x2F] = 0x1A, // [ {
	[0x30] = 0x1B, // ] }
	[0x31] = 0x2B, // \ |
	[0x32] = 0x2B, // Non-US # ~
	[0x33] = 0x27, // ; :
	[0x34] = 0x28, // ' "
	[0x35] = 0x29, // ` ~
	[0x36] = 0x33, // , <
	[0x37] = 0x34, // . >
	[0x38] = 0x35, // / ?
	[0x39] = 0x3A, // Caps Lock
	[0x3A] = 0x3B, // F1
	[0x3B] = 0x3C, // F2
	[0x3C] = 0x3D, // F3
	[0x3D] = 0x3E, // F4
	[0x3E] = 0x3F, // F5
	[0x3F] = 0x40, // F6
	[0x40] = 0x41, // F7
	[0x41] = 0x42, // F8
	[0x42] = 0x43, // F9
	[0x43] = 0x44, // F10
	[0x44] = 0x57, // F11
	[0x45] = 0x58, // F12
	[0x46] = 0x00, // Print Screen (E0 2A E0 37 sequence, not supported)
	[0x47] = 0x46, // Scroll Lock
	[0x48] = 0x00, // Pause (E1 sequence, not supported)
	[0x49] = XT_EXT | 0x52, // Insert
	[0x4A] = XT_EXT | 0x47, // Home
	[0x4B] = XT_EXT | 0x49, // Page Up
	[0x4C] = XT_EXT | 0x53, // Delete
	[0x4D] = XT_EXT | 0x4F, // End
	[0x4E] = XT_EXT | 0x51, // Page Down
	[0x4F] = XT_EXT | 0x4D, // Right Arrow
	[0x50] = XT_EXT | 0x4B, // Left Arrow
	[0x51] = XT_EXT | 0x50, // Down Arrow
	[0x52] = XT_EXT | 0x48, // Up Arrow
	[0x53] = 0x45, // Num Lock
	[0x54] = XT_EXT | 0x35, // Keypad /
	[0x55] = 0x37, // Keypad *
	[0x56] = 0x4A, // Keypad -
	[0x57] = 0x4E, // Keypad +
	[0x58] = XT_EXT | 0x1C, // Keypad Enter
	[0x59] = 0x4F, // Keypad 1
	[0x5A] = 0x50, // Keypad 2
	[0x5B] = 0x51, // Keypad 3
	[0x5C] = 0x4B, // Keypad 4
	[0x5D] = 0x4C, // Keypad 5
	[0x5E] = 0x4D, // Keypad 6
	[0x5F] = 0x47, // Keypad 7
	[0x60] = 0x48, // Keypad 8
	[0x61] = 0x49, // Keypad 9
	[0x62] = 0x52, // Keypad 0
	[0x63] = 0x53, // Keypad .
	[0x64] = 0x56, // Non-US \ |
	[0x65] = XT_EXT | 0x5D, // Application / Menu
};

// ASCII for unshifted / shifted US layout, indexed by XT set 1 scancode.
// Extended (E0) keys and keypad keys have no ASCII entry.
static const uint8_t ascii_lower[128] =
{
	[0x01] = 27,   // Esc
	[0x02] = '1',  [0x03] = '2',  [0x04] = '3',  [0x05] = '4',
	[0x06] = '5',  [0x07] = '6',  [0x08] = '7',  [0x09] = '8',
	[0x0A] = '9',  [0x0B] = '0',  [0x0C] = '-',  [0x0D] = '=',
	[0x0E] = 8,    // Backspace
	[0x0F] = 9,    // Tab
	[0x10] = 'q',  [0x11] = 'w',  [0x12] = 'e',  [0x13] = 'r',
	[0x14] = 't',  [0x15] = 'y',  [0x16] = 'u',  [0x17] = 'i',
	[0x18] = 'o',  [0x19] = 'p',  [0x1A] = '[',  [0x1B] = ']',
	[0x1C] = 13,   // Enter
	[0x1E] = 'a',  [0x1F] = 's',  [0x20] = 'd',  [0x21] = 'f',
	[0x22] = 'g',  [0x23] = 'h',  [0x24] = 'j',  [0x25] = 'k',
	[0x26] = 'l',  [0x27] = ';',  [0x28] = '\'', [0x29] = '`',
	[0x2B] = '\\',
	[0x2C] = 'z',  [0x2D] = 'x',  [0x2E] = 'c',  [0x2F] = 'v',
	[0x30] = 'b',  [0x31] = 'n',  [0x32] = 'm',  [0x33] = ',',
	[0x34] = '.',  [0x35] = '/',  [0x39] = ' ',
};

static const uint8_t ascii_upper[128] =
{
	[0x01] = 27,
	[0x02] = '!',  [0x03] = '@',  [0x04] = '#',  [0x05] = '$',
	[0x06] = '%',  [0x07] = '^',  [0x08] = '&',  [0x09] = '*',
	[0x0A] = '(',  [0x0B] = ')',  [0x0C] = '_',  [0x0D] = '+',
	[0x0E] = 8,
	[0x0F] = 9,
	[0x10] = 'Q',  [0x11] = 'W',  [0x12] = 'E',  [0x13] = 'R',
	[0x14] = 'T',  [0x15] = 'Y',  [0x16] = 'U',  [0x17] = 'I',
	[0x18] = 'O',  [0x19] = 'P',  [0x1A] = '{',  [0x1B] = '}',
	[0x1C] = 13,
	[0x1E] = 'A',  [0x1F] = 'S',  [0x20] = 'D',  [0x21] = 'F',
	[0x22] = 'G',  [0x23] = 'H',  [0x24] = 'J',  [0x25] = 'K',
	[0x26] = 'L',  [0x27] = ':',  [0x28] = '"',  [0x29] = '~',
	[0x2B] = '|',
	[0x2C] = 'Z',  [0x2D] = 'X',  [0x2E] = 'C',  [0x2F] = 'V',
	[0x30] = 'B',  [0x31] = 'N',  [0x32] = 'M',  [0x33] = '<',
	[0x34] = '>',  [0x35] = '?',  [0x39] = ' ',
};

typedef struct
{
	uint8_t mod;
	uint8_t xt;
} kbd_mod_t;

// Left and right modifiers are merged. Ctrl/Shift/Alt use the canonical left
// XT scancode; GUI is an E0-prefixed key.
static const kbd_mod_t kbd_mods[] =
{
	{ LOADER_KBD_MOD_CTRL,  0x1D },
	{ LOADER_KBD_MOD_SHIFT, 0x2A },
	{ LOADER_KBD_MOD_ALT,   0x38 },
	{ LOADER_KBD_MOD_GUI,   XT_EXT | 0x5B },
};

enum
{
	JOY_LEFT = 0,
	JOY_RIGHT,
	JOY_UP,
	JOY_DOWN,
	JOY_A,
	JOY_B,
	JOY_X,
	JOY_Y,
	JOY_D,
	JOY_E,
	JOY_F,
	JOY_G,
	JOY_SELECT,
	JOY_START,
	JOY_COUNT
};

// Fixed 8-byte joystick profile: each button is reported as a virtual key.
static const uint8_t joy_to_xt[JOY_COUNT] =
{
	[JOY_LEFT]   = XT_EXT | 0x4B, // Left Arrow
	[JOY_RIGHT]  = XT_EXT | 0x4D, // Right Arrow
	[JOY_UP]     = XT_EXT | 0x48, // Up Arrow
	[JOY_DOWN]   = XT_EXT | 0x50, // Down Arrow
	[JOY_A]      = 0x1E, // a
	[JOY_B]      = 0x30, // b
	[JOY_X]      = 0x2D, // x
	[JOY_Y]      = 0x15, // y
	[JOY_D]      = 0x20, // d
	[JOY_E]      = 0x12, // e
	[JOY_F]      = 0x21, // f
	[JOY_G]      = 0x22, // g
	[JOY_SELECT] = 0x1F, // s
	[JOY_START]  = 0x14, // t
};

static uint32_t kbd_queue[LOADER_KBD_QUEUE_SIZE];
static uint8_t kbd_head;
static uint8_t kbd_tail;
static uint8_t kbd_count;

static uint8_t kbd_prev_keys[6];
static uint8_t kbd_prev_key_count;
static uint32_t kbd_prev_mods;

static uint16_t joy_prev;
static uint8_t joy_enabled;

static uint8_t kbd_xt(uint8_t usage)
{
	if (usage >= sizeof(hid_to_xt))
		return 0;
	return hid_to_xt[usage];
}

static uint8_t kbd_ascii(uint8_t xt, uint32_t mods)
{
	uint8_t code = xt & 0x7FU;

	if ((xt & XT_EXT) || code >= sizeof(ascii_lower))
		return 0;
	if (mods & LOADER_KBD_MOD_SHIFT)
		return ascii_upper[code];
	return ascii_lower[code];
}

static uint32_t kbd_make_event(uint8_t xt, int release, uint8_t ascii, uint32_t mods)
{
	uint32_t event;

	event = ((uint32_t)(xt & 0x7FU) << 8) | (uint32_t)ascii;
	event |= (mods & 0x0FU) << LOADER_KBD_EVENT_CTRL_BIT;
	if (xt & XT_EXT)
		event |= 1UL << LOADER_KBD_EVENT_EXT_BIT;
	if (release)
		event |= 1UL << LOADER_KBD_EVENT_RELEASE_BIT;
	return event;
}

static void kbd_push(uint32_t event)
{
	if (kbd_count >= LOADER_KBD_QUEUE_SIZE)
	{
		kbd_head = (uint8_t)((kbd_head + 1U) & (LOADER_KBD_QUEUE_SIZE - 1U));
		kbd_count--;
	}

	kbd_queue[kbd_tail] = event;
	kbd_tail = (uint8_t)((kbd_tail + 1U) & (LOADER_KBD_QUEUE_SIZE - 1U));
	kbd_count++;
}

static int kbd_contains(const uint8_t *keys, uint8_t count, uint8_t usage)
{
	uint8_t i;

	for (i = 0; i < count; i++)
		if (keys[i] == usage)
			return 1;
	return 0;
}

void usb_hid_on_keyboard(const usb_hid_kbd_report_t *report)
{
	uint8_t keys[6];
	uint8_t key_count = 0;
	uint8_t mods;
	uint8_t i, j;
	uint32_t cur_mods = 0;
	uint32_t changed;

	if (!report)
		return;

	for (i = 0; i < 6; i++)
	{
		uint8_t usage = report->keys[i];

		if (usage == 0x01U)
			return; // ErrorRollOver: ignore the whole report
		if (usage < 0x04U)
			continue;
		if (usage >= sizeof(hid_to_xt))
			continue;

		for (j = 0; j < key_count; j++)
			if (keys[j] == usage)
				break;
		if (j == key_count)
			keys[key_count++] = usage;
	}

	mods = report->modifiers;
	if (mods & 0x11U)
		cur_mods |= LOADER_KBD_MOD_CTRL;
	if (mods & 0x22U)
		cur_mods |= LOADER_KBD_MOD_SHIFT;
	if (mods & 0x44U)
		cur_mods |= LOADER_KBD_MOD_ALT;
	if (mods & 0x88U)
		cur_mods |= LOADER_KBD_MOD_GUI;

	taskENTER_CRITICAL();

	// Releases first: keys, then modifiers. Presses: modifiers, then keys.
	for (i = 0; i < kbd_prev_key_count; i++)
	{
		uint8_t usage = kbd_prev_keys[i];

		if (!kbd_contains(keys, key_count, usage))
		{
			uint8_t xt = kbd_xt(usage);
			if (xt != 0)
				kbd_push(kbd_make_event(xt, 1, 0, cur_mods));
		}
	}

	changed = kbd_prev_mods & ~cur_mods;
	for (i = 0; i < (uint8_t)(sizeof(kbd_mods) / sizeof(kbd_mods[0])); i++)
		if (changed & kbd_mods[i].mod)
			kbd_push(kbd_make_event(kbd_mods[i].xt, 1, 0, cur_mods));

	changed = cur_mods & ~kbd_prev_mods;
	for (i = 0; i < (uint8_t)(sizeof(kbd_mods) / sizeof(kbd_mods[0])); i++)
		if (changed & kbd_mods[i].mod)
			kbd_push(kbd_make_event(kbd_mods[i].xt, 0, 0, cur_mods));

	for (i = 0; i < key_count; i++)
	{
		uint8_t usage = keys[i];

		if (!kbd_contains(kbd_prev_keys, kbd_prev_key_count, usage))
		{
			uint8_t xt = kbd_xt(usage);
			if (xt != 0)
				kbd_push(kbd_make_event(xt, 0, kbd_ascii(xt, cur_mods), cur_mods));
		}
	}

	for (i = 0; i < key_count; i++)
		kbd_prev_keys[i] = keys[i];
	kbd_prev_key_count = key_count;
	kbd_prev_mods = cur_mods;

	taskEXIT_CRITICAL();
}

static uint16_t joy_state(const uint8_t *raw)
{
	uint16_t state = 0;

	// Axes are unsigned 0..255 with 0x7F at rest; values near the ends act as
	// digital directions.  Both axes are decoded independently (diagonals).
	if (raw[3] <= 0x3FU)
		state |= (uint16_t)(1U << JOY_LEFT);
	else if (raw[3] >= 0xC0U)
		state |= (uint16_t)(1U << JOY_RIGHT);

	if (raw[4] <= 0x3FU)
		state |= (uint16_t)(1U << JOY_UP);
	else if (raw[4] >= 0xC0U)
		state |= (uint16_t)(1U << JOY_DOWN);

	// Byte 5: low nibble is constant 0x0F, high nibble holds X/A/B/Y.
	if (raw[5] & 0x20U)
		state |= (uint16_t)(1U << JOY_A);
	if (raw[5] & 0x40U)
		state |= (uint16_t)(1U << JOY_B);
	if (raw[5] & 0x10U)
		state |= (uint16_t)(1U << JOY_X);
	if (raw[5] & 0x80U)
		state |= (uint16_t)(1U << JOY_Y);

	// Byte 6: D/E/F/G in the low nibble, Select/Start in bits 4..5.
	if (raw[6] & 0x01U)
		state |= (uint16_t)(1U << JOY_D);
	if (raw[6] & 0x02U)
		state |= (uint16_t)(1U << JOY_E);
	if (raw[6] & 0x04U)
		state |= (uint16_t)(1U << JOY_F);
	if (raw[6] & 0x08U)
		state |= (uint16_t)(1U << JOY_G);
	if (raw[6] & 0x10U)
		state |= (uint16_t)(1U << JOY_SELECT);
	if (raw[6] & 0x20U)
		state |= (uint16_t)(1U << JOY_START);

	return state;
}

static uint32_t joy_event(uint8_t bit, int release)
{
	uint8_t xt = joy_to_xt[bit];
	uint8_t ascii = release ? 0U : kbd_ascii(xt, 0U);
	uint32_t event = kbd_make_event(xt, release, ascii, 0U);

	return event | (1UL << LOADER_INPUT_EVENT_JOYSTICK_BIT);
}

void usb_hid_on_joystick(const uint8_t *raw_data, uint16_t len)
{
	uint16_t state;
	uint16_t released;
	uint16_t pressed;
	uint8_t i;

	// Supported profile: report ID 1, 8-byte report.  Other joystick formats
	// are ignored rather than parsed from the HID report descriptor.
	if (raw_data == 0 || len < 8U || raw_data[0] != 0x01U)
		return;

	state = joy_state(raw_data);

	taskENTER_CRITICAL();

	if (joy_enabled)
	{
		released = (uint16_t)(joy_prev & (uint16_t)~state);
		pressed = (uint16_t)(state & (uint16_t)~joy_prev);

		for (i = 0; i < JOY_COUNT; i++)
		{
			uint16_t mask = (uint16_t)(1U << i);

			if (released & mask)
				kbd_push(joy_event(i, 1));
		}
		for (i = 0; i < JOY_COUNT; i++)
		{
			uint16_t mask = (uint16_t)(1U << i);

			if (pressed & mask)
				kbd_push(joy_event(i, 0));
		}
	}

	// Track state even while disabled so enabling never emits stale transitions.
	joy_prev = state;

	taskEXIT_CRITICAL();
}

void usb_joy_set_enabled(int enabled)
{
	taskENTER_CRITICAL();
	joy_enabled = enabled ? 1U : 0U;
	taskEXIT_CRITICAL();
}

int usb_kbd_read(uint32_t *events, int max_events)
{
	int n = 0;

	if (events == 0)
	{
		usb_kbd_clear();
		return 0;
	}
	if (max_events <= 0)
		return 0;

	taskENTER_CRITICAL();
	while (n < max_events && kbd_count > 0)
	{
		events[n++] = kbd_queue[kbd_head];
		kbd_head = (uint8_t)((kbd_head + 1U) & (LOADER_KBD_QUEUE_SIZE - 1U));
		kbd_count--;
	}
	taskEXIT_CRITICAL();
	return n;
}

void usb_kbd_clear(void)
{
	taskENTER_CRITICAL();
	kbd_head = 0;
	kbd_tail = 0;
	kbd_count = 0;
	taskEXIT_CRITICAL();
}
