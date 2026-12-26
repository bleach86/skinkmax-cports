/*
 * Skink Max: where OpenTitus finds the player's game, and its music.
 *
 * The game is the player's own Titus the Fox for DOS: its TITUS folder,
 * copied into $XDG_DATA_HOME/opentitus (~/.local/share/opentitus). The
 * game runs in that folder, so its titus.conf's paths (TITUS/...) are
 * from there; a titus.conf of the player's own there is read in place of
 * the package's.
 *
 * The music is the AdLib music in the game's program, TITUS/FOX.COM: its
 * 18749 bytes at 28677 in the program unpacked (opl/opl_readme.txt), the
 * file upstream ships as music.bin. FOX.COM is packed: a stub, then from
 * 0x316 the program in SQZ's LZW, as the game's other files are, unpacked
 * here with the game's own sqz.c.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or (at
 * your option) any later version.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "skinkmax.h"

#define DATA_DIR "opentitus"
#define SYSTEM_CONFIG "/usr/share/titus/titus.conf"

#define FOX_COM "TITUS/FOX.COM"
#define FOX_COM_SIZE 44389
#define FOX_SQZ 0x316
#define FOX_EXE_SIZE 63985
#define MUSIC_OFFSET 28677
#define MUSIC_SIZE 18749

/* sqz.c's: the bytes unpacked, or an error's TITUS_ERROR_ */
int lzw_decode(unsigned char *input, int in_len, unsigned char *output,
			   int out_len);

const char *skinkmax_config(void)
{
	static char dir[4096];
	const char *xdg = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
	struct stat st;

	if (xdg && *xdg)
		snprintf(dir, sizeof(dir), "%s/" DATA_DIR, xdg);
	else
		snprintf(dir, sizeof(dir), "%s/.local/share/" DATA_DIR,
				 home ? home : "");
	if (chdir(dir) < 0 || stat("TITUS", &st) < 0)
	{
		fprintf(stderr,
				"titus: no game: copy your Titus the Fox's TITUS folder into "
				"%s\n",
				dir);
		return NULL;
	}
	return access("titus.conf", R_OK) == 0 ? "titus.conf" : SYSTEM_CONFIG;
}

int skinkmax_music(unsigned char **data)
{
	unsigned char *com = NULL, *exe = NULL;
	FILE *f = fopen(FOX_COM, "rb");
	long n;
	int out_len;

	*data = NULL;
	if (!f)
	{
		fprintf(stderr, "titus: no %s: no music\n", FOX_COM);
		return -1;
	}
	fseek(f, 0, SEEK_END);
	n = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (n != FOX_COM_SIZE || !(com = malloc((size_t)n)) ||
		fread(com, 1, (size_t)n, f) != (size_t)n)
		goto unknown;
	/* the SQZ header: LZW's type, the unpacked size */
	out_len = (com[FOX_SQZ] & 0x0f) << 16 | com[FOX_SQZ + 3] << 8 |
			  com[FOX_SQZ + 2];
	if (com[FOX_SQZ + 1] != 0x10 || out_len != FOX_EXE_SIZE ||
		!(exe = malloc(FOX_EXE_SIZE)) ||
		lzw_decode(com + FOX_SQZ + 4, (int)n - FOX_SQZ - 4, exe,
				   FOX_EXE_SIZE) != FOX_EXE_SIZE ||
		exe[0] != 'M' || exe[1] != 'Z' || !(*data = malloc(MUSIC_SIZE)))
		goto unknown;
	memcpy(*data, exe + MUSIC_OFFSET, MUSIC_SIZE);
	free(exe);
	free(com);
	fclose(f);
	return MUSIC_SIZE;
unknown:
	fprintf(stderr, "titus: %s isn't the one known: no music\n", FOX_COM);
	free(exe);
	free(com);
	fclose(f);
	return -1;
}
