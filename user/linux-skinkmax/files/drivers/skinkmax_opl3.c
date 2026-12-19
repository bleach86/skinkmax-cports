// SPDX-License-Identifier: GPL-2.0
/*
 * Skink Max's OPL3: the YMF262 in rtl/skinkmax_opl3.sv in the core, its four
 * ports the first four bytes of its page, as an ISA card has them at 0x388.
 * It's the Sound Blaster 16's FM: on a core with the card it's part of it,
 * and skinkmax_sb.c sets it up; on one without it's a card of its own.
 *
 * Two ways in, one at a time:
 *
 * - ALSA's OPL3 library, as any OPL3 card has it: the FM hwdep device, and
 *   with the sequencer, a synth port for MIDI. As a card of its own its
 *   registers are written by skinkmax_opl3_command; the core holds a write
 *   while the chip's FIFO is full, so no delays are needed.
 * - /dev/opl3, the page itself: mmap it and read and write the ports as a
 *   program for the chip would. Opening it takes the chip as the hwdep and
 *   the synth port do (the hwdep's count of users), so it's -EBUSY while
 *   either has it and they wait or fail while it's open. It's opened with
 *   the chip as it is at power-on (every register 0, OPL3 mode off), as a
 *   program for an ISA card finds it; closing it puts back the state ALSA
 *   set up and resets the chip, as closing the hwdep does.
 *
 * The chip's timers are there, but ALSA's OPL3 timers want their interrupt
 * from the sound card, so they're not set up; a program on /dev/opl3 reads
 * the status itself.
 */
#include <linux/fs.h>
#include <linux/io.h>
#include <linux/miscdevice.h>
#include <linux/mm.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <sound/core.h>
#include <sound/hwdep.h>
#include <sound/initval.h>
#include <sound/opl3.h>

#include "skinkmax_sound.h"

/* The ports */
#define BANK0_ADDR	0x0
#define BANK0_DATA	0x1
#define BANK1_ADDR	0x2
#define BANK1_DATA	0x3

struct skinkmax_opl3 {
	phys_addr_t phys;
	struct snd_opl3 *opl3;
	struct snd_hwdep *hwdep;
	struct miscdevice misc;
};

static void skinkmax_opl3_command(struct snd_opl3 *opl3, unsigned short cmd, unsigned char val)
{
	void __iomem *base = (void __iomem __force *)opl3->private_data;
	bool right = cmd & OPL3_RIGHT;

	guard(spinlock_irqsave)(&opl3->reg_lock);
	writeb(cmd & 0xff, base + (right ? BANK1_ADDR : BANK0_ADDR));
	writeb(val, base + (right ? BANK1_DATA : BANK0_DATA));
}

/* Every register 0, both banks, OPL3 mode turned off last */
static void skinkmax_opl3_power_on(struct snd_opl3 *opl3)
{
	unsigned short reg;

	for (reg = 0x01; reg <= 0xf5; reg++) {
		if (reg != OPL3_REG_MODE)
			opl3->command(opl3, OPL3_RIGHT | reg, 0);
		opl3->command(opl3, OPL3_LEFT | reg, 0);
	}
	opl3->command(opl3, OPL3_RIGHT | OPL3_REG_MODE, 0);
}

static int skinkmax_opl3_open(struct inode *inode, struct file *file)
{
	struct skinkmax_opl3 *fm = container_of(file->private_data, struct skinkmax_opl3, misc);

	scoped_guard(mutex, &fm->hwdep->open_mutex) {
		if (fm->hwdep->used)
			return -EBUSY;
		fm->hwdep->used++;
	}
	skinkmax_opl3_power_on(fm->opl3);
	return 0;
}

