// SPDX-License-Identifier: GPL-2.0
/*
 * Skink Max's Sound Blaster 16: rtl/skinkmax_sb16.sv in the core, the card
 * and the PC's two 8237 DMA controllers behind a page of ISA ports. ALSA's
 * own SB16 code (sound/isa/sb) plays it, as it does an ISA card; this finds
 * the card in the device tree instead of by ISA PnP, as als100.c does. The
 * ALS100 is the SB16 clone ALSA gives 48 kHz, which this DSP has too.
 *
 * - The ports, 0x000 up, go at PCI_IOBASE, where inb() and outb() look
 * - The 8237s' addresses are 24 bits, which the core puts at 0x9C000000:
 *   the device tree's dma-ranges. The buffers come from the pool it keeps
 *   there
 * - The FM, the OPL3, is at the AdLib's ports for ALSA, as on the card.
 *   /dev/opl3 (skinkmax_opl3.c) is the same chip for programs that write
 *   its registers: its own page, as this one's has the DMA controllers in
 *   it too
 * - The GUS comes in by the line input, as one beside an SB16 did
 * - It records the FM and the GUS from its input mixer, by the 8-bit DMA
 *   channel, so while it plays by the 16-bit one. Cores before that record
 *   nothing and have no input mixer: it reads 0
 *
 * A core without the card answers no port, so the version in the status of
 * the sound (skinkmax_sound.c) says first that it's there.
 */
#include <linux/bitfield.h>
#include <linux/dma-mapping.h>
#include <linux/io.h>
#include <linux/isa-dma.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/platform_device.h>
#include <sound/core.h>
#include <sound/hwdep.h>
#include <sound/initval.h>
#include <sound/opl3.h>
#include <sound/sb.h>

#include "skinkmax_sound.h"

/* The device tree's regs */
#define REG_PORTS	0
#define REG_FM		1	/* the OPL3 alone */
#define REG_STATUS	2	/* the sound's status, with the version */
#define VERSION		GENMASK_ULL(63, 56)

#define SB_PORT		0x220
#define FM_PORT		0x388
#define SB_DMA8		1
#define SB_DMA16	5
#define DMA_CASCADE	4

/*
 * ALSA's SB16 code mutes the card for a mixer program to set at boot. As the
 * card comes up, so the FM and the GUS are heard without one: all at 0 dB,
 * the line input let through. Both are recorded too, each side to its own.
 */
#define RECORD_LEFT	0x50	/* the FM's left and the line's */
#define RECORD_RIGHT	0x28	/* their rights */
static const unsigned char volumes[][2] = {
	{ SB_DSP4_MASTER_DEV, 0xf8 },	{ SB_DSP4_MASTER_DEV + 1, 0xf8 },
	{ SB_DSP4_PCM_DEV, 0xf8 },	{ SB_DSP4_PCM_DEV + 1, 0xf8 },
	{ SB_DSP4_SYNTH_DEV, 0xf8 },	{ SB_DSP4_SYNTH_DEV + 1, 0xf8 },
	{ SB_DSP4_LINE_DEV, 0xf8 },	{ SB_DSP4_LINE_DEV + 1, 0xf8 },
	{ SB_DSP4_OUTPUT_SW, 0x18 },
	{ SB_DSP4_INPUT_LEFT, RECORD_LEFT },
	{ SB_DSP4_INPUT_RIGHT, RECORD_RIGHT },
};

/* Recording on a core that can't: its DSP would stop playing for it */
static int skinkmax_sb_no_capture(struct snd_pcm_substream *substream)
{
	return -ENODEV;
}

static const struct snd_pcm_ops skinkmax_sb_no_capture_ops = {
	.open = skinkmax_sb_no_capture,
};

bool skinkmax_sb_present(void)
{
	struct device_node *np = of_find_compatible_node(NULL, NULL, "skinkmax,sb16");
	void __iomem *status = of_iomap(np, REG_STATUS);
	u64 version = 0;

	if (status)
		version = FIELD_GET(VERSION, readq(status));
	iounmap(status);
	of_node_put(np);
	return version;
}

