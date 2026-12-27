#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "FreeRTOS.h"
#include "task.h"
#include "board.h"
#include "spi_sd.h"
#include "ff.h"
#include "diskio.h"
#include "loader_api.h"
#include "console.h"
#include "display.h"
#include "rtos_glue.h"
#include "usb_host.h"
#include "usb_kbd.h"

#define RXD1        PA10
#define TXD1        PA9

#define SD_PORT        1
#define SD_CS        PC13
#define SD_MISO        PB4
#define SD_MOSI        PD7
#define SD_SCK        PB3

#define LOADER_LINE_SIZE    (LOADER_COMMAND_MAX + 1)
#define LOADER_MAX_ARGS        32

#ifdef STM32H7
FATFS fs __attribute__((section(".axi_ram")));
#else
FATFS fs;
#endif

static FIL loader_file;
static StaticTask_t loader_cli_tcb;
static StackType_t loader_cli_stack[1536];

extern void (* const vectors[])(void);

static void loader_uart_flush_all(void)
{
	int port;

	for (port = 1; port <= NUM_UARTS; port++)
	{
		volatile uart_struct_t *u = &uarts[port - 1];
		uint32_t timeout;

		if (!u->usart || !(u->usart->CR1 & USART_CR1_UE))
			continue;

		for (timeout = 0; timeout < 10000000UL; timeout++)
		{
			if (u->txn == 0 && !(u->usart->CR1 & USART_CR1_TCIE))
				break;
		}
	}
}

static void loader_board_pins_init(void)
{
	// Console UART1
	pin_conf(TXD1, 7, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_HIGH);
	pin_conf(RXD1, 7, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_UP, PIN_SPEED_HIGH);
	// RS232 UART2
	pin_conf(PA2, 7, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_HIGH);
	pin_conf(PA3, 7, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_UP, PIN_SPEED_HIGH);
	// UART3 1.8V
	pin_conf(PD8, 7, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_HIGH);
	pin_conf(PD9, 7, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_UP, PIN_SPEED_HIGH);
	// RS485 UART4
	pin_conf(PC10, 8, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_HIGH);
	pin_conf(PC11, 8, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_UP, PIN_SPEED_HIGH);
	pin_conf_output(PD5); pin_low(PD5);
	// RS485 UART5
	pin_conf(PC12, 8, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_HIGH);
	pin_conf(PD2, 8, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_UP, PIN_SPEED_HIGH);
	pin_conf_output(PD4); pin_low(PD4);
	// RS485 UART7
	pin_conf(PA15, 11, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_HIGH);
	pin_conf(PA8, 11, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_UP, PIN_SPEED_HIGH);
	pin_conf_output(PC9); pin_low(PC9);
	// RS485 UART8
	pin_conf(PE1, 8, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_HIGH);
	pin_conf(PE0, 8, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_UP, PIN_SPEED_HIGH);
	pin_conf_output(PB7); pin_low(PB7);
	// UART9 3.3V
	pin_conf(PD15, 11, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_HIGH);
	pin_conf(PD14, 11, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_UP, PIN_SPEED_HIGH);
	// RS232 UART10
	pin_conf(PE3, 11, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_HIGH);
	pin_conf(PE2, 11, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_UP, PIN_SPEED_HIGH);
	// I2C1 external
	pin_conf(PB8, 4, PIN_MODE_AF, PIN_TYPE_OPENDRAIN, PIN_PULL_UP, PIN_SPEED_HIGH);
	pin_conf(PB9, 4, PIN_MODE_AF, PIN_TYPE_OPENDRAIN, PIN_PULL_UP, PIN_SPEED_HIGH);
	// Touch GT911 I2C2 + INT/RST
	pin_conf(PB10, 4, PIN_MODE_AF, PIN_TYPE_OPENDRAIN, PIN_PULL_UP, PIN_SPEED_HIGH);
	pin_conf(PB11, 4, PIN_MODE_AF, PIN_TYPE_OPENDRAIN, PIN_PULL_UP, PIN_SPEED_HIGH);
	pin_conf_input_pullup(PC0);
	pin_conf_output(PC1); pin_high(PC1);
	// SD SPI1
	pin_conf(SD_SCK,  5, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_LOW);
	pin_conf(SD_MISO, 5, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_UP,    PIN_SPEED_LOW);
	pin_conf(SD_MOSI, 5, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_LOW);
	// External SPI2
	pin_conf(PB13, 5, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_HIGH);
	pin_conf(PB14, 5, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_UP, PIN_SPEED_HIGH);
	pin_conf(PB15, 5, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_HIGH);
	pin_conf_output(PB12); pin_high(PB12);
	// CAN1 / CAN2
	pin_conf(PD0, 9, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_UP, PIN_SPEED_HIGH);
	pin_conf(PD1, 9, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_HIGH);
	pin_conf(PB5, 9, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_UP, PIN_SPEED_HIGH);
	pin_conf(PB6, 9, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_HIGH);
	// ADC and DAC
	pin_conf(PC2, 0, PIN_MODE_ANALOG, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_LOW);
	pin_conf(PC3, 0, PIN_MODE_ANALOG, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_LOW);
	pin_conf(PA5, 0, PIN_MODE_ANALOG, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_LOW);
	// PWM: PA0 TIM5_CH1, PE13 TIM1_CH3
	pin_conf(PA0, 2, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_HIGH);
	pin_conf(PE13, 1, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_HIGH);
}

