#include <stdint.h>
#include "loader_api.h"

static void print_event(uint32_t ev)
{
	uint8_t ascii = LOADER_KBD_EVENT_ASCII(ev);
	uint8_t scan = LOADER_KBD_EVENT_SCANCODE(ev);
	uint32_t mods = LOADER_KBD_EVENT_MODIFIERS(ev);
	int release = (int)LOADER_KBD_EVENT_IS_RELEASE(ev);
	int ext = (int)LOADER_KBD_EVENT_IS_EXTENDED(ev);
	int joy = (int)LOADER_KBD_EVENT_IS_JOYSTICK(ev);
	char ch = (ascii >= 32U && ascii < 127U) ? (char)ascii : ' ';

	LOADER->printf("%08X %s %-7s scan=%02X%s ascii=%02X '%c' mods=%c%c%c%c\n",
		(unsigned)ev,
		joy ? "JOY" : "KBD",
		release ? "release" : "press",
		(unsigned)scan,
		ext ? " ext" : "    ",
		(unsigned)ascii,
		ch,
		(mods & LOADER_KBD_MOD_CTRL) ? 'C' : '-',
		(mods & LOADER_KBD_MOD_SHIFT) ? 'S' : '-',
		(mods & LOADER_KBD_MOD_ALT) ? 'A' : '-',
		(mods & LOADER_KBD_MOD_GUI) ? 'G' : '-');
}

int main(int argc, char **argv)
{
	uint32_t events[LOADER_INPUT_QUEUE_SIZE];

	(void)argc;
	(void)argv;

	if (LOADER->version < APP_API_VERSION)
	{
		LOADER->printf("Loader API is too old\n");
		return 1;
	}

	// NULL buffer clears the queue (it is already cleared by the loader).
	LOADER->kbd_read_events(0, 0);

	LOADER->printf("USB keyboard/joystick test (API v%u).\n", (unsigned)LOADER_API_VERSION);
	LOADER->printf("KBD/JOY source, mods: C=Ctrl S=Shift A=Alt G=GUI, ext = E0 scancode.\n");
	LOADER->printf("Press keys/buttons on USB devices; any UART console key exits.\n");

	for (;;)
	{
		int n = LOADER->kbd_read_events(events, (int)LOADER_INPUT_QUEUE_SIZE);

		for (int i = 0; i < n; i++)
			print_event(events[i]);

		if (LOADER->console_getc() >= 0)
			break;

		LOADER->task_delay_ms(5);
	}

	return 0;
}
