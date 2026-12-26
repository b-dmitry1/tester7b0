#include <stdint.h>
#include "loader_api.h"

// UART bridge: forwards bytes between the console UART1 and the selected
// board UART, so the device works as a UART interface converter. Both ports
// are switched to the requested baud rate, 8N1. The program never returns;
// press Reset to exit.

#define BRIDGE_CONSOLE_PORT 1

// Time to let the start-up message leave the UART1 TX buffer (32 bytes in the
// loader configuration) before UART1 is reopened at the new baud rate:
// uart_open() resets the port buffers.
#define STARTUP_FLUSH_MS    50

// The HAL programs the USART BRR register as clk / baud. BRR is a 16-bit value
// (12-bit mantissa and 4-bit fraction) and must be at least 16.
#define UART_BRR_MIN        16UL
#define UART_BRR_MAX        0xFFFFUL

// Upper bound for parsed numbers; keeps the baud rate calculations in range.
#define PARSE_VALUE_MAX     100000000UL

typedef struct
{
	int         port;
	pin_t       rs485_pin;
	const char *name;
} bridge_port_t;

// UART ports wired on the tester7b0 board (see loader/main.c). RS485
// transceiver direction pins: PD5 (UART4), PD4 (UART5), PC9 (UART7),
// PB7 (UART8). UART1 is the console, UART6 is not wired.
static const bridge_port_t bridge_ports[] =
{
	{ 2,  NO485, "RS232" },
	{ 3,  NO485, "1.8V"  },
	{ 4,  PD5,   "RS485" },
	{ 5,  PD4,   "RS485" },
	{ 7,  PC9,   "RS485" },
	{ 8,  PB7,   "RS485" },
	{ 9,  NO485, "3.3V"  },
	{ 10, NO485, "RS232" },
};

#define BRIDGE_PORT_COUNT ((int)(sizeof(bridge_ports) / sizeof(bridge_ports[0])))

static const bridge_port_t *find_port(int port)
{
	int i;

	for (i = 0; i < BRIDGE_PORT_COUNT; i++)
	{
		if (bridge_ports[i].port == port)
			return &bridge_ports[i];
	}

	return 0;
}

static unsigned long uart_clock(int port)
{
	// USART1, USART6, UART9 and USART10 are clocked from APB2, the rest from
	// APB1 (see the HAL uart_hw[] table).
	if (port == 1 || port == 6 || port == 9 || port == 10)
		return (unsigned long)*LOADER->apb2clk;

	return (unsigned long)*LOADER->apb1clk;
}

static unsigned long baud_to_brr(unsigned long clk, unsigned long baud)
{
	return (clk + baud / 2UL) / baud;
}

static int parse_ulong(const char *s, unsigned long *out)
{
	unsigned long value = 0;
	int digits = 0;

	if (s == 0 || *s == 0)
		return -1;

	while (*s)
	{
		unsigned long digit;

		if (*s < '0' || *s > '9')
			return -1;

		digit = (unsigned long)(*s - '0');
		if (value > (PARSE_VALUE_MAX - digit) / 10UL)
			return -1;

		value = value * 10UL + digit;
		digits++;
		s++;
	}

	if (digits == 0)
		return -1;

	*out = value;
	return 0;
}

static void print_usage(const char *prog)
{
	LOADER->printf("Usage: %s UART BAUDRATE\n", prog);
	LOADER->printf("  UART 2: RS232, 3: 1.8V, 4/5/7/8: RS485, 9: 3.3V, 10: RS232\n");
}

// Forwards at most one byte in each direction. The round-robin keeps the
// 32-byte HAL RX buffer of the target port from overflowing during full
// duplex traffic: uart_send_byte() blocks while the 32-byte TX buffer is full,
// which paces the loop at the line rate.
static void bridge_step(int target)
{
	int ch;

	if (LOADER->uart_rx_count(BRIDGE_CONSOLE_PORT) > 0)
	{
		ch = LOADER->uart_blocking_recv_byte(BRIDGE_CONSOLE_PORT);
		if (ch >= 0)
			LOADER->uart_send_byte(target, (unsigned char)ch);
	}

	if (LOADER->uart_rx_count(target) > 0)
	{
		ch = LOADER->uart_blocking_recv_byte(target);
		if (ch >= 0)
			LOADER->uart_send_byte(BRIDGE_CONSOLE_PORT, (unsigned char)ch);
	}
}

int main(int argc, char **argv)
{
	const bridge_port_t *target;
	unsigned long port_value, baud;
	unsigned long clk, brr, baud_min, baud_max;
	const char *prog = (argc > 0) ? argv[0] : "uartbr";

	if (LOADER->version < APP_API_VERSION)
	{
		LOADER->printf("Loader API is too old\n");
		return 1;
	}

	if (argc != 3)
	{
		print_usage(prog);
		return 1;
	}

	if (parse_ulong(argv[1], &port_value) != 0 || port_value > 255UL
		|| (target = find_port((int)port_value)) == 0)
	{
		LOADER->printf("Invalid UART '%s'\n", argv[1]);
		print_usage(prog);
		return 1;
	}

	if (parse_ulong(argv[2], &baud) != 0 || baud == 0)
	{
		LOADER->printf("Invalid baud rate '%s'\n", argv[2]);
		return 1;
	}

	clk = uart_clock(target->port);
	brr = baud_to_brr(clk, baud);
	if (brr < UART_BRR_MIN || brr > UART_BRR_MAX)
	{
		baud_min = clk / UART_BRR_MAX + 1UL;
		baud_max = clk * 2UL / 31UL;
		LOADER->printf("Unsupported baud rate %lu (valid for UART%d: %lu..%lu)\n",
			baud, target->port, baud_min, baud_max);
		return 1;
	}

	LOADER->printf("UART1 <-> UART%d (%s) bridge, %lu baud, 8N1\n",
		target->port, target->name, baud);
	LOADER->printf("Switch terminal to %lu baud. Press Reset to exit.\n", baud);

	LOADER->msleep(STARTUP_FLUSH_MS);

	LOADER->uart_open(target->port, baud, 8, NOPARITY, ONESTOPBIT, target->rs485_pin);
	LOADER->uart_open(BRIDGE_CONSOLE_PORT, baud, 8, NOPARITY, ONESTOPBIT, NO485);

	for (;;)
	{
		bridge_step(target->port);
		LOADER->task_yield();
	}
}