static void loader_restore_console(void)
{
	int port;

	__enable_irq();
	SCB->VTOR = (unsigned long)vectors;
	__DSB();
	__ISB();
	NVIC_EnableIRQ(USART1_IRQn);
	loader_uart_flush_all();

	SCB->CPACR |= (0xFUL << 20);
	__DSB();
	__ISB();

	select_stdio_uart(1);

	pin_conf(TXD1, 7, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_HIGH);
	pin_conf(RXD1, 7, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_UP, PIN_SPEED_HIGH);

	uart_open(1, 115200, 8, NOPARITY, ONESTOPBIT, NO485);
	clock_changed();
	// Close application-owned peripheral state; pins are owned by loader.
	for (port = 2; port <= NUM_UARTS; port++)
		uart_close(port);
	// Leave RS485 transceivers in receive mode and SPI2 NSS inactive.
	pin_low(PD5);
	pin_low(PD4);
	pin_low(PC9);
	pin_low(PB7);
	pin_high(PB12);

	can_close(1);
	can_close(2);

	for (port = 2; port <= 4; port++)
		spi_close(port);

	for (port = 1; port <= 4; port++)
		i2c_close(port);

	adc_close(1);
	adc_close(2);
	dac_close(1);
	dac_close(2);

	for (port = 1; port <= 8; port++)
	{
		if (port != 4)
			timer_disable(port);
	}
	// Restore SPI1/SD state in case the application changed it.
	pin_conf(SD_SCK,  5, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_LOW);
	pin_conf(SD_MISO, 5, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_UP,    PIN_SPEED_LOW);
	pin_conf(SD_MOSI, 5, PIN_MODE_AF, PIN_TYPE_PUSHPULL, PIN_PULL_FLOAT, PIN_SPEED_LOW);
	spi_sd_configure(SD_PORT, SD_CS);
	spi_sd_init();
	f_mount(&fs, "", 1);
}

static int loader_read_line(char *buf, int max)
{
	int len = 0;

	for (;;)
	{
		int ch = console_getc();

		if (ch < 0)
		{
			msleep(1);
			continue;
		}

		if (ch == '\n')
		{
			console_putc('\n');
			break;
		}

		if (ch == '\b' || ch == 0x7F)
		{
			if (len > 0)
			{
				len--;
				console_putc('\b');
				console_putc(' ');
				console_putc('\b');
			}
			continue;
		}

		if (ch >= 32 && ch < 127 && len < max - 1)
		{
			buf[len++] = (char)ch;
			console_putc(ch);
		}
	}

	buf[len] = '\0';
	return len;
}

static int loader_parse_args(char *line, char **argv, int max_args)
{
	char *p = line;
	char *out = line;
	int argc = 0;

	for (;;)
	{
		char quote = 0;

		while (*p == ' ' || *p == '\t')
			p++;
		if (*p == '\0')
			break;

		if (argc >= max_args)
			return -1;

		argv[argc++] = out;

		while (*p)
		{
			char c = *p;

			if (quote)
			{
				if (c == quote)
				{
					quote = 0;
					p++;
					continue;
				}
				if (c == '\\')
				{
					p++;
					if (*p == '\0')
					{
						*out++ = '\\';
						break;
					}
					*out++ = *p++;
					continue;
				}
				*out++ = c;
				p++;
				continue;
			}

			if (c == ' ' || c == '\t')
				break;

			if (c == '"' || c == '\'')
			{
				quote = c;
				p++;
				continue;
			}

			if (c == '\\')
			{
				p++;
				if (*p == '\0')
				{
					*out++ = '\\';
					break;
				}
				*out++ = *p++;
				continue;
			}

			*out++ = c;
			p++;
		}

		if (quote)
			return -1;

		while (*p == ' ' || *p == '\t')
			p++;
		*out++ = '\0';
	}

	argv[argc] = 0;
	return argc;
}

