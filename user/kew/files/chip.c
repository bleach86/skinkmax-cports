/*
 * kew on Skink Max: music the GUS and the OPL3 play themselves
 * (libchipplay: modules on the GUS, AdLib music and OPL2 and OPL3 VGM
 * recordings on the OPL3), as one of kew's decoders. The chip makes the
 * sound, so the decoder gives kew silence, at the pace the song plays so
 * that kew's buffer stays as short as LEAD_MS; its first read starts the
 * song on the chip, and it ends when the song is done. kew's pause, stop
 * and volume go to the chip from playback.c and volume.c. The spectrum gets
 * the sound itself, recorded (chip_record.c).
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

#include "chip.h"

#include "audiobuffer.h"
#include "chip_record.h"
#include "common/common.h"
#include "utils/k_log.h"

#include <chipplay.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define RATE 48000
#define CHANNELS 2
/* How far the silence may run ahead of the song */
#define LEAD_MS 250
/* The spectrum's samples at a time, more than there are new each time it's
   drawn */
#define SHOWN 4096
/* The quietest volume the spectrum makes up for: below it, what 8 bits
   lose would show as bars */
#define SHOWN_VOLUME 20
/* Songs whose lengths are kept, from their tags to their decoders */
#define LENGTHS 8

/* FAILED: the chip wouldn't play it; it ends as a song of FAILED_MS of
   silence, as kew ends any song */
enum { NEW, PLAYING, FAILED, DONE };
#define FAILED_MS 500

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
/* The decoder each chip is playing for, by kind, and what its player
   says of the song */
static ma_chip *on_chip[3];
static struct chip_song on_chip_song[3];
static int volume = 100;
static bool paused, exit_set;

static struct {
        char *path;
        int length_ms;
} lengths[LENGTHS];
static int next_length;

