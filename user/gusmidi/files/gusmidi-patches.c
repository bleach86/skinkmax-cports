/*
 * gusmidi-patches: the Gravis UltraSound's own MIDI patches, out of its
 * 4.11 install disks, for gusmidi: ULTRASND.INI and the patches into
 * ~/ultrasnd and ~/ultrasnd/midi, as Gravis's installer puts them in
 * C:\ULTRASND.
 *
 * gusmidi-patches [-d DIR] FILE...
 *
 * The FILEs are the six disks, as images (1.44 MB FAT12 floppies), or the
 * ULTRASND.001 to ULTRASND.006 on them, in any order. The six are one
 * archive, its directory near the end of ULTRASND.001: ULTRASND.001's last
 * four bytes give where it starts (six bytes before its first entry) and
 * the four eight bytes before them where it ends, with an entry of 59
 * bytes per file:
 *
 *   0   0x1c
 *   1   the file's offset in its disk's part, 32 bits
 *   5   its folder: 0xc8 the patches' (MIDI), 0xf0 the main one
 *   6   its name, 8.3, NUL-terminated in 13 bytes
 *   19  its DOS attributes
 *   20  its size in the archive, 32 bits
 *   24  its DOS time and date, 16 bits each
 *   28  the CRC-32 of its contents
 *   32  the disk it starts on, 1 to 6, and at 33 the same again
 *   34  1
 *   35  its size, 32 bits
 *   39  the rest, not needed
 *
 * A file whose two sizes are the same is stored; the rest are imploded
 * (PKWARE's Data Compression Library), and come out with blast, from
 * zlib's contrib/blast (Mark Adler). The patches are all stored;
 * ULTRASND.INI is imploded. A file can run on past the end of its disk's
 * part into the next, so the six are read as one. Every file is checked
 * against its CRC-32.
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License, version 2, as
 * published by the Free Software Foundation.
 */

#include <errno.h>
#include <fcntl.h>
#include <pwd.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "blast.h"

#define PARTS 6
#define ENTRY 59
#define FLOPPY_MAX (4 << 20)	/* larger than any floppy image */

static uint8_t *part[PARTS];
static size_t part_len[PARTS];
/* The six as one, and where each starts in it */
static uint8_t *all;
static size_t all_len, part_at[PARTS];

