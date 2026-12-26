#include <stdint.h>
#include "loader_api.h"

int main(int argc, char **argv)
{
	DIR dir;
	FILINFO fno;
	const char *path = "/";

	if (LOADER->version < APP_API_VERSION)
	{
		LOADER->printf("Loader API is too old\n");
		return 1;
	}

	if (argc > 2)
	{
		LOADER->printf("Usage: ls [path]\n");
		return 1;
	}

	if (argc > 1)
		path = argv[1];

	if (LOADER->f_opendir(&dir, path) != FR_OK)
	{
		LOADER->printf("Cannot open %s\n", path);
		return 1;
	}

	while (LOADER->f_readdir(&dir, &fno) == FR_OK && fno.fname[0] != 0)
	{
		if (fno.fattrib & AM_DIR)
			LOADER->printf("%-12s <DIR>\n", fno.fname);
		else
			LOADER->printf("%-12s %ld\n", fno.fname, (long)fno.fsize);
	}

	LOADER->f_closedir(&dir);
	return 0;
}
