/*
 * kew on Skink Max: the song's details, where its cover would be. Skink
 * Max's kew shows no covers (patches/no-cover.patch), so the track view's
 * space for one says what is playing the song instead: the sound card
 * (the Sound Blaster 16 for recordings, the Gravis Ultrasound for
 * modules, the OPL3 for AdLib music), the file's format, and for a
 * recording its sample rate and bit rate, for a module its channels.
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
#include "ops/playback_state.h"
#include "sound/chip.h"

#include <chipplay.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define LINES 4
#define LABEL_WIDTH 11

/* The chip for the song last asked about: finding it reads the file */
static char kind_path[KEW_PATH_MAX];
static int kind_known;

static int kind_of(const char *path)
{
        if (strcmp(kind_path, path)) {
                snprintf(kind_path, sizeof(kind_path), "%s", path);
                kind_known = chip_kind(path);
        }
        return kind_known;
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

        kind = chip_song_details(song->file_path, type, sizeof(type), &channels);
        if (!kind)
                kind = kind_of(song->file_path);

        snprintf(values[0], sizeof(values[0]), "%s",
                 kind == CHIP_GUS   ? "Gravis Ultrasound"
                 : kind == CHIP_OPL ? "OPL3"
                                    : "Sound Blaster 16");
        if (type[0])
                snprintf(values[1], sizeof(values[1]), "%s", type);
        else
                extension(song->file_path, values[1], sizeof(values[1]));

        if (kind) {
                if (channels > 0) {
                        labels[2] = "Channels";
                        snprintf(values[2], sizeof(values[2]), "%d", channels);
                }
        } else {
                int rate = get_current_sample_rate();

                if (rate > 0) {
                        labels[2] = "Rate";
                        if (rate % 1000)
                                snprintf(values[2], sizeof(values[2]), "%.1f kHz",
                                         rate / 1000.0);
                        else
                                snprintf(values[2], sizeof(values[2]), "%d kHz",
                                         rate / 1000);
                }
                if (song->avg_bit_rate > 0) {
                        labels[3] = "Bit rate";
                        snprintf(values[3], sizeof(values[3]), "%d kb/s",
                                 song->avg_bit_rate);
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
