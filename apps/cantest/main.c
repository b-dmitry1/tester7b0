#include <stdint.h>
#include "loader_api.h"

static unsigned int str_to_u32(const char *s, unsigned int default_value)
{
	unsigned int base = 10;
	unsigned int value = 0;
	int digits = 0;

	if (s == 0 || *s == 0)
		return default_value;

	if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
	{
		base = 16;
		s += 2;
	}

	while (*s)
	{
		unsigned int digit;

		if (*s >= '0' && *s <= '9')
			digit = (unsigned int)(*s - '0');
		else if (base == 16 && *s >= 'a' && *s <= 'f')
			digit = (unsigned int)(*s - 'a' + 10);
		else if (base == 16 && *s >= 'A' && *s <= 'F')
			digit = (unsigned int)(*s - 'A' + 10);
		else
			break;

		value = value * base + digit;

		digits++;
		s++;
	}

	if (digits == 0)
		return default_value;

	return value;
}

void usage(void)
{
	LOADER->printf("Usage: cantest RATE\n");
	LOADER->printf("  RATE: 10000..1000000 - bits per second\n");
}

int main(int argc, char **argv)
{
	int rate;
	can_msg_t msg;
	can_msg_t tx1 = { .id = 0x101, .dlc = 4, .data = { 0xDE, 0xAD, 0xBE, 0xEF } };
	can_msg_t tx2 = { .id = 0x102, .dlc = 4, .data = { 0xDE, 0xAD, 0xBE, 0xEF } };

	if (LOADER->version < APP_API_VERSION)
	{
		LOADER->printf("Loader API is too old\n");
		return 1;
	}

	if (argc != 2)
	{
		usage();
		return 1;
	}

	rate = (int)str_to_u32(argv[1], -1);
	if (rate < 10000 || rate > 1000000)
	{
		usage();
		return 1;
	}

	LOADER->can_open(1, rate);
	LOADER->can_open(2, rate);

	for (int t = 0; ; t++)
	{
		if (t % 10 == 0)
			LOADER->can_send(1, &tx1);
		if (t % 10 == 4)
			LOADER->can_send(2, &tx2);

		for (int ch = 1; ch <= 2; ch++)
		{
			while (LOADER->can_rx_count(ch))
			{
				LOADER->can_recv(ch, &msg);
				LOADER->printf("CAN%d message from %lx: ", ch, msg.id);
				for (int i = 0; i < msg.dlc; i++)
					LOADER->printf("%.2X ", msg.data[i]);
				LOADER->printf("\n");
			}
		}

		LOADER->msleep(100);
	}

	LOADER->can_close(1);
	LOADER->can_close(2);

	return 0;
}
