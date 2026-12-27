#include <stdio.h>
#include "loader_api.h"
#include "console.h"
#include "display.h"
#include "gt911.h"
#include "rtos_glue.h"
#include "usb_kbd.h"

extern FATFS fs;

static int loader_pwm_init(int timer, uint32_t freq_hz)
{
	return (int)timer_pwm_init(timer, freq_hz);
}

static void loader_pwm_set(int timer, int channel, uint32_t value)
{
	timer_pwm_set(timer, channel, value);
}

static void loader_pwm_set_u16(int timer, int channel, uint16_t duty)
{
	timer_pwm_set_u16(timer, channel, duty);
}

static void loader_pwm_disable(int timer)
{
	timer_disable(timer);
}

static void loader_spi_transfer(int port, pin_t cs_pin,
	const void *tx_buf, uint32_t tx_len,
	void *rx_buf, uint32_t rx_len)
{
	spi_transfer(port, cs_pin, tx_buf, tx_len, rx_buf, rx_len, 0);
}

static int loader_i2c_transfer(int port, uint8_t dev_addr,
	const void *tx_buf, uint32_t tx_len,
	void *rx_buf, uint32_t rx_len)
{
	return i2c_transfer(port, dev_addr, tx_buf, tx_len, rx_buf, rx_len, 0);
}

static int loader_i2c_write_two(int port, uint8_t dev_addr,
	const void *hdr_buf, uint32_t hdr_len,
	const void *data_buf, uint32_t data_len)
{
	return i2c_write_two(port, dev_addr, hdr_buf, hdr_len, data_buf, data_len, 0);
}

__attribute__((section(".loader_api"), used, aligned(32)))
const loader_api_t loader_api_table =
{
	.magic   = LOADER_API_MAGIC,
	.version = LOADER_API_VERSION,
	.size    = sizeof(loader_api_t),

	.msleep = msleep,
	.get_tick_count = get_tick_count,
	.select_stdio_uart = select_stdio_uart,
	.printf = printf,
	.snprintf = snprintf,

	.sysclk = &sysclk,
	.ahbclk = &ahbclk,
	.apb1clk = &apb1clk,
	.apb2clk = &apb2clk,
	.apb1timclk = &apb1timclk,
	.apb2timclk = &apb2timclk,
	.adcclk = &adcclk,
	.i2cclk = &i2cclk,
	.canclk = &canclk,
	.xtal_hz = &xtal_hz,
	.ticks = &ticks,

	.pin_conf = pin_conf,
	.pin_conf_port = pin_conf_port,
	.pin_conf_output = pin_conf_output,
	.pin_conf_opendrain = pin_conf_opendrain,
	.pin_conf_input_pullup = pin_conf_input_pullup,
	.pin_conf_input_float = pin_conf_input_float,
	.pin_conf_input_pulldown = pin_conf_input_pulldown,
	.pin_conf_analog = pin_conf_analog,
	.pin_dir_output = pin_dir_output,
	.pin_dir_input = pin_dir_input,
	.pin_select_alternate_fn = pin_select_alternate_fn,
	.pin_high = pin_high,
	.pin_low = pin_low,
	.pin_set = pin_set,
	.pin_get = pin_get,

	.uart_open = uart_open,
	.uart_close = uart_close,
	.uart_set_timeouts = uart_set_timeouts,
	.uart_send_byte = uart_send_byte,
	.uart_send = uart_send,
	.uart_send_str = uart_send_str,
	.uart_send_ln = uart_send_ln,
	.uart_send_int = uart_send_int,
	.uart_rx_count = uart_rx_count,
	.uart_blocking_recv_byte = uart_blocking_recv_byte,
	.uart_recv_byte_timeout = uart_recv_byte_timeout,
	.uart_recv_byte = uart_recv_byte,
	.uart_recv = uart_recv,

	.spi_open = spi_open,
	.spi_close = spi_close,
	.spi_transfer = loader_spi_transfer,
	.spi_is_busy = spi_is_busy,

	.i2c_open = i2c_open,
	.i2c_close = i2c_close,
	.i2c_transfer = loader_i2c_transfer,
	.i2c_write_two = loader_i2c_write_two,
	.i2c_is_busy = i2c_is_busy,

	.adc_open = adc_open,
	.adc_close = adc_close,
	.adc_read = adc_read,
	.adc_read_mv = adc_read_mv,
	.adc_start = adc_start,
	.adc_poll = adc_poll,

	.dac_open = dac_open,
	.dac_close = dac_close,
	.dac_write = dac_write,
	.dac_write_u16 = dac_write_u16,
	.dac_write_dual = dac_write_dual,

	.can_open = can_open,
	.can_close = can_close,
	.can_send = can_send,
	.can_recv = can_recv,
	.can_rx_count = can_rx_count,

	.timer_enable_irq = timer_enable_irq,
	.timer_disable_irq = timer_disable_irq,
	.timer_power_on = timer_power_on,
	.timer_power_off = timer_power_off,
	.timer_pwm_init = timer_pwm_init,
	.timer_pwm_set = timer_pwm_set,
	.timer_pwm_set_u16 = timer_pwm_set_u16,
	.timer_disable = timer_disable,

	.spi_sd_configure = spi_sd_configure,
	.spi_sd_init = spi_sd_init,
	.spi_sd_get_type = spi_sd_get_type,
	.spi_sd_read_sectors = spi_sd_read_sectors,
	.spi_sd_write_sectors = spi_sd_write_sectors,
	.spi_sd_get_sector_count = spi_sd_get_sector_count,

	.f_mount = f_mount,
	.f_open = f_open,
	.f_close = f_close,
	.f_read = f_read,
	.f_write = f_write,
	.f_lseek = f_lseek,
	.f_truncate = f_truncate,
	.f_sync = f_sync,
	.f_opendir = f_opendir,
	.f_closedir = f_closedir,
	.f_readdir = f_readdir,
	.f_stat = f_stat,
	.f_unlink = f_unlink,
	.f_mkdir = f_mkdir,
	.f_getfree = f_getfree,

	.fs = &fs,

	.console_putc = console_putc,
	.console_getc = console_getc,

	.pwm_init = loader_pwm_init,
	.pwm_set = loader_pwm_set,
	.pwm_set_u16 = loader_pwm_set_u16,
	.pwm_disable = loader_pwm_disable,

	.screen_clear = screen_clear,
	.screen_pixel = screen_pixel,
	.screen_line = screen_line,
	.screen_fill_rect = screen_fill_rect,
	.screen_text = screen_text,
	.screen_set_color = screen_set_color,
	.screen_set_default_palette = screen_set_default_palette,
	.font8x8 = &font8x8[0],

	.task_create = loader_task_create,
	.task_delete = loader_task_delete,
	.task_yield = loader_task_yield,
	.task_delay_ms = loader_task_delay_ms,

	.set_return_command = loader_set_return_command,

	.gt911_reset = gt911_reset,
	.gt911_get_multitouch = gt911_get_multitouch,
	.gt911_probe = gt911_probe,
	.gt911_read_regs = gt911_read_regs,

	.kbd_read_events = usb_kbd_read,
};
