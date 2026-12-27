#ifndef LOADER_API_H
#define LOADER_API_H

#include <stdint.h>
#include <stddef.h>
#include "board.h"
#include "spi_sd.h"
#include "ff.h"
// Fixed address of the loader API table in the loader flash.
// The table layout is append-only: existing fields must never be removed
// or reordered, new fields are added at the end with a version bump.
#define LOADER_API_ADDR     0x08000400UL
#define LOADER_API_MAGIC    ((uint32_t)'L' | ((uint32_t)'A' << 8) | ((uint32_t)'P' << 16) | ((uint32_t)'I' << 24))

// Version 2: loader passes argc/argv to app_start(argc, argv), so loaded
// programs can define main(int argc, char **argv).
// Version 3: console API, display/drawing API, PWM wrappers, task API and
// return command support.
// Version 4: GT911 touch controller API.
// Version 5: GT911 probe/diagnostic API.
// Version 6: raw GT911 register read API.
// Version 7: USB keyboard event queue API.
// Version 8: USB joystick events share the keyboard event queue (bit 21).
#define LOADER_API_VERSION  8U
// Minimum API version required by an application; override at build time if needed.
#ifndef APP_API_VERSION
#define APP_API_VERSION     LOADER_API_VERSION
#endif
// Memory layout shared between the loader and loaded applications.
#define APP_ITCM_BASE       0x00000000UL
#define APP_ITCM_SIZE       (64UL * 1024UL)
#define APP_RAM_BASE        0x20008000UL
#define APP_RAM_SIZE        (96UL * 1024UL)
#define APP_RAM_END         (APP_RAM_BASE + APP_RAM_SIZE)
#define APP_MAIN_STACK_SIZE 4096UL
// AXI SRAM layout.
#define APP_AXI_RAM_BASE    0x24000000UL
#define APP_AXI_RAM_SIZE    (640UL * 1024UL)
#define SCREEN_FB_ADDR      0x240A0000UL
#define SCREEN_WIDTH        800
#define SCREEN_HEIGHT       480
#define SCREEN_BPP          8
#define SCREEN_FB_SIZE      ((uint32_t)SCREEN_WIDTH * (uint32_t)SCREEN_HEIGHT)
#define LOADER_AXI_DMA_BASE 0x240FDC00UL
#define LOADER_AXI_DMA_SIZE 0x800UL
#define APP_AXI_DMA_BASE    0x240FE400UL
#define APP_AXI_DMA_SIZE    0x1C00UL
// 8x8 font, characters 32..255.
#define FONT8X8_FIRST_CHAR  32
#define FONT8X8_LAST_CHAR   255
#define FONT8X8_WIDTH       8
#define FONT8X8_HEIGHT      8
#define FONT8X8_COUNT       (FONT8X8_LAST_CHAR - FONT8X8_FIRST_CHAR + 1)

#define LOADER_MAX_TASKS    3
#define LOADER_COMMAND_MAX  256

// USB input event queue (API version 7 keyboard, API version 8 joystick).
// Joystick events use the same queue and fields, with bit 21 set.  The
// joystick reports buttons as virtual keys; see apps/README.md for the mapping.
// Event layout:
//   bits  0..7  ASCII code on press, 0 on release or when there is no ASCII
//   bits  8..14 XT set 1 scancode (without the E0 prefix)
//   bit  15     1 = key release, 0 = key press
//   bit  16     1 = extended (E0-prefixed) XT scancode
//   bits 17..20 modifier snapshot: Ctrl, Shift, Alt, GUI (left/right merged)
//   bit  21     1 = joystick event, 0 = keyboard event (API version 8)
//   bits 22..31 reserved, 0
#define LOADER_KBD_QUEUE_SIZE            32U
#define LOADER_INPUT_QUEUE_SIZE          LOADER_KBD_QUEUE_SIZE
#define LOADER_KBD_EVENT_ASCII_MASK      0xFFU
#define LOADER_KBD_EVENT_SCANCODE_MASK   0x7FU
#define LOADER_KBD_EVENT_RELEASE_BIT     15U
#define LOADER_KBD_EVENT_EXT_BIT         16U
#define LOADER_KBD_EVENT_CTRL_BIT        17U
#define LOADER_KBD_EVENT_SHIFT_BIT       18U
#define LOADER_KBD_EVENT_ALT_BIT         19U
#define LOADER_KBD_EVENT_GUI_BIT         20U
#define LOADER_INPUT_EVENT_JOYSTICK_BIT  21U
#define LOADER_KBD_MOD_CTRL              0x01U
#define LOADER_KBD_MOD_SHIFT             0x02U
#define LOADER_KBD_MOD_ALT               0x04U
#define LOADER_KBD_MOD_GUI               0x08U