static long long now_ns(void)
{
        struct timespec ts;

        clock_gettime(CLOCK_MONOTONIC, &ts);
        return (long long)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

static void remember_length(const char *path, int length_ms)
{
        pthread_mutex_lock(&lock);
        free(lengths[next_length].path);
        lengths[next_length].path = strdup(path);
        lengths[next_length].length_ms = length_ms;
        next_length = (next_length + 1) % LENGTHS;
        pthread_mutex_unlock(&lock);
}

static int known_length(const char *path)
{
        int i, length = -1;

        pthread_mutex_lock(&lock);
        for (i = 0; i < LENGTHS; i++)
                if (lengths[i].path && !strcmp(lengths[i].path, path))
                        length = lengths[i].length_ms;
        pthread_mutex_unlock(&lock);
        return length;
}

/* No song on a chip: the card free to play at another rate */
static void off_chip(int kind)
{
        on_chip[kind] = NULL;
        chip_record_close();
}

int chip_song_details(const char *path, char *type, size_t n, int *channels)
{
        int k, kind = 0;

        pthread_mutex_lock(&lock);
        for (k = CHIP_GUS; k <= CHIP_OPL; k++)
                if (on_chip[k] && !strcmp(on_chip[k]->path, path)) {
                        kind = k;
                        snprintf(type, n, "%s", on_chip_song[k].type);
                        *channels = on_chip_song[k].channels;
                }
        pthread_mutex_unlock(&lock);
        return kind;
}

/* kew leaving: the chips quiet and closed for other programs */
static void close_all(void)
{
        pthread_mutex_lock(&lock);
        chip_close(CHIP_GUS);
        chip_close(CHIP_OPL);
        off_chip(CHIP_GUS);
        off_chip(CHIP_OPL);
        pthread_mutex_unlock(&lock);
}

bool chip_is_music(const char *path)
{
        return chip_kind(path) != 0;
}

bool chip_is_music_name(const char *name)
{
        return chip_kind_name(name, 0) || chip_kind_name(name, 1);
}

int chip_extract_tags(const char *path, TagSettings *tags, double *duration)
{
        const char *base = strrchr(path, '/'), *dot;
        char *title = NULL, *author = NULL;
        int length = -1;

        memset(tags, 0, sizeof(*tags));
        *duration = 0.0;
        if (chip_info(chip_kind(path), path, &length, &title, &author) < 0)
                length = -1;

        if (title && *title) {
                snprintf(tags->title, sizeof(tags->title), "%s", title);
        } else {
                /* Its name, without the extension */
                base = base ? base + 1 : path;
                dot = strrchr(base, '.');
                snprintf(tags->title, sizeof(tags->title), "%.*s",
                         (int)(dot && dot != base ? dot - base : (long)strlen(base)),
                         base);
        }
        if (author)
                snprintf(tags->artist, sizeof(tags->artist), "%s", author);
        free(title);
        free(author);

        if (length > 0)
                *duration = length / 1000.0;
        remember_length(path, length);
        return -1;
}

/* ------------------------------------------------------- the decoder */

static ma_result chip_read(ma_data_source *source, void *out, ma_uint64 count,
                           ma_uint64 *read)
{
        ma_chip *c = (ma_chip *)source;
        ma_uint64 due = 0;
        int k;

        if (read)
                *read = 0;

        pthread_mutex_lock(&lock);
        if (c->state == NEW) {
                struct chip_song song;
                char err[256];

                /* One song at a time: another one playing is done */
                for (k = CHIP_GUS; k <= CHIP_OPL; k++)
                        if (on_chip[k] && on_chip[k] != c) {
                                chip_stop(k);
                                on_chip[k]->state = DONE;
                                off_chip(k);
                        }
                if (!exit_set) {
                        atexit(close_all);
                        exit_set = true;
                }
                chip_volume(c->kind, volume);
                c->start_ns = now_ns();
                c->pause_ns = 0;
                if (chip_start(c->kind, c->path, &song, err, sizeof(err)) < 0) {
                        k_log("chip: %s: %s", c->path, err);
                        set_error_message(err);
                        c->state = FAILED;
                } else {
                        on_chip[c->kind] = c;
                        on_chip_song[c->kind] = song;
                        c->state = PLAYING;
                }
        }
        pthread_mutex_unlock(&lock);

        for (;;) {
                long long played_ms;
                bool done = true;

                pthread_mutex_lock(&lock);
                if (c->state == PLAYING) {
                        played_ms = (now_ns() - c->start_ns) / 1000000;
                        if (chip_done(c->kind, c->length_ms, (int)played_ms)) {
                                chip_stop(c->kind);
                                if (on_chip[c->kind] == c)
                                        off_chip(c->kind);
                                c->state = DONE;
                        } else {
                                due = (ma_uint64)(played_ms + LEAD_MS) * RATE / 1000;
                                done = false;
                        }
                } else if (c->state == FAILED) {
                        if (c->cursor < (ma_uint64)FAILED_MS * RATE / 1000) {
                                due = (ma_uint64)FAILED_MS * RATE / 1000;
                                done = false;
                        }
                }
                pthread_mutex_unlock(&lock);

                if (done)
                        return MA_AT_END;
                if (due > c->cursor)
                        break;
                struct timespec ts = {0, 10 * 1000000};
                nanosleep(&ts, NULL);
        }

        if (count > due - c->cursor)
                count = due - c->cursor;
        if (out)
                memset(out, 0, (size_t)count * CHANNELS * sizeof(float));
        c->cursor += count;
        if (read)
                *read = count;
        return MA_SUCCESS;
}

static ma_result chip_seek(ma_data_source *source, ma_uint64 frame)
{
        ma_chip *c = (ma_chip *)source;

        /* Only to the start: the song played again */
        if (frame != 0)
                return MA_NOT_IMPLEMENTED;
        pthread_mutex_lock(&lock);
        if (on_chip[c->kind] == c) {
                chip_stop(c->kind);
                off_chip(c->kind);
        }
        c->state = NEW;
        c->cursor = 0;
        pthread_mutex_unlock(&lock);
        return MA_SUCCESS;
}

static ma_result chip_format(ma_data_source *source, ma_format *format,
                             ma_uint32 *channels, ma_uint32 *sample_rate,
                             ma_channel *channel_map, size_t channel_map_cap)
{
        (void)source;
        if (format)
                *format = ma_format_f32;
        if (channels)
                *channels = CHANNELS;
        if (sample_rate)
                *sample_rate = RATE;
        if (channel_map)
                ma_channel_map_init_standard(ma_standard_channel_map_default,
                                             channel_map, channel_map_cap,
                                             CHANNELS);
        return MA_SUCCESS;
}

static ma_result chip_cursor(ma_data_source *source, ma_uint64 *cursor)
{
        *cursor = ((ma_chip *)source)->cursor;
        return MA_SUCCESS;
}

static ma_result chip_length(ma_data_source *source, ma_uint64 *length)
{
        *length = ((ma_chip *)source)->length;
        return MA_SUCCESS;
}

static ma_data_source_vtable chip_vtable = {
    chip_read, chip_seek, chip_format, chip_cursor, chip_length, NULL, 0};

ma_result chip_decoder_init(const char *path,
                            const ma_decoding_backend_config *config,
                            void *decoder)
{
        ma_chip *c = (ma_chip *)decoder;
        ma_data_source_config ds = ma_data_source_config_init();
        ma_result result;
        char err[256];

        (void)config;
        memset(c, 0, sizeof(*c));
        c->kind = chip_kind(path);
        if (!c->kind)
                return MA_INVALID_FILE;
        /* Another program playing on the chip: kew skips the song, as one
           it can't open */
        if (!chip_free(c->kind, err, sizeof(err))) {
                k_log("chip: %s: %s", path, err);
                return MA_BUSY;
        }
        ds.vtable = &chip_vtable;
        result = ma_data_source_init(&ds, &c->base);
        if (result != MA_SUCCESS)
                return result;
        c->path = strdup(path);
        if (!c->path)
                return MA_OUT_OF_MEMORY;
        c->state = NEW;
        c->length_ms = known_length(path);
        if (c->length_ms > 0)
                c->length = (ma_uint64)c->length_ms * RATE / 1000;
        return MA_SUCCESS;
}

void chip_decoder_uninit(void *decoder)
{
        ma_chip *c = (ma_chip *)decoder;

        pthread_mutex_lock(&lock);
        if (c->kind && on_chip[c->kind] == c) {
                chip_close(c->kind);
                off_chip(c->kind);
        }
        pthread_mutex_unlock(&lock);
        ma_data_source_uninit(&c->base);
        free(c->path);
        c->path = NULL;
}

ma_result chip_decoder_get_data_format(ma_data_source *source,
                                       ma_format *format, ma_uint32 *channels,
                                       ma_uint32 *sample_rate,
                                       ma_channel *channel_map,
                                       size_t channel_map_cap)
{
        return chip_format(source, format, channels, sample_rate, channel_map,
                           channel_map_cap);
}

ma_result chip_decoder_seek(void *decoder, long long frame,
                            ma_seek_origin origin)
{
        (void)origin;
        return chip_seek(decoder, frame < 0 ? 0 : (ma_uint64)frame);
}

ma_result chip_decoder_get_cursor(void *decoder, long long *cursor)
{
        *cursor = (long long)((ma_chip *)decoder)->cursor;
        return MA_SUCCESS;
}

void chip_get_file_info(const char *path, ma_format *format,
                        ma_uint32 *channels, ma_uint32 *sample_rate,
                        ma_channel *channel_map)
{
        (void)path;
        chip_format(NULL, format, channels, sample_rate, channel_map,
                    MA_MAX_CHANNELS);
}

/* ----------------------------------------------------- kew's controls */

void chip_pause_all(bool on)
{
        int k;

        pthread_mutex_lock(&lock);
        if (on != paused) {
                paused = on;
                for (k = CHIP_GUS; k <= CHIP_OPL; k++) {
                        ma_chip *c = on_chip[k];

                        if (!c)
                                continue;
                        chip_pause(k, on);
                        if (on) {
                                c->pause_ns = now_ns();
                        } else if (c->pause_ns) {
                                c->start_ns += now_ns() - c->pause_ns;
                                c->pause_ns = 0;
                        }
                }
        }
        pthread_mutex_unlock(&lock);
}

void chip_volume_all(float v)
{
        int percent = (int)(v * 100.0f + 0.5f);

        if (percent > 100)
                percent = 100;
        if (percent < 0)
                percent = 0;
        pthread_mutex_lock(&lock);
        volume = percent;
        chip_volume(CHIP_GUS, percent);
        chip_volume(CHIP_OPL, percent);
        pthread_mutex_unlock(&lock);
}

/* ----------------------------------------------------- the spectrum */

bool chip_has_visualizer(void)
{
        return chip_record_available();
}

/* As loud as the song is, whatever kew's volume, as for other music */
void chip_update_visualizer(void)
{
        static float samples[SHOWN];
        float gain;
        int i, n;

        /* A song being put on a chip has the lock for a while */
        if (pthread_mutex_trylock(&lock) != 0)
                return;
        if ((on_chip[CHIP_GUS] || on_chip[CHIP_OPL]) && !paused) {
                gain = 100.0f / (volume > SHOWN_VOLUME ? volume : SHOWN_VOLUME);
                do {
                        n = chip_record_read(samples, SHOWN, RATE);
                        for (i = 0; i < n; i++)
                                samples[i] *= gain;
                        if (n < 0)
                                reset_audio_buffer();
                        else
                                add_visualizer_samples(samples, n, RATE);
                } while (n == SHOWN);
        }
        pthread_mutex_unlock(&lock);
}
