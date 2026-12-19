// SPDX-License-Identifier: GPL-2.0
/*
 * Skink Max's sound: 48 kHz, stereo, 16-bit, out through MiSTer's audio,
 * from rtl/skinkmax_sound.sv in the core. One ALSA card, one playback
 * stream, no mixer.
 *
 * The device plays the ALSA buffer itself, by DMA: it fetches it a 64-byte
 * line (16 frames) at a time, round the ring, into its FIFO, which it keeps
 * only DEPTH frames ahead of what plays, and interrupts each time it passes
 * the end of a period. The stream's position is the next line it fetches;
 * what's in the FIFO is the delay. The buffer is ordinary cached memory
 * (SNDRV_DMA_TYPE_NONCOHERENT): ALSA cleans what's written out of the
 * CPU's cache before the device reads it.
 *
 * A core with the Sound Blaster 16 plays through that instead
 * (skinkmax_sb.c).
 */
#include <linux/dma-mapping.h>
#include <linux/interrupt.h>
#include <linux/io.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <sound/core.h>
#include <sound/initval.h>
#include <sound/pcm.h>

#include "skinkmax_sound.h"

#define STATUS		0x08
#define CONTROL		0x10
#define DBASE		0x28
#define DSIZE		0x30
#define DPERIOD		0x38
#define DPOS		0x40
#define DDEPTH		0x48

#define ST_LEVEL	GENMASK_ULL(10, 0)	/* pairs of frames waiting */
#define ST_PERIOD	BIT_ULL(33)
#define CTL_PLAY	BIT_ULL(0)
#define CTL_DMA		BIT_ULL(2)
#define CTL_PIE		BIT_ULL(3)

#define FRAME_BYTES	4
#define LINE_FRAMES	16			/* a line, 64 bytes */
/* How far the FIFO runs ahead of what plays: 2.7 ms, many times the
 * DDR3's wait for a line */
#define DEPTH_FRAMES	128

struct skinkmax_snd {
	void __iomem *base;
	struct snd_card *card;
	struct snd_pcm *pcm;
};

static const struct snd_pcm_hardware skinkmax_pcm_hw = {
	/*
	 * EXPLICIT_SYNC: ALSA cleans the buffer out of the CPU's cache after
	 * each write only with this. It sets the flag itself only when the
	 * preallocated buffer needs syncing, and nothing is preallocated here
	 * (the buffer comes at hw_params), so without it a ring small enough
	 * to stay in the data cache played stale RAM.
	 */
	.info = SNDRV_PCM_INFO_INTERLEAVED | SNDRV_PCM_INFO_BLOCK_TRANSFER |
		SNDRV_PCM_INFO_MMAP | SNDRV_PCM_INFO_MMAP_VALID |
		SNDRV_PCM_INFO_EXPLICIT_SYNC,
	.formats = SNDRV_PCM_FMTBIT_S16_LE,
	.rates = SNDRV_PCM_RATE_48000,
	.rate_min = 48000,
	.rate_max = 48000,
	.channels_min = 2,
	.channels_max = 2,
	.buffer_bytes_max = 128 * 1024,
	/* From 5.3 ms */
	.period_bytes_min = 256 * FRAME_BYTES,
	.period_bytes_max = 64 * 1024,
	.periods_min = 2,
	.periods_max = 128,
};

static irqreturn_t skinkmax_snd_irq(int irq, void *data)
{
	struct skinkmax_snd *snd = data;

	if (!(readq(snd->base + STATUS) & ST_PERIOD))
		return IRQ_NONE;
	writeq(ST_PERIOD, snd->base + STATUS);
	snd_pcm_period_elapsed(snd->pcm->streams[SNDRV_PCM_STREAM_PLAYBACK].substream);
	return IRQ_HANDLED;
}

static int skinkmax_pcm_open(struct snd_pcm_substream *ss)
{
	struct snd_pcm_runtime *rt = ss->runtime;
	int err;

	rt->hw = skinkmax_pcm_hw;
	/* The device fetches whole lines, and a period ends on one */
	err = snd_pcm_hw_constraint_step(rt, 0, SNDRV_PCM_HW_PARAM_PERIOD_SIZE, LINE_FRAMES);
	if (err < 0)
		return err;
	err = snd_pcm_hw_constraint_step(rt, 0, SNDRV_PCM_HW_PARAM_BUFFER_SIZE, LINE_FRAMES);
	if (err < 0)
		return err;
	return snd_pcm_hw_constraint_integer(rt, SNDRV_PCM_HW_PARAM_PERIODS);
}

static int skinkmax_pcm_close(struct snd_pcm_substream *ss)
{
	return 0;
}