static int skinkmax_sb_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct resource *ports, *fm;
	struct snd_hwdep *hwdep;
	struct snd_opl3 *opl3;
	struct snd_card *card;
	struct snd_sb *chip;
	bool records;
	int irq, err, i;

	if (!skinkmax_sb_present())
		return -ENODEV;

	ports = platform_get_resource(pdev, IORESOURCE_MEM, REG_PORTS);
	fm = platform_get_resource(pdev, IORESOURCE_MEM, REG_FM);
	if (!ports || !fm || !PAGE_ALIGNED(ports->start) ||
	    !PAGE_ALIGNED(resource_size(ports)))
		return -EINVAL;
	irq = platform_get_irq(pdev, 0);
	if (irq < 0)
		return irq;
	err = dma_set_mask_and_coherent(dev, DMA_BIT_MASK(24));
	if (err)
		return err;
	err = vmap_page_range((unsigned long)PCI_IOBASE,
			      (unsigned long)PCI_IOBASE + resource_size(ports),
			      ports->start, pgprot_device(PAGE_KERNEL));
	if (err)
		return err;

	/* Channels 0-3 go through 4, which a PC's BIOS lets through */
	enable_dma(DMA_CASCADE);

	err = snd_devm_card_new(dev, SNDRV_DEFAULT_IDX1, "SB16", THIS_MODULE, 0, &card);
	if (err < 0)
		return err;
	err = snd_sbdsp_create(card, SB_PORT, irq, snd_sb16dsp_interrupt,
			       SB_DMA8, SB_DMA16, SB_HW_ALS100, &chip);
	if (err < 0)
		return err;
	/* Which takes the DMA channels only if the kernel has the ISA bus */
	if (chip->dma8 < 0) {
		err = snd_devm_request_dma(dev, SB_DMA8, "SoundBlaster - 8bit");
		if (err)
			return err;
		chip->dma8 = SB_DMA8;
		err = snd_devm_request_dma(dev, SB_DMA16, "SoundBlaster - 16bit");
		if (err)
			return err;
		chip->dma16 = SB_DMA16;
	}
	/* The 16-bit channel is for playing, the 8-bit one for recording */
	chip->force_mode16 = SB_MODE_PLAYBACK_16;

	strscpy(card->driver, "SB16");
	strscpy(card->shortname, "Sound Blaster 16");
	snprintf(card->longname, sizeof(card->longname),
		 "Skink Max, %s at 0x%lx, irq %d, dma %d&%d",
		 chip->name, chip->port, irq, chip->dma8, chip->dma16);

	err = snd_sb16dsp_pcm(chip, 0);
	if (err < 0)
		return err;
	err = snd_sbmixer_new(chip);
	if (err < 0)
		return err;
	err = snd_opl3_create(card, FM_PORT, FM_PORT + 2, OPL3_HW_OPL3, 0, &opl3);
	if (err < 0)
		return err;
	err = snd_opl3_hwdep_new(opl3, 0, 1, &hwdep);
	if (err < 0)
		return err;
	scoped_guard(spinlock_irqsave, &chip->mixer_lock) {
		for (i = 0; i < ARRAY_SIZE(volumes); i++)
			snd_sbmixer_write(chip, volumes[i][0], volumes[i][1]);
		records = snd_sbmixer_read(chip, SB_DSP4_INPUT_LEFT) == RECORD_LEFT;
	}
	if (!records)
		snd_pcm_set_ops(chip->pcm, SNDRV_PCM_STREAM_CAPTURE,
				&skinkmax_sb_no_capture_ops);

	err = snd_card_register(card);
	if (err < 0)
		return err;
	return skinkmax_opl3_add_dev(dev, opl3, hwdep, fm->start);
}

static const struct of_device_id skinkmax_sb_of_match[] = {
	{ .compatible = "skinkmax,sb16" },
	{}
};
MODULE_DEVICE_TABLE(of, skinkmax_sb_of_match);

static struct platform_driver skinkmax_sb_driver = {
	.probe = skinkmax_sb_probe,
	.driver = {
		.name = "skinkmax-sb16",
		.of_match_table = skinkmax_sb_of_match,
		.suppress_bind_attrs = true,
	},
};
module_platform_driver(skinkmax_sb_driver);

MODULE_DESCRIPTION("Skink Max's Sound Blaster 16");
MODULE_LICENSE("GPL");
