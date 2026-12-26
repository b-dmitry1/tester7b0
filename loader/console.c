#include "board.h"
#include "console.h"

static int console_last_cr = 0;
static int console_skip_lf = 0;

void console_putc(int ch)
{
	int port = stdio_uart;

	if (ch == '\n' && !console_last_cr)
		uart_send_byte(port, '\r');

	uart_send_byte(port, (unsigned char)ch);
	console_last_cr = (ch == '\r');
}

int console_getc(void)
{
	int port = stdio_uart;

	for (;;)
	{
		int ch;

		if (uart_rx_count(port) <= 0)
			return -1;

		ch = uart_blocking_recv_byte(port);
		if (ch < 0)
			return -1;

		if (console_skip_lf)
		{
			console_skip_lf = 0;
			if (ch == '\n')
				continue;
		}

		if (ch == '\r')
		{
			console_skip_lf = 1;
			return '\n';
		}
		if (ch == '\n')
			return '\n';

		return ch;
	}
}