static int skinkmax_pcm_prepare(struct snd_pcm_substream *ss)
{
	struct skinkmax_snd *snd = snd_pcm_substream_chip(ss);
	struct snd_pcm_runtime *rt = ss->runtime;

	/* Stopped: the FIFO empty, the position at the ring's start */
	writeq(0, snd->base + CONTROL);
	writeq(rt->dma_addr, snd->base + DBASE);
	writeq(frames_to_bytes(rt, rt->buffer_size), snd->base + DSIZE);
	writeq(frames_to_bytes(rt, rt->period_size), snd->base + DPERIOD);
	writeq(DEPTH_FRAMES / 2, snd->base + DDEPTH);
	writeq(0, snd->base + CONTROL);
	return 0;
}

static int skinkmax_pcm_trigger(struct snd_pcm_substream *ss, int cmd)
{
	struct skinkmax_snd *snd = snd_pcm_substream_chip(ss);

	switch (cmd) {
	case SNDRV_PCM_TRIGGER_START:
		writeq(CTL_PLAY | CTL_DMA | CTL_PIE, snd->base + CONTROL);
		return 0;
	case SNDRV_PCM_TRIGGER_STOP:
		/*
		 * No more fetched; what's in the FIFO plays out, so a drain
		 * keeps its last frames. The next prepare empties it.
		 */
		writeq(CTL_PLAY, snd->base + CONTROL);
		return 0;
	default:
		return -EINVAL;
	}
}

static snd_pcm_uframes_t skinkmax_pcm_pointer(struct snd_pcm_substream *ss)
{
	struct skinkmax_snd *snd = snd_pcm_substream_chip(ss);
	struct snd_pcm_runtime *rt = ss->runtime;

	rt->delay = 2 * (readq(snd->base + STATUS) & ST_LEVEL);
	return bytes_to_frames(rt, readq(snd->base + DPOS));
}

static const struct snd_pcm_ops skinkmax_pcm_ops = {
	.open = skinkmax_pcm_open,
	.close = skinkmax_pcm_close,
	.prepare = skinkmax_pcm_prepare,
	.trigger = skinkmax_pcm_trigger,
	.pointer = skinkmax_pcm_pointer,
};

static int skinkmax_snd_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct skinkmax_snd *snd;
	struct snd_card *card;
	struct snd_pcm *pcm;
	int irq, err;

	if (skinkmax_sb_present())
		return -ENODEV;

	err = snd_devm_card_new(dev, SNDRV_DEFAULT_IDX1, SNDRV_DEFAULT_STR1, THIS_MODULE,
				sizeof(*snd), &card);
	if (err < 0)
		return err;
	snd = card->private_data;
	snd->card = card;

	snd->base = devm_platform_ioremap_resource(pdev, 0);
	if (IS_ERR(snd->base))
		return PTR_ERR(snd->base);
	irq = platform_get_irq(pdev, 0);
	if (irq < 0)
		return irq;
	/* RAM is below 4G, and the device takes 32-bit addresses */
	err = dma_set_mask_and_coherent(dev, DMA_BIT_MASK(32));
	if (err)
		return err;
	writeq(0, snd->base + CONTROL);

	strscpy(card->driver, "SkinkMax", sizeof(card->driver));
	strscpy(card->shortname, "Skink Max", sizeof(card->shortname));
	strscpy(card->longname, "Skink Max, 48 kHz stereo out", sizeof(card->longname));

	err = snd_pcm_new(card, "Skink Max", 0, 1, 0, &pcm);
	if (err < 0)
		return err;
	pcm->private_data = snd;
	snd->pcm = pcm;
	strscpy(pcm->name, "Skink Max", sizeof(pcm->name));
	snd_pcm_set_ops(pcm, SNDRV_PCM_STREAM_PLAYBACK, &skinkmax_pcm_ops);
	snd_pcm_set_managed_buffer_all(pcm, SNDRV_DMA_TYPE_NONCOHERENT, dev, 0,
				       skinkmax_pcm_hw.buffer_bytes_max);
	err = devm_request_irq(dev, irq, skinkmax_snd_irq, 0, dev_name(dev), snd);
	if (err)
		return err;

	err = snd_card_register(card);
	if (err < 0)
		return err;
	platform_set_drvdata(pdev, snd);
	return 0;
}

static const struct of_device_id skinkmax_snd_of_match[] = {
	{ .compatible = "skinkmax,sound" },
	{}
};
MODULE_DEVICE_TABLE(of, skinkmax_snd_of_match);

static struct platform_driver skinkmax_snd_driver = {
	.probe = skinkmax_snd_probe,
	.driver = {
		.name = "skinkmax-sound",
		.of_match_table = skinkmax_snd_of_match,
	},
};
module_platform_driver(skinkmax_snd_driver);

MODULE_DESCRIPTION("Skink Max's sound");
MODULE_LICENSE("GPL");
