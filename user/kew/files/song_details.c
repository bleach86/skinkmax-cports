/*
 * kew on Skink Max: the song's details, where its cover would be. Skink
 * Max's kew shows no covers (patches/no-cover.patch), so the track view's
 * space for one says what is playing the song instead: the sound card
 * (the Sound Blaster 16 for recordings, the Gravis Ultrasound for
 * modules, the OPL3 for AdLib music), the format of its sound (AAC or
 * Apple Lossless, not M4A, the box either comes in), and for a
 * recording its sound and bit rate, for a module its channels.
 *
 * A recording's bit rate is what says how good it is. In a lossy format
 * (MP3, AAC, Vorbis, Opus) that is the file's own. In a lossless one
 * (FLAC, WAV, AIFF, Apple Lossless) the file's says only how well it
 * packed: what plays is the sound as recorded, so the rate shown is that
 * sound's, its sample rate, bit depth and channels multiplied: 1411 kb/s
 * for a CD's. Bit depth is shown only there: lossy sound has none. The
 * file says all of these (song_props.cpp).
 *
 * Drawn again with the progress bar, a few times a second: the rate and
 * what a chip's player says of the song are known only once it plays.
 * Only cells that change reach the terminal.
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

#include "song_details.h"

#include "common_ui.h"
#include "sound/chip.h"

#include <chipplay.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define LINES 4
#define LABEL_WIDTH 11

/* The song last asked about: its chip, or what its file says of its sound
   (bits 0: lossy, or not known). Finding them reads the file */
static char known_path[KEW_PATH_MAX];
static char known_format[32];
static int known_kind, known_rate, known_channels, known_bits, known_kbps;

static void know(const char *path)
{
        if (!strcmp(known_path, path))
                return;
        snprintf(known_path, sizeof(known_path), "%s", path);
        known_kind = chip_kind(path);
        known_rate = known_channels = known_bits = known_kbps = 0;
        known_format[0] = '\0';
        if (!known_kind &&
            song_props(path, &known_rate, &known_channels, &known_bits,
                       &known_kbps, known_format, sizeof(known_format)) < 0)
                known_rate = known_channels = known_bits = known_kbps = 0;
}

/* The file's extension in capitals: "FLAC" */
static void extension(const char *path, char *out, size_t n)
{
        const char *slash = strrchr(path, '/');
        const char *dot = strrchr(slash ? slash : path, '.');
        size_t i;

        out[0] = '\0';
        if (!dot || !dot[1])
                return;
        snprintf(out, n, "%s", dot + 1);
        for (i = 0; out[i]; i++)
                out[i] = (char)toupper((unsigned char)out[i]);
}

void draw_song_details(const Model *model, k_Rect region, DrawBuffer *buf)
{
        const UISettings *ui = &model->state.settings;
        const SongData *song = model->songdata;
        const char *labels[LINES] = {"Plays on", "Format", "", ""};
        char values[LINES][96] = {{0}};
        char type[96] = "";
        int channels = 0, kind, i, row;
        CellStyle label_style, value_style;

        if (!model->songdata_ok || !song || region.height < LINES ||
            region.width <= LABEL_WIDTH)
                return;

        know(song->file_path);
        kind = chip_song_details(song->file_path, type, sizeof(type), &channels);
        if (!kind)
                kind = known_kind;

        snprintf(values[0], sizeof(values[0]), "%s",
                 kind == CHIP_GUS   ? "Gravis Ultrasound"
                 : kind == CHIP_OPL ? "OPL3"
                                    : "Sound Blaster 16");
        /* as the chip's player names it, or the format of the sound in the
           file; the file's extension only if neither says */
        if (type[0])
                snprintf(values[1], sizeof(values[1]), "%s", type);
        else if (known_format[0])
                snprintf(values[1], sizeof(values[1]), "%s", known_format);
        else
                extension(song->file_path, values[1], sizeof(values[1]));

        if (kind) {
                if (channels > 0) {
                        labels[2] = "Channels";
                        snprintf(values[2], sizeof(values[2]), "%d", channels);
                }
        } else if (known_rate > 0 && known_channels > 0) {
                char khz[16], sides[24];

                if (known_rate % 1000)
                        snprintf(khz, sizeof(khz), "%.1f kHz", known_rate / 1000.0);
                else
                        snprintf(khz, sizeof(khz), "%d kHz", known_rate / 1000);
                if (known_channels == 1)
                        snprintf(sides, sizeof(sides), "mono");
                else if (known_channels == 2)
                        snprintf(sides, sizeof(sides), "stereo");
                else
                        snprintf(sides, sizeof(sides), "%d channels", known_channels);

                labels[2] = "Audio";
                if (known_bits > 0) {
                        snprintf(values[2], sizeof(values[2]), "%s, %d bit, %s", khz,
                                 known_bits, sides);
                        labels[3] = "Bit rate";
                        snprintf(values[3], sizeof(values[3]), "%d kb/s",
                                 (int)(((long long)known_rate * known_bits *
                                        known_channels + 500) / 1000));
                } else {
                        snprintf(values[2], sizeof(values[2]), "%s, %s", khz, sides);
                        /* the sound's, or else the whole file's, which
                           counts its cover and tags too */
                        int kbps = known_kbps > 0 ? known_kbps : song->avg_bit_rate;

                        if (kbps > 0) {
                                labels[3] = "Bit rate";
                                snprintf(values[3], sizeof(values[3]), "%d kb/s",
                                         kbps);
                        }
                }
        }

        label_style = cell_style_from_theme(ui->theme.trackview_time);
        value_style = cell_style_from_theme(ui->theme.trackview_artist);
        row = region.row + (region.height - LINES) / 2;
        /* every line, the empty ones too: the song before may have had more */
        for (i = 0; i < LINES; i++) {
                draw_buffer_set_string_truncated(buf, row + i, region.col, labels[i],
                                                 LABEL_WIDTH, label_style);
                draw_buffer_set_string_truncated(buf, row + i,
                                                 region.col + LABEL_WIDTH, values[i],
                                                 region.width - LABEL_WIDTH,
                                                 value_style);
        }
}
