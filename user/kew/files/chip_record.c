/*
 * kew on Skink Max: what the GUS and the OPL3 are playing, for the
 * spectrum. They make the sound themselves, so kew has no samples of it;
 * the Sound Blaster 16 they go through records them from its input mixer,
 * while it plays kew's silence. It does both at once only with one way in
 * 16 bits and the other in 8, so this is 8.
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

#include "chip_record.h"

#include "utils/k_log.h"

#include <alsa/asoundlib.h>
#include <time.h>

#define CARD "hw:0"
#define BUFFER_FRAMES 16384
#define PERIOD_FRAMES 4096
#define READ_FRAMES 1024

static snd_pcm_t *pcm;
static time_t next_try;

/* The input mixer's switch for the line, the GUS's. It's on where the core
   records: its register reads 0 on the cores before, and Linux drivers from
   before leave it off. Asked each time kew starts, not kept for longer */
bool chip_record_available(void)
{
        static int available = -1;
        snd_ctl_t *ctl;
        snd_ctl_elem_id_t *id;
        snd_ctl_elem_value_t *value;

        if (available >= 0)
                return available;
        available = 0;
        if (snd_ctl_open(&ctl, CARD, SND_CTL_READONLY) < 0)
                return false;
        snd_ctl_elem_id_alloca(&id);
        snd_ctl_elem_value_alloca(&value);
        snd_ctl_elem_id_set_interface(id, SND_CTL_ELEM_IFACE_MIXER);
        snd_ctl_elem_id_set_name(id, "Line Capture Route");
        snd_ctl_elem_value_set_id(value, id);
        if (snd_ctl_elem_read(ctl, value) == 0)
                available = snd_ctl_elem_value_get_boolean(value, 0);
        snd_ctl_close(ctl);
        return available;
}

static bool open_card(int rate)
{
        snd_pcm_hw_params_t *hw;
        snd_pcm_uframes_t period = PERIOD_FRAMES;
        time_t now = time(NULL);
        int err;

        if (!chip_record_available() || now < next_try)
                return false;
        next_try = now + 1;

        err = snd_pcm_open(&pcm, CARD, SND_PCM_STREAM_CAPTURE, SND_PCM_NONBLOCK);
        if (err < 0) {
                pcm = NULL;
                k_log("chip record: %s", snd_strerror(err));
                return false;
        }
        snd_pcm_hw_params_alloca(&hw);
        if ((err = snd_pcm_hw_params_any(pcm, hw)) < 0 ||
            (err = snd_pcm_hw_params_set_access(pcm, hw, SND_PCM_ACCESS_RW_INTERLEAVED)) < 0 ||
            (err = snd_pcm_hw_params_set_format(pcm, hw, SND_PCM_FORMAT_S8)) < 0 ||
            (err = snd_pcm_hw_params_set_channels(pcm, hw, 2)) < 0 ||
            (err = snd_pcm_hw_params_set_rate(pcm, hw, rate, 0)) < 0 ||
            (err = snd_pcm_hw_params_set_period_size_near(pcm, hw, &period, NULL)) < 0 ||
            (err = snd_pcm_hw_params_set_buffer_size(pcm, hw, BUFFER_FRAMES)) < 0 ||
            (err = snd_pcm_hw_params(pcm, hw)) < 0 ||
            (err = snd_pcm_start(pcm)) < 0) {
                k_log("chip record: %s", snd_strerror(err));
                chip_record_close();
                return false;
        }
        return true;
}

int chip_record_read(float *out, int max, int rate)
{
        static signed char buf[READ_FRAMES * 2];
        snd_pcm_sframes_t got;
        int i, n = 0;

        if (!pcm && !open_card(rate))
                return -1;

        /* Until a read comes back short, not empty: the card records more
           during each one */
        do {
                got = snd_pcm_readi(pcm, buf, max - n < READ_FRAMES ? max - n : READ_FRAMES);
                for (i = 0; i < got; i++)
                        out[n++] = (buf[2 * i] + buf[2 * i + 1]) * (1 / 256.0f);
        } while (got == READ_FRAMES && n < max);
        if (got < 0 && got != -EAGAIN) {
                /* The spectrum wasn't shown for a while and the buffer
                   filled: on from now */
                if (snd_pcm_prepare(pcm) < 0 || snd_pcm_start(pcm) < 0)
                        chip_record_close();
                return -1;
        }
        return n;
}

void chip_record_close(void)
{
        if (pcm)
                snd_pcm_close(pcm);
        pcm = NULL;
}