static int loader_build_path(const char *input, char *out, int out_size)
{
	char name[16];
	const char *p = input;
	int len, n = 0, base_len, i;

	while (*p == ' ' || *p == '\t')
		p++;

	len = (int)strlen(p);
	while (len > 0 && (p[len - 1] == ' ' || p[len - 1] == '\t'))
		len--;

	if (len == 0)
		return 0;

	for (i = 0; i < len; i++)
	{
		char c = p[i];
		if (c >= 'a' && c <= 'z')
			c = (char)(c - 'a' + 'A');
		if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.'))
			return -1;
		if (n >= (int)sizeof(name) - 1)
			return -1;
		name[n++] = c;
	}
	name[n] = '\0';

	base_len = n;
	if (n > 4 && name[n - 4] == '.' && name[n - 3] == '7' && name[n - 2] == 'B' && name[n - 1] == '0')
	{
		base_len = n - 4;
	}
	else if (strchr(name, '.') != 0)
	{
		return -1;
	}

	if (base_len < 1 || base_len > 8)
		return -1;
	if (base_len + 5 > out_size)
		return -1;

	for (i = 0; i < base_len; i++)
		out[i] = name[i];
	out[base_len + 0] = '.';
	out[base_len + 1] = '7';
	out[base_len + 2] = 'B';
	out[base_len + 3] = '0';
	out[base_len + 4] = '\0';
	return 1;
}

static int loader_check_header(const app_header_t *h, uint32_t file_size)
{
	uint32_t entry;

	if (h->magic != APP_MAGIC)
	{
		printf("Bad .7B0 magic\n");
		return -1;
	}
	if (h->format_version != APP_FORMAT_VERSION || h->header_size != sizeof(app_header_t))
	{
		printf("Unsupported .7B0 format\n");
		return -1;
	}
	if (h->api_version == 0 || h->api_version > LOADER_API_VERSION)
	{
		printf("Unsupported loader API version %lu (have %lu)\n",
			(unsigned long)h->api_version, (unsigned long)LOADER_API_VERSION);
		return -1;
	}
	if (h->image_size < sizeof(app_header_t) || h->image_size > APP_ITCM_SIZE)
	{
		printf("Bad image size %lu\n", (unsigned long)h->image_size);
		return -1;
	}
	if (file_size != h->image_size)
	{
		printf("Image size mismatch (file %lu, header %lu)\n",
			(unsigned long)file_size, (unsigned long)h->image_size);
		return -1;
	}
	if ((h->entry & 1U) == 0)
	{
		printf("Bad entry point (not Thumb)\n");
		return -1;
	}
	entry = h->entry & ~1UL;
	if (entry < sizeof(app_header_t) || entry >= h->image_size)
	{
		printf("Bad entry address 0x%lx\n", (unsigned long)h->entry);
		return -1;
	}
	if ((h->stack_top & 7U) != 0)
	{
		printf("Bad stack alignment\n");
		return -1;
	}
	if (h->stack_top <= APP_RAM_BASE || h->stack_top > APP_RAM_END)
	{
		printf("Bad stack top 0x%lx\n", (unsigned long)h->stack_top);
		return -1;
	}

	return 0;
}

