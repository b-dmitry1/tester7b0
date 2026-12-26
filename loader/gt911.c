#include "board.h"
#include "gt911.h"

static uint8_t gt911_write_reg(uint16_t reg, uint8_t data)
{
	uint8_t cmd[] = { (uint8_t)(reg >> 8), (uint8_t)(reg & 0xFF), data };
	return i2c_transfer(2, GT911_ADDR, cmd, 3, 0, 0, 0) >= 0;
}

static uint8_t gt911_read_reg(uint16_t reg, uint8_t *buf, uint8_t len)
{
	uint8_t reg_addr[] = { (uint8_t)(reg >> 8), (uint8_t)(reg & 0xFF) };
	return i2c_transfer(2, GT911_ADDR, reg_addr, 2, buf, len, 0) >= 0;
}

void gt911_reset(void)
{
	uint8_t dummy = 0;

	i2c_open(2, I2C_SPEED_100K);

	// INT = 0, RST = 0
	pin_conf_output(PC0);
	pin_low(PC0);
	pin_conf_output(PC1);
	pin_low(PC1);

	msleep(15);

	// RST = 1
	pin_high(PC1);
	msleep(10);

	// INT -> input floating
	pin_conf_input_float(PC0);
	msleep(50);

	gt911_read_reg(GT911_REG_STATUS, &dummy, 1);
	gt911_write_reg(GT911_REG_STATUS, 0x00);
}

int gt911_probe(void)
{
	uint8_t buf[7];
	int i;

	if (!gt911_read_reg(0x8047, buf, 7))
		return 0;

	for (i = 0; i < 7; i++)
		if (buf[i] != 0x00 && buf[i] != 0xFF)
			return 1;

	return 0;
}

int gt911_read_regs(uint16_t reg, uint8_t *buf, uint8_t len)
{
	if (!buf || len == 0)
		return 0;

	return gt911_read_reg(reg, buf, len) ? 1 : 0;
}

void gt911_get_multitouch(multitouch_t *mt)
{
	uint8_t status = 0;
	uint8_t raw[14];

	if (!mt)
		return;

	mt->count = 0;

	if (!gt911_read_reg(GT911_REG_STATUS, &status, 1))
		return;

	if (status & 0x80)
	{
		uint8_t touches = status & 0x0F;
		if (touches > 2)
			touches = 2;

		if (touches > 0)
		{
			uint8_t bytes_to_read = (touches == 1) ? 6 : 14;

			if (gt911_read_reg(GT911_REG_POINT1, raw, bytes_to_read))
			{
				mt->count = touches;
				for (uint8_t i = 0; i < touches; i++)
				{
					uint8_t offset = i * 8;
					mt->points[i].id = raw[offset];
					mt->points[i].x = (uint16_t)raw[offset + 1] | ((uint16_t)raw[offset + 2] << 8);
					mt->points[i].y = (uint16_t)raw[offset + 3] | ((uint16_t)raw[offset + 4] << 8);
				}
			}
		}

		gt911_write_reg(GT911_REG_STATUS, 0x00);
	}
}
