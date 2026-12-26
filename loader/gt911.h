#ifndef GT911_H
#define GT911_H

#include <stdint.h>
#include "loader_api.h"

#define GT911_ADDR          0x5D
#define GT911_REG_STATUS    0x814E
#define GT911_REG_POINT1    0x814F

void gt911_reset(void);
int  gt911_probe(void);
int  gt911_read_regs(uint16_t reg, uint8_t *buf, uint8_t len);
void gt911_get_multitouch(multitouch_t *mt);

#endif
