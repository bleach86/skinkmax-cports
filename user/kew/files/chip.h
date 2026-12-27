/*
 * kew on Skink Max: music the GUS and the OPL3 play themselves
 * (libchipplay), as one of kew's decoders. See chip.c.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#ifndef KEW_CHIP_H
#define KEW_CHIP_H

#include <miniaudio.h>
#include <stdbool.h>

#include "loader/songdatatype.h"

/* The decoder: a data source of silence, kept to the chip's time, that
   starts the song on the chip as it's first read and ends with it */
typedef struct {
        ma_data_source_base base;
        int kind;
        char *path;
        ma_uint64 cursor;   /* frames handed out */
        ma_uint64 length;   /* frames; 0 if not known, or it never ends */
        int length_ms;      /* as chip_info gives it; -1 not known */
        int state;          /* on the chip yet, playing, or done */
        long long start_ns; /* when the song started, moved on by pauses */
        long long pause_ns; /* when kew paused, or 0 */
} ma_chip;

/* Whether a chip plays the file at path, its first bytes read */
bool chip_is_music(const char *path);
/* Whether a chip may play a file of this name: for library entries,
   already found by chip_is_music */
bool chip_is_music_name(const char *name);

/* The tags kew shows for path, and its length: what extractTags gives
   for other files (-1: no cover in the file) */
int chip_extract_tags(const char *path, TagSettings *tags, double *duration);

ma_result chip_decoder_init(const char *path,
                            const ma_decoding_backend_config *config,
                            void *decoder);
void chip_decoder_uninit(void *decoder);
ma_result chip_decoder_get_data_format(ma_data_source *source,
                                       ma_format *format, ma_uint32 *channels,
                                       ma_uint32 *sample_rate,
                                       ma_channel *channel_map,
                                       size_t channel_map_cap);
ma_result chip_decoder_seek(void *decoder, long long frame,
                            ma_seek_origin origin);
ma_result chip_decoder_get_cursor(void *decoder, long long *cursor);
void chip_get_file_info(const char *path, ma_format *format,
                        ma_uint32 *channels, ma_uint32 *sample_rate,
                        ma_channel *channel_map);

/* The spectrum's samples, from what the chips are playing. Whether it can
   be shown at all: not where the card can't record */
void chip_update_visualizer(void);
bool chip_has_visualizer(void);

/* The chip playing path now (libchipplay's CHIP_GUS or CHIP_OPL), with
   the format as its player names it and the module's channels (0 if it
   has none); 0 if no chip is playing it */
int chip_song_details(const char *path, char *type, size_t n, int *channels);

/* kew paused, stopped or playing again, and its volume (1.0: full) */
void chip_pause_all(bool paused);
void chip_volume_all(float volume);

#endif