static int skinkmax_opl3_release(struct inode *inode, struct file *file)
{
	struct skinkmax_opl3 *fm = container_of(file->private_data, struct skinkmax_opl3, misc);

	snd_opl3_init(fm->opl3);
	snd_opl3_reset(fm->opl3);
	scoped_guard(mutex, &fm->hwdep->open_mutex)
		fm->hwdep->used--;
	wake_up(&fm->hwdep->open_wait);
	return 0;
}

static int skinkmax_opl3_mmap(struct file *file, struct vm_area_struct *vma)
{
	struct skinkmax_opl3 *fm = container_of(file->private_data, struct skinkmax_opl3, misc);

	vma->vm_page_prot = pgprot_noncached(vma->vm_page_prot);
	return vm_iomap_memory(vma, fm->phys, PAGE_SIZE);
}

static const struct file_operations skinkmax_opl3_fops = {
	.owner = THIS_MODULE,
	.open = skinkmax_opl3_open,
	.release = skinkmax_opl3_release,
	.mmap = skinkmax_opl3_mmap,
};

static void skinkmax_opl3_misc_off(void *misc)
{
	misc_deregister(misc);
}

int skinkmax_opl3_add_dev(struct device *dev, struct snd_opl3 *opl3,
			  struct snd_hwdep *hwdep, phys_addr_t phys)
{
	struct skinkmax_opl3 *fm;
	int err;

	fm = devm_kzalloc(dev, sizeof(*fm), GFP_KERNEL);
	if (!fm)
		return -ENOMEM;
	fm->phys = phys;
	fm->opl3 = opl3;
	fm->hwdep = hwdep;
	fm->misc.minor = MISC_DYNAMIC_MINOR;
	fm->misc.name = "opl3";
	fm->misc.fops = &skinkmax_opl3_fops;
	fm->misc.parent = dev;
	err = misc_register(&fm->misc);
	if (err)
		return err;
	return devm_add_action_or_reset(dev, skinkmax_opl3_misc_off, &fm->misc);
}

static int skinkmax_opl3_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct snd_hwdep *hwdep;
	struct snd_opl3 *opl3;
	struct snd_card *card;
	struct resource *res;
	void __iomem *base;
	int err;

	if (skinkmax_sb_present())
		return -ENODEV;

	err = snd_devm_card_new(dev, SNDRV_DEFAULT_IDX1, SNDRV_DEFAULT_STR1, THIS_MODULE,
				0, &card);
	if (err < 0)
		return err;
	base = devm_platform_get_and_ioremap_resource(pdev, 0, &res);
	if (IS_ERR(base))
		return PTR_ERR(base);

	strscpy(card->driver, "SkinkMaxFM", sizeof(card->driver));
	strscpy(card->shortname, "Skink Max OPL3", sizeof(card->shortname));
	strscpy(card->longname, "Skink Max, YMF262 OPL3 FM", sizeof(card->longname));

	err = snd_opl3_new(card, OPL3_HW_OPL3, &opl3);
	if (err < 0)
		return err;
	opl3->private_data = (void __force *)base;
	opl3->command = skinkmax_opl3_command;
	err = snd_opl3_init(opl3);
	if (err < 0)
		return err;
	err = snd_opl3_hwdep_new(opl3, 0, 1, &hwdep);
	if (err < 0)
		return err;

	err = snd_card_register(card);
	if (err < 0)
		return err;
	return skinkmax_opl3_add_dev(dev, opl3, hwdep, res->start);
}

static const struct of_device_id skinkmax_opl3_of_match[] = {
	{ .compatible = "skinkmax,opl3" },
	{}
};
MODULE_DEVICE_TABLE(of, skinkmax_opl3_of_match);

static struct platform_driver skinkmax_opl3_driver = {
	.probe = skinkmax_opl3_probe,
	.driver = {
		.name = "skinkmax-opl3",
		.of_match_table = skinkmax_opl3_of_match,
	},
};
module_platform_driver(skinkmax_opl3_driver);

MODULE_DESCRIPTION("Skink Max's OPL3");
MODULE_LICENSE("GPL");
