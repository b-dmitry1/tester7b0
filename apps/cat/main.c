#include <stdint.h>
#include "loader_api.h"

#define CAT_BUF_SIZE 256

int main(int argc, char **argv)
{
	FIL fil;
	FRESULT res;
	UINT br;
	char buf[CAT_BUF_SIZE];

	if (LOADER->version < APP_API_VERSION)
	{
		LOADER->printf("Loader API is too old\n");
		return 1;
	}

	if (argc != 2)
	{
		LOADER->printf("Usage: cat FILE\n");
		return 1;
	}

	res = LOADER->f_open(&fil, argv[1], FA_READ);
	if (res != FR_OK)
	{
		LOADER->printf("Cannot open %s (error %d)\n", argv[1], (int)res);
		return 1;
	}

	for (;;)
	{
		res = LOADER->f_read(&fil, buf, sizeof(buf), &br);
		if (res != FR_OK)
		{
			LOADER->printf("Read error %d\n", (int)res);
			LOADER->f_close(&fil);
			return 1;
		}

		if (br == 0)
			break;

		for (UINT i = 0; i < br; i++)
			LOADER->console_putc((unsigned char)buf[i]);
	}

	LOADER->f_close(&fil);
	return 0;
}