static int loader_load_and_run(const char *path, int argc, char **argv)
{
	FRESULT res;
	UINT br;
	FSIZE_t fsz;
	app_header_t hdr;
	uint32_t offset, chunk;
	void (*entry)(int, char **);

	res = f_open(&loader_file, path, FA_READ);
	if (res != FR_OK)
	{
		printf("Cannot open %s (error %d)\n", path, (int)res);
		return -1;
	}

	fsz = f_size(&loader_file);
	if (fsz < (FSIZE_t)sizeof(hdr) || fsz > (FSIZE_t)APP_ITCM_SIZE)
	{
		printf("Bad file size %lu\n", (unsigned long)fsz);
		f_close(&loader_file);
		return -1;
	}

	res = f_read(&loader_file, &hdr, sizeof(hdr), &br);
	if (res != FR_OK || br != sizeof(hdr))
	{
		printf("Cannot read .7B0 header\n");
		f_close(&loader_file);
		return -1;
	}

	if (loader_check_header(&hdr, (uint32_t)fsz) != 0)
	{
		f_close(&loader_file);
		return -1;
	}

	SCB->ITCMCR |= SCB_ITCMCR_EN_Msk;
	__DSB();
	__ISB();

	res = f_lseek(&loader_file, 0);
	if (res != FR_OK)
	{
		printf("Seek failed (error %d)\n", (int)res);
		f_close(&loader_file);
		return -1;
	}

	offset = 0;
	while (offset < hdr.image_size)
	{
		chunk = hdr.image_size - offset;
		if (chunk > 4096U)
			chunk = 4096U;

		res = f_read(&loader_file, (void *)(uintptr_t)(APP_ITCM_BASE + offset), chunk, &br);
		if (res != FR_OK || br != chunk)
		{
			printf("Read failed at 0x%lx\n", (unsigned long)offset);
			f_close(&loader_file);
			return -1;
		}
		offset += chunk;
	}

	f_close(&loader_file);

	__DSB();
	__ISB();

	// printf("Loading %s (%lu bytes)...\n", path, (unsigned long)hdr.image_size);

	usb_kbd_clear();
	// Joystick events are an API version 8 addition; older apps must not see
	// them in the shared queue.
	usb_joy_set_enabled(hdr.api_version >= 8U);

	entry = (void (*)(int, char **))(uintptr_t)hdr.entry;
	if (loader_start_app_task(entry, argc, argv, hdr.stack_top) != 0)
	{
		usb_joy_set_enabled(0);
		printf("Cannot start application task\n");
		return -1;
	}

	loader_wait_app_task();
	loader_cleanup_app_tasks();
	usb_joy_set_enabled(0);
	loader_restore_console();
	// printf("\nProgram returned.\n");
	return 0;
}

static void loader_cli_task(void *arg)
{
	char cmd[LOADER_LINE_SIZE];
	char *argv[LOADER_MAX_ARGS + 1];
	char path[16];
	LBA_t sectors;
	WORD sector_size;
	int argc, r, have_cmd = 0;

	(void)arg;

	if (f_mount(&fs, "", 1) != FR_OK)
	{
		printf("SD mount failed!\n");
	}
	else
	{
		if (disk_ioctl(0, GET_SECTOR_COUNT, &sectors) == RES_OK)
			if (disk_ioctl(0, GET_SECTOR_SIZE, &sector_size) == RES_OK)
				printf("Sector size: %d bytes, card size: %d MB\n",
			sector_size, (int)(sectors * (uint64_t)sector_size / 1048576LLU));
	}

	printf("\n\n\nCLK = %d, AHB = %d, APB1 = %d, APB2 = %d\n", sysclk, ahbclk, apb1clk, apb2clk);
	printf("7B0 loader. Enter program name (8.3) and optional arguments:\n");

	for (;;)
	{
		if (!have_cmd)
		{
			printf("> ");
			if (loader_read_line(cmd, sizeof(cmd)) == 0)
				continue;
		}
		have_cmd = 0;

		argc = loader_parse_args(cmd, argv, LOADER_MAX_ARGS);
		if (argc < 0)
		{
			printf("Invalid command line (quotes, escapes or too many arguments)\n");
			continue;
		}
		if (argc == 0)
			continue;

		r = loader_build_path(argv[0], path, sizeof(path));
		if (r <= 0)
		{
			printf("Invalid name. Use 8.3 name, e.g. ls\n");
			continue;
		}

		loader_load_and_run(path, argc, argv);

		if (loader_take_return_command(cmd, sizeof(cmd)))
		{
			if (cmd[0] == '\0')
			{
				strncpy(cmd, LOADER_DEFAULT_APP, sizeof(cmd) - 1);
				cmd[sizeof(cmd) - 1] = '\0';
			}
			have_cmd = 1;
		}
	}
}

int main(void)
{
	rcc_high_performance(XTAL_8MHZ);

	loader_board_pins_init();
	display_init();

	spi_sd_configure(SD_PORT, SD_CS);
	uart_open(1, 115200, 8, NOPARITY, ONESTOPBIT, NO485);

	setvbuf(stdin, NULL, _IONBF, 0);
	setvbuf(stdout, NULL, _IONBF, 0);
	setvbuf(stderr, NULL, _IONBF, 0);

	usb_host_init();
	if (!usb_host_port_open(USB_HOST_PORT0))
		printf("USB host port 0 open failed\n");

	if (!xTaskCreateStatic(loader_cli_task,
		"loader",
		sizeof(loader_cli_stack) / sizeof(loader_cli_stack[0]),
		NULL,
		tskIDLE_PRIORITY + 1,
		loader_cli_stack,
		&loader_cli_tcb))
	{
		for (;;);
	}

	vTaskStartScheduler();

	for (;;);
}
