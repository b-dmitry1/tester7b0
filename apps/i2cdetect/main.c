#include <stdint.h>
#include "loader_api.h"

// Addresses probed by the scanner: 0x08..0x7f. Addresses 0x00..0x07 are
// reserved for the I2C general call and CBUS and are not probed, so they are
// shown as blank cells, as Linux i2cdetect does.
#define SCAN_FIRST_ADDR 0x08
#define SCAN_LAST_ADDR  0x7F

// The HAL supports I2C ports 1..4 (i2c_open/i2c_transfer).
#define I2C_BUS_MIN     1
#define I2C_BUS_MAX     4

// Probe results.
#define PROBE_ACK       0
#define PROBE_NACK      1
#define PROBE_ERROR     2

static int parse_bus_number(const char *s, int *bus)
{
	unsigned int base = 10;
	unsigned int value = 0;
	int digits = 0;

	if (s == 0 || *s == 0)
		return -1;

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
			return -1;

		value = value * base + digit;
		if (value > 0xFFU)
			return -1;

		digits++;
		s++;
	}

	if (digits == 0)
		return -1;

	*bus = (int)value;
	return 0;
}

static int probe_address(int bus, uint8_t addr)
{
	uint8_t byte = 0;
	int res;

	// The HAL does not put zero-length transfers on the bus, so probe with a
	// single byte read (the "read byte" mode of Linux i2cdetect). Only the
	// address phase matters: a device that is present answers it with ACK,
	// the received byte itself is ignored.
	res = LOADER->i2c_transfer(bus, addr, 0, 0, &byte, 1);

	if (res == I2C_OK)
		return PROBE_ACK;
	if (res == I2C_ERR_NACK)
		return PROBE_NACK;
	return PROBE_ERROR;
}

int main(int argc, char **argv)
{
	int bus;
	int row, col;

	if (LOADER->version < APP_API_VERSION)
	{
		LOADER->printf("Loader API is too old\n");
		return 1;
	}

	if (argc != 2)
	{
		LOADER->printf("Usage: %s BUS\n", argc > 0 ? argv[0] : "i2cdet");
		return 1;
	}

	if (parse_bus_number(argv[1], &bus) != 0 || bus < I2C_BUS_MIN || bus > I2C_BUS_MAX)
	{
		LOADER->printf("Invalid I2C bus '%s' (valid: %d..%d)\n",
			argv[1], I2C_BUS_MIN, I2C_BUS_MAX);
		return 1;
	}

	LOADER->i2c_open(bus, I2C_SPEED_100K);

	// Same layout as Linux i2cdetect: "--" = no ACK, "XX" = probe error,
	// "nn" = device answered at address nn.
	LOADER->printf("     0  1  2  3  4  5  6  7  8  9  a  b  c  d  e  f\n");

	for (row = 0; row < 128; row += 16)
	{
		LOADER->printf("%02x: ", row);

		for (col = 0; col < 16; col++)
		{
			int addr = row + col;
			int res;

			if (addr < SCAN_FIRST_ADDR || addr > SCAN_LAST_ADDR)
			{
				LOADER->printf("   ");
				continue;
			}

			res = probe_address(bus, (uint8_t)addr);

			if (res == PROBE_ACK)
				LOADER->printf("%02x ", addr);
			else if (res == PROBE_NACK)
				LOADER->printf("-- ");
			else
				LOADER->printf("XX ");

			// Give the STOP condition time to complete before the next START.
			LOADER->msleep(1);
		}

		LOADER->printf("\n");
	}

	LOADER->i2c_close(bus);
	return 0;
}
