/*
 * patchload.c: a GUS patch file's samples, as playmidi's gus_load reads
 * them for Linux's OSS GUS synth (playmidi 2.4, patchload.c), 16-bit
 * samples kept 16-bit.
 *
 * Copyright (C) 1994-1996 Nathan I. Laredo
 * Some of this code was adapted from code written by Hannu Solovainen
 *
 * This program is modifiable/redistributable under the terms
 * of the GNU General Public Licence.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 *
 * Skink Max: the samples come back as patch_info records for
 * guswave_load_patch, rather than written to /dev/sequencer, and their wave
 * data stays in the file, for recordings.c to read, every field checked
 * against the file's length (the files are a user's). The reverb option is
 * gone. Drums lose their loops, sustain and envelopes, as TiMidity
 * loads them (TiMidity++ 2.14.0, instrum.c: a drum set's strip_loop and
 * strip_envelope, on unless its config says otherwise; Masanao Izumo,
 * Tuukka Toivonen, GPL version 2 or later): playmidi sends drums no note
 * off, and patches made for TiMidity, as unsf's are, loop their cymbals
 * and toms until one comes.
 */

#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "synth.h"

/* A patch file this size or larger isn't read */
#define MAX_PATCH_FILE (32 << 20)

static int u16(const unsigned char *p)
{
	return p[0] | p[1] << 8;
}

static int s16(const unsigned char *p)
{
	return (short) (p[0] | p[1] << 8);
}

static int s32(const unsigned char *p)
{
	return (int) ((unsigned) p[0] | (unsigned) p[1] << 8 |
		      (unsigned) p[2] << 16 | (unsigned) p[3] << 24);
}

struct patch_file {
	int fd, users;
};

struct patch_file *patch_file_new(int fd)
{
	struct patch_file *file = malloc(sizeof(*file));

	if (file)
	{
		file->fd = fd;
		file->users = 1;
	}
	return file;
}

struct patch_file *patch_file_get(struct patch_file *file)
{
	file->users++;
	return file;
}

void patch_file_put(struct patch_file *file)
{
	if (--file->users)
		return;
	close(file->fd);
	free(file);
}

int patch_file_fd(const struct patch_file *file)
{
	return file->fd;
}

int patch_read(int fd, int instr, struct patch_sample **out)
{
	struct stat info;
	unsigned char head[0xef], sample[96];
	struct patch_sample *list;
	struct patch_info *patch;
	off_t size, offset;
	int i, nr_waveforms, master_volume, len;

	if (fstat(fd, &info) == -1 || !S_ISREG(info.st_mode) || info.st_size < 0xef ||
	    info.st_size >= MAX_PATCH_FILE)
		return -1;
	size = info.st_size;
	if (pread(fd, head, sizeof(head), 0) != sizeof(head))
		return -1;

	if (memcmp(head, "GF1PATCH110", 12) || memcmp(head + 12, "ID#000002", 10))
		return -1;
	nr_waveforms = u16(&head[85]);
	master_volume = u16(&head[87]);

	if (!(list = calloc(nr_waveforms ? nr_waveforms : 1, sizeof(*list))))
		return -1;

	offset = 0xef;

	for (i = 0; i < nr_waveforms; i++)
	{
		if (offset + 96 > size ||
		    pread(fd, sample, sizeof(sample), offset) != sizeof(sample))
			break;
		len = s32(&sample[8]);
		if (len <= 0 || len > size - offset - 96)
			break;

		offset = offset + 96;
		patch = &list[i].info;
		patch->key = GUS_PATCH;
		patch->instr_no = instr;
		patch->mode = sample[55] | WAVE_TREMOLO | WAVE_VIBRATO |
		    WAVE_SCALE;
		patch->len = len;
		patch->loop_start = s32(&sample[12]);
		patch->loop_end = s32(&sample[16]);
		patch->base_note = s32(&sample[30]);
		patch->high_note = s32(&sample[26]);
		patch->low_note = s32(&sample[22]);
		patch->base_freq = u16(&sample[20]);
		patch->detuning = s16(&sample[34]);
		patch->panning = (sample[36] - 7) * 16;

		memcpy(patch->env_rate, &sample[37], 6);
		memcpy(patch->env_offset, &sample[43], 6);

		patch->tremolo_sweep = sample[49];
		patch->tremolo_rate = sample[50];
		patch->tremolo_depth = sample[51];

		patch->vibrato_sweep = sample[52];
		patch->vibrato_rate = sample[53];
		patch->vibrato_depth = sample[54];

		patch->scale_frequency = s16(&sample[56]);
		patch->scale_factor = u16(&sample[58]);

		patch->volume = master_volume;

		/* TiMidity's strip_loop and strip_envelope, for drums */
		if (instr >= 128)
			patch->mode &= ~(WAVE_SUSTAIN_ON | WAVE_LOOPING |
			    WAVE_BIDIR_LOOP | WAVE_LOOP_BACK | WAVE_ENVELOPES);

		list[i].offset = offset;
		offset = offset + len;
	}
	if (i < nr_waveforms || nr_waveforms == 0)
	{
		free(list);
		return -1;
	}
	*out = list;
	return nr_waveforms;
}