#define LOADER_KBD_EVENT_ASCII(e)        ((uint8_t)((e) & LOADER_KBD_EVENT_ASCII_MASK))
#define LOADER_KBD_EVENT_SCANCODE(e)     ((uint8_t)(((e) >> 8) & LOADER_KBD_EVENT_SCANCODE_MASK))
#define LOADER_KBD_EVENT_IS_RELEASE(e)   (((e) >> LOADER_KBD_EVENT_RELEASE_BIT) & 1U)
#define LOADER_KBD_EVENT_IS_EXTENDED(e)  (((e) >> LOADER_KBD_EVENT_EXT_BIT) & 1U)
#define LOADER_KBD_EVENT_MODIFIERS(e)    (((e) >> LOADER_KBD_EVENT_CTRL_BIT) & 0x0FU)
#define LOADER_KBD_EVENT_IS_JOYSTICK(e)  (((e) >> LOADER_INPUT_EVENT_JOYSTICK_BIT) & 1U)

typedef void *loader_task_t;

typedef struct
{
	uint16_t x;
	uint16_t y;
	uint8_t  id;
} touch_point_t;

typedef struct
{
	int          count;
	touch_point_t points[2];
} multitouch_t;
// Application image format.
#define APP_MAGIC           ((uint32_t)'7' | ((uint32_t)'B' << 8) | ((uint32_t)'0' << 16) | ((uint32_t)'H' << 24))
#define APP_FORMAT_VERSION  1U

typedef struct
{
	uint32_t magic;             // APP_MAGIC
	uint16_t format_version;    // APP_FORMAT_VERSION
	uint16_t header_size;       // sizeof(app_header_t)
	uint32_t api_version;       // minimum required LOADER_API_VERSION
	uint32_t entry;             // absolute ITCM address of app_start (Thumb bit set)
	uint32_t image_size;        // total image size including this header
	uint32_t stack_top;         // initial PSP value
	uint32_t flags;
	uint32_t reserved;
} app_header_t;

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
_Static_assert(sizeof(app_header_t) == 32, "app_header_t must be 32 bytes");
#endif

