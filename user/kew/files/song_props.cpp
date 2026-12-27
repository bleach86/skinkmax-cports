/*
 * kew on Skink Max: what a recording's file says of its sound, for the
 * song's details (song_details.c): the format the sound is in, which a
 * container's name (M4A, Ogg, WebM) doesn't say; its sample rate,
 * channels and bit rate; and, if the format is lossless (FLAC, WAV, AIFF,
 * Apple Lossless), its bit depth. From TagLib, which kew reads the tags with:
 * kew's own decoders hand every format on as 32-bit floats, so can't say.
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

#include <cstdio>
#include <cstring>

#include <taglib/aiffproperties.h>
#include <taglib/audioproperties.h>
#include <taglib/fileref.h>
#include <taglib/flacproperties.h>
#include <taglib/matroskaproperties.h>
#include <taglib/mp4properties.h>
#include <taglib/mpegproperties.h>
#include <taglib/opusproperties.h>
#include <taglib/speexproperties.h>
#include <taglib/vorbisproperties.h>
#include <taglib/wavproperties.h>

extern "C" int song_props(const char *path, int *rate, int *channels, int *bits,
                          int *kbps, char *format, size_t n)
{
        TagLib::FileRef f(path, true, TagLib::AudioProperties::Fast);
        const char *name = "";

        format[0] = '\0';
        if (f.isNull() || !f.audioProperties())
                return -1;

        TagLib::AudioProperties *p = f.audioProperties();

        *rate = p->sampleRate();
        *channels = p->channels();
        *bits = 0;
        /* the sound's own, without the cover and tags the file's size has */
        *kbps = p->bitrate();
        if (auto *flac = dynamic_cast<TagLib::FLAC::Properties *>(p)) {
                /* in its own file or in Ogg */
                name = "FLAC";
                *bits = flac->bitsPerSample();
        } else if (auto *mpeg = dynamic_cast<TagLib::MPEG::Properties *>(p)) {
                name = mpeg->layer() == 3 ? "MP3" : mpeg->layer() == 2 ? "MP2" : "MP1";
        } else if (auto *mp4 = dynamic_cast<TagLib::MP4::Properties *>(p)) {
                switch (mp4->codec()) {
                case TagLib::MP4::Properties::AAC:
                        name = "AAC";
                        break;
                case TagLib::MP4::Properties::ALAC:
                        name = "Apple Lossless";
                        *bits = mp4->bitsPerSample();
                        break;
                case TagLib::MP4::Properties::FLAC:
                        name = "FLAC";
                        *bits = mp4->bitsPerSample();
                        break;
                case TagLib::MP4::Properties::AC3:
                        name = "AC-3";
                        break;
                case TagLib::MP4::Properties::EAC3:
                        name = "E-AC-3";
                        break;
                default:
                        break;
                }
        } else if (dynamic_cast<TagLib::Vorbis::Properties *>(p)) {
                name = "Vorbis";
        } else if (dynamic_cast<TagLib::Ogg::Opus::Properties *>(p)) {
                name = "Opus";
        } else if (dynamic_cast<TagLib::Ogg::Speex::Properties *>(p)) {
                name = "Speex";
        } else if (auto *mka = dynamic_cast<TagLib::Matroska::Properties *>(p)) {
                /* Matroska's and WebM's codec IDs: "A_OPUS", "A_AAC/MPEG4/LC" */
                TagLib::String id = mka->codecName();

                if (id.startsWith("A_OPUS")) {
                        name = "Opus";
                } else if (id.startsWith("A_VORBIS")) {
                        name = "Vorbis";
                } else if (id.startsWith("A_AAC")) {
                        name = "AAC";
                } else if (id.startsWith("A_FLAC")) {
                        name = "FLAC";
                        *bits = mka->bitsPerSample();
                } else if (id.startsWith("A_MPEG/L3")) {
                        name = "MP3";
                }
        } else if (auto *wav = dynamic_cast<TagLib::RIFF::WAV::Properties *>(p)) {
                name = "WAV";
                /* 1: PCM, 3: floats; the others are packed, and lossy */
                if (wav->format() == 1 || wav->format() == 3)
                        *bits = wav->bitsPerSample();
        } else if (auto *aiff = dynamic_cast<TagLib::RIFF::AIFF::Properties *>(p)) {
                name = "AIFF";
                if (!aiff->isAiffC() || aiff->compressionType() == "NONE" ||
                    aiff->compressionType() == "sowt")
                        *bits = aiff->bitsPerSample();
        }
        std::snprintf(format, n, "%s", name);
        return 0;
}
