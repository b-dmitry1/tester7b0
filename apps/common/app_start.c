#include <stdint.h>
#include "loader_api.h"

extern unsigned long _sidata;
extern unsigned long _sdata;
extern unsigned long _edata;
extern unsigned long _sbss;
extern unsigned long _ebss;
extern unsigned long _image_end;
extern unsigned long _estack;

extern void (*__preinit_array_start[])(void);
extern void (*__preinit_array_end[])(void);
extern void (*__init_array_start[])(void);
extern void (*__init_array_end[])(void);

extern int main(int argc, char **argv);

void app_start(int argc, char **argv);

void *__dso_handle __attribute__((weak)) = 0;

__attribute__((section(".app_header"), used, aligned(8)))
const app_header_t app_header =
{
	.magic = APP_MAGIC,
	.format_version = APP_FORMAT_VERSION,
	.header_size = sizeof(app_header_t),
	.api_version = APP_API_VERSION,
	.entry = (uint32_t)(uintptr_t)&app_start,
	.image_size = (uint32_t)(uintptr_t)&_image_end,
	.stack_top = (uint32_t)(uintptr_t)&_estack,
	.flags = 0,
	.reserved = 0,
};

void app_start(int argc, char **argv)
{
	unsigned long *src, *dst;
	void (**ctor)(void);

	for (src = &_sidata, dst = &_sdata; dst < &_edata; )
	{
		*(dst++) = *(src++);
	}

	for (dst = &_sbss; dst < &_ebss; )
	{
		*(dst++) = 0;
	}

	for (ctor = __preinit_array_start; ctor < __preinit_array_end; ++ctor)
	{
		(*ctor)();
	}

	for (ctor = __init_array_start; ctor < __init_array_end; ++ctor)
	{
		(*ctor)();
	}

	main(argc, argv);
}