typedef struct
{
	uint32_t magic;             // LOADER_API_MAGIC
	uint16_t version;           // LOADER_API_VERSION
	uint16_t size;              // sizeof(loader_api_t)

	// Core
	void (*msleep)(int ms);
	int  (*get_tick_count)(void);
	void (*select_stdio_uart)(int port);
	int  (*printf)(const char *fmt, ...);
	int  (*snprintf)(char *buf, size_t size, const char *fmt, ...);

	// Clock values and tick counter (pointers to loader variables)
	int *sysclk;
	int *ahbclk;
	int *apb1clk;
	int *apb2clk;
	int *apb1timclk;
	int *apb2timclk;
	int *adcclk;
	int *i2cclk;
	int *canclk;
	int *xtal_hz;
	volatile int *ticks;

	// GPIO
	void (*pin_conf)(pin_t pin, int func, int mode, int type, int pull, int speed);
	void (*pin_conf_port)(int port, int pinmask, int func, int mode, int type, int pull, int speed);
	void (*pin_conf_output)(pin_t pin);
	void (*pin_conf_opendrain)(pin_t pin);
	void (*pin_conf_input_pullup)(pin_t pin);
	void (*pin_conf_input_float)(pin_t pin);
	void (*pin_conf_input_pulldown)(pin_t pin);
	void (*pin_conf_analog)(pin_t pin);
	void (*pin_dir_output)(pin_t pin);
	void (*pin_dir_input)(pin_t pin);
	void (*pin_select_alternate_fn)(pin_t pin, int func);
	void (*pin_high)(pin_t pin);
	void (*pin_low)(pin_t pin);
	void (*pin_set)(pin_t pin, int value);
	int  (*pin_get)(pin_t pin);

	// UART
	void (*uart_open)(int port, unsigned long speed, int datasize, int parity, int stopbits, pin_t rs485_pin);
	void (*uart_close)(int port);
	void (*uart_set_timeouts)(int port, int rxtimeout, int rxinterval, int txtimeout);
	void (*uart_send_byte)(int port, unsigned char ch);
	void (*uart_send)(int port, const void *data, int size);
	void (*uart_send_str)(int port, const char *s);
	void (*uart_send_ln)(int port, const char *s);
	void (*uart_send_int)(int port, int value);
	int  (*uart_rx_count)(int port);
	int  (*uart_blocking_recv_byte)(int port);
	int  (*uart_recv_byte_timeout)(int port, int timeout);
	int  (*uart_recv_byte)(int port);
	int  (*uart_recv)(int port, void *buffer, int count);

	// SPI (synchronous wrapper; callbacks are not forwarded into the app)
	void (*spi_open)(int port, uint32_t speed_hz, int msb_first);
	void (*spi_close)(int port);
	void (*spi_transfer)(int port, pin_t cs_pin, const void *tx_buf, uint32_t tx_len, void *rx_buf, uint32_t rx_len);
	int  (*spi_is_busy)(int port);

	// I2C (synchronous wrapper; callbacks are not forwarded into the app)
	void (*i2c_open)(int port, uint32_t speed_hz);
	void (*i2c_close)(int port);
	int  (*i2c_transfer)(int port, uint8_t dev_addr, const void *tx_buf, uint32_t tx_len, void *rx_buf, uint32_t rx_len);
	int  (*i2c_write_two)(int port, uint8_t dev_addr, const void *hdr_buf, uint32_t hdr_len, const void *data_buf, uint32_t data_len);
	int  (*i2c_is_busy)(int port);

	// ADC
	void (*adc_open)(int adc_num);
	void (*adc_close)(int adc_num);
	int  (*adc_read)(int adc_num, int channel);
	int  (*adc_read_mv)(int adc_num, int channel, int vref_mv);
	void (*adc_start)(int adc_num, int channel);
	int  (*adc_poll)(int adc_num, int *result);

	// DAC
	void (*dac_open)(int channel);
	void (*dac_close)(int channel);
	void (*dac_write)(int channel, uint16_t value);
	void (*dac_write_u16)(int channel, uint16_t sample);
	void (*dac_write_dual)(uint16_t ch1_val, uint16_t ch2_val);

	// CAN (polling API; callbacks are not forwarded into the app)
	void (*can_open)(int port, uint32_t bitrate);
	void (*can_close)(int port);
	int  (*can_send)(int port, const can_msg_t *msg);
	int  (*can_recv)(int port, can_msg_t *msg);
	int  (*can_rx_count)(int port);

	// Timer (no callback-based API in v1)
	void (*timer_enable_irq)(int number);
	void (*timer_disable_irq)(int number);
	void (*timer_power_on)(int number);
	void (*timer_power_off)(int number);
	uint32_t (*timer_pwm_init)(int number, uint32_t freq_hz);
	void (*timer_pwm_set)(int number, int channel, uint32_t value);
	void (*timer_pwm_set_u16)(int number, int channel, uint16_t duty);
	void (*timer_disable)(int number);

	// SD card low-level access
	void (*spi_sd_configure)(int spi_port, pin_t cs_pin);
	int  (*spi_sd_init)(void);
	int  (*spi_sd_get_type)(void);
	int  (*spi_sd_read_sectors)(uint8_t *buf, uint32_t sector, uint32_t count);
	int  (*spi_sd_write_sectors)(const uint8_t *buf, uint32_t sector, uint32_t count);
	uint32_t (*spi_sd_get_sector_count)(void);

	// FatFs (the loader already mounted the volume)
	FRESULT (*f_mount)(FATFS *fs, const TCHAR *path, BYTE opt);
	FRESULT (*f_open)(FIL *fp, const TCHAR *path, BYTE mode);
	FRESULT (*f_close)(FIL *fp);
	FRESULT (*f_read)(FIL *fp, void *buff, UINT btr, UINT *br);
	FRESULT (*f_write)(FIL *fp, const void *buff, UINT btw, UINT *bw);
	FRESULT (*f_lseek)(FIL *fp, FSIZE_t ofs);
	FRESULT (*f_truncate)(FIL *fp);
	FRESULT (*f_sync)(FIL *fp);
	FRESULT (*f_opendir)(DIR *dp, const TCHAR *path);
	FRESULT (*f_closedir)(DIR *dp);
	FRESULT (*f_readdir)(DIR *dp, FILINFO *fno);
	FRESULT (*f_stat)(const TCHAR *path, FILINFO *fno);
	FRESULT (*f_unlink)(const TCHAR *path);
	FRESULT (*f_mkdir)(const TCHAR *path);
	FRESULT (*f_getfree)(const TCHAR *path, DWORD *nclst, FATFS **fatfs);

	FATFS *fs;

	// Console
	void (*console_putc)(int ch);
	int  (*console_getc)(void);

	// PWM convenience wrappers over timer_pwm_*
	int  (*pwm_init)(int timer, uint32_t freq_hz);
	void (*pwm_set)(int timer, int channel, uint32_t value);
	void (*pwm_set_u16)(int timer, int channel, uint16_t duty);
	void (*pwm_disable)(int timer);

	// Display / drawing in loader flash
	void (*screen_clear)(uint8_t color);
	void (*screen_pixel)(int x, int y, uint8_t color);
	void (*screen_line)(int x0, int y0, int x1, int y1, uint8_t color);
	void (*screen_fill_rect)(int x, int y, int width, int height, uint8_t color);
	void (*screen_text)(int x, int y, const char *text, uint8_t color);
	void (*screen_set_color)(uint8_t index, uint8_t r, uint8_t g, uint8_t b);
	void (*screen_set_default_palette)(void);
	const uint8_t *font8x8;

	// FreeRTOS thin task API
	int  (*task_create)(const char *name,
		void (*entry)(void *),
		void *arg,
		void *stack_buffer,
		uint32_t stack_size_bytes,
		int priority,
		loader_task_t *out_handle);
	void (*task_delete)(loader_task_t handle);
	void (*task_yield)(void);
	void (*task_delay_ms)(uint32_t ms);

	// Next command after application return (empty = default app)
	int  (*set_return_command)(const char *cmdline);

	// GT911 touch controller
	void (*gt911_reset)(void);
	void (*gt911_get_multitouch)(multitouch_t *mt);
	int  (*gt911_probe)(void);
	int  (*gt911_read_regs)(uint16_t reg, uint8_t *buf, uint8_t len);

	// USB keyboard/joystick input events (API version 7; joystick events are
	// API version 8). Non-blocking read of up to max_events oldest events;
	// returns the number copied. If events is NULL the queue is cleared and
	// 0 is returned.
	int  (*kbd_read_events)(uint32_t *events, int max_events);
} loader_api_t;

#define LOADER ((const loader_api_t *)(uintptr_t)LOADER_API_ADDR)

#endif