static uint32_t u32(const uint8_t *p)
{
	return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

static unsigned u16(const uint8_t *p)
{
	return p[0] | p[1] << 8;
}

static uint32_t crc32(const uint8_t *p, size_t n)
{
	static uint32_t table[256];
	uint32_t c = 0xffffffff;

	if (!table[1])
		for (uint32_t i = 0; i < 256; i++) {
			uint32_t t = i;
			for (int k = 0; k < 8; k++)
				t = t & 1 ? 0xedb88320 ^ (t >> 1) : t >> 1;
			table[i] = t;
		}
	while (n--)
		c = table[(c ^ *p++) & 0xff] ^ (c >> 8);
	return ~c;
}

static uint8_t *read_file(const char *path, size_t *len)
{
	struct stat st;
	uint8_t *buf;
	ssize_t n;
	size_t got = 0;
	int fd = open(path, O_RDONLY | O_CLOEXEC);

	if (fd < 0 || fstat(fd, &st) || !S_ISREG(st.st_mode) ||
	    st.st_size <= 0 || st.st_size > FLOPPY_MAX ||
	    !(buf = malloc(st.st_size))) {
		if (fd >= 0)
			close(fd);
		return NULL;
	}
	while (got < (size_t)st.st_size && (n = read(fd, buf + got, st.st_size - got)) > 0)
		got += n;
	close(fd);
	if (got != (size_t)st.st_size) {
		free(buf);
		return NULL;
	}
	*len = got;
	return buf;
}

/* ULTRASND.00n in a FAT12 floppy's root folder: its number, its contents
   copied out; 0 if there's none */
static int from_floppy(const uint8_t *img, size_t len, uint8_t **out, size_t *out_len)
{
	unsigned bps, spc, reserved, fats, roots, spf;
	size_t root, data;

	if (len < 512 || img[510] != 0x55 || img[511] != 0xaa)
		return 0;
	bps = u16(img + 11);
	spc = img[13];
	reserved = u16(img + 14);
	fats = img[16];
	roots = u16(img + 17);
	spf = u16(img + 22);
	if (bps != 512 || !spc || !fats || !spf || !roots)
		return 0;
	root = (size_t)(reserved + fats * spf) * bps;
	data = root + (size_t)roots * 32;
	if (data > len)
		return 0;
	for (unsigned i = 0; i < roots; i++) {
		const uint8_t *e = img + root + i * 32;
		size_t size, got = 0, csize = (size_t)spc * bps;
		unsigned cl, n, steps = 0;
		uint8_t *buf;

		if (e[0] == 0)
			break;
		if (memcmp(e, "ULTRASND00", 10) || e[10] < '1' || e[10] > '0' + PARTS ||
		    (e[11] & 0x18))
			continue;
		n = e[10] - '0';
		cl = u16(e + 26);
		size = u32(e + 28);
		if (!size || size > len || !(buf = malloc(size)))
			return 0;
		/* the cluster chain, in the first FAT */
		while (got < size && cl >= 2 && cl < 0xff0 && steps++ < 4096) {
			size_t at = data + (size_t)(cl - 2) * csize, take = size - got;
			const uint8_t *fat = img + (size_t)reserved * bps + cl * 3 / 2;

			if (take > csize)
				take = csize;
			if (at + take > len || fat + 2 > img + len)
				break;
			memcpy(buf + got, img + at, take);
			got += take;
			cl = cl & 1 ? u16(fat) >> 4 : u16(fat) & 0xfff;
		}
		if (got != size) {
			free(buf);
			return 0;
		}
		*out = buf;
		*out_len = size;
		return n;
	}
	return 0;
}

static int add(const char *path)
{
	const char *base = strrchr(path, '/') ? strrchr(path, '/') + 1 : path;
	uint8_t *buf, *p;
	size_t len, plen;
	int n;

	if (!(buf = read_file(path, &len))) {
		fprintf(stderr, "gusmidi-patches: %s: can't read it, or it's too big to be one of the disks\n", path);
		return -1;
	}
	if ((n = from_floppy(buf, len, &p, &plen))) {
		free(buf);
	} else if (!strncasecmp(base, "ULTRASND.00", 11) && base[11] >= '1' &&
	           base[11] <= '0' + PARTS && !base[12]) {
		n = base[11] - '0';
		p = buf;
		plen = len;
	} else {
		fprintf(stderr, "gusmidi-patches: %s: not one of the disks, nor an ULTRASND.00n\n", path);
		free(buf);
		return -1;
	}
	free(part[n - 1]);
	part[n - 1] = p;
	part_len[n - 1] = plen;
	return 0;
}

struct mem {
	const uint8_t *p;
	size_t left;
	uint8_t *out;
	size_t got, max;
};

static unsigned mem_in(void *how, unsigned char **buf)
{
	struct mem *m = how;
	unsigned n = m->left > 65536 ? 65536 : m->left;

	*buf = (unsigned char *)m->p;
	m->p += n;
	m->left -= n;
	return n;
}

static int mem_out(void *how, unsigned char *buf, unsigned len)
{
	struct mem *m = how;

	if (len > m->max - m->got)
		return 1;
	memcpy(m->out + m->got, buf, len);
	m->got += len;
	return 0;
}

/* A file written whole under a temporary name, then renamed */
static int write_file(const char *dir, const char *name, const uint8_t *p, size_t n)
{
	char path[4096], tmp[4096];
	FILE *f;

	snprintf(path, sizeof(path), "%s/%s", dir, name);
	snprintf(tmp, sizeof(tmp), "%s/.%s.tmp", dir, name);
	if (!(f = fopen(tmp, "wbx"))) {
		if (errno != EEXIST || unlink(tmp) || !(f = fopen(tmp, "wbx")))
			return -1;
	}
	if (fwrite(p, 1, n, f) != n || fclose(f)) {
		unlink(tmp);
		return -1;
	}
	return rename(tmp, path);
}

int main(int argc, char **argv)
{
	char dir[4000], midi[4016];
	const char *home = getenv("HOME");
	const uint8_t *p1;
	uint32_t start, end;
	int opt, patches = 0, ini = 0, bad = 0;

	dir[0] = 0;
	while ((opt = getopt(argc, argv, "d:h")) != -1) {
		if (opt == 'd') {
			snprintf(dir, sizeof(dir), "%s", optarg);
		} else {
			fprintf(stderr, "usage: gusmidi-patches [-d DIR] FILE...\n"
			        "  FILE: the UltraSound 4.11 install disks' images, or their ULTRASND.001 to .006\n"
			        "  DIR: where ULTRASND.INI and midi/ go, ~/ultrasnd if not given\n");
			return opt == 'h' ? 0 : 2;
		}
	}
	if (optind == argc) {
		fprintf(stderr, "usage: gusmidi-patches [-d DIR] FILE...\n");
		return 2;
	}
	for (int i = optind; i < argc; i++)
		if (add(argv[i]))
			return 1;
	for (int i = 0; i < PARTS; i++)
		if (!part[i]) {
			fprintf(stderr, "gusmidi-patches: disk %d (ULTRASND.00%d) is missing\n", i + 1, i + 1);
			return 1;
		}

	for (int i = 0; i < PARTS; i++) {
		part_at[i] = all_len;
		all_len += part_len[i];
	}
	if (!(all = malloc(all_len)))
		return 1;
	for (int i = 0; i < PARTS; i++)
		memcpy(all + part_at[i], part[i], part_len[i]);

	p1 = part[0];
	if (part_len[0] < 16 ||
	    (start = u32(p1 + part_len[0] - 4)) + 6 > (end = u32(p1 + part_len[0] - 12)) ||
	    end > part_len[0] || (end - start - 6) % ENTRY || p1[start + 6] != 0x1c) {
		fprintf(stderr, "gusmidi-patches: ULTRASND.001 isn't from the UltraSound 4.11 disks\n");
		return 1;
	}

	if (!dir[0]) {
		if (!home || !*home) {
			struct passwd *pw = getpwuid(getuid());
			home = pw ? pw->pw_dir : NULL;
		}
		if (!home) {
			fprintf(stderr, "gusmidi-patches: no home folder; give one with -d\n");
			return 1;
		}
		snprintf(dir, sizeof(dir), "%s/ultrasnd", home);
	}
	snprintf(midi, sizeof(midi), "%s/midi", dir);
	if (mkdir(dir, 0755) && errno != EEXIST) {
		fprintf(stderr, "gusmidi-patches: %s: %s\n", dir, strerror(errno));
		return 1;
	}
	if (mkdir(midi, 0755) && errno != EEXIST) {
		fprintf(stderr, "gusmidi-patches: %s: %s\n", midi, strerror(errno));
		return 1;
	}

	for (uint32_t o = start + 6; o < end; o += ENTRY) {
		const uint8_t *e = p1 + o;
		char name[14];
		uint32_t off = u32(e + 1), csize = u32(e + 20), crc = u32(e + 28), size = u32(e + 35);
		unsigned disk = e[32];
		int is_patch = e[5] == 0xc8;
		uint8_t *buf;

		if (e[0] != 0x1c)
			break;
		memcpy(name, e + 6, 13);
		name[13] = 0;
		if (!is_patch && strcasecmp(name, "ULTRASND.INI"))
			continue;
		/* plain names only: they become files in DIR */
		if (!name[0] || strchr(name, '/') || name[0] == '.' || disk < 1 || disk > PARTS ||
		    off > part_len[disk - 1] || csize > all_len - part_at[disk - 1] - off) {
			fprintf(stderr, "gusmidi-patches: bad entry %s\n", name);
			bad++;
			continue;
		}
		if (!(buf = malloc(size ? size : 1)))
			return 1;
		if (csize == size) {
			memcpy(buf, all + part_at[disk - 1] + off, size);
		} else {
			struct mem m = { all + part_at[disk - 1] + off, csize, buf, 0, size };

			if (blast(mem_in, &m, mem_out, &m, NULL, NULL) || m.got != size) {
				fprintf(stderr, "gusmidi-patches: %s doesn't unpack\n", name);
				free(buf);
				bad++;
				continue;
			}
		}
		if (crc32(buf, size) != crc) {
			fprintf(stderr, "gusmidi-patches: %s is damaged (its CRC doesn't match)\n", name);
			free(buf);
			bad++;
			continue;
		}
		if (write_file(is_patch ? midi : dir, name, buf, size)) {
			fprintf(stderr, "gusmidi-patches: %s/%s: %s\n", is_patch ? midi : dir, name, strerror(errno));
			free(buf);
			return 1;
		}
		free(buf);
		if (is_patch)
			patches++;
		else
			ini = 1;
	}
	if (!ini) {
		fprintf(stderr, "gusmidi-patches: ULTRASND.INI isn't on the disks\n");
		bad++;
	}
	printf("%d patches and %s in %s\n", patches, ini ? "ULTRASND.INI" : "no ULTRASND.INI", dir);
	return bad ? 1 : 0;
}
