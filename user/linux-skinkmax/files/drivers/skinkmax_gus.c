// SPDX-License-Identifier: GPL-2.0
/*
 * Skink Max's Gravis Ultrasound: the GF1 in rtl/skinkmax_gus.sv in the core,
 * its ports bytes of its page as an ISA card has them (0x240..0x24F at +0x00,
 * 0x340..0x34F at +0x10), its 1 MB of sample memory the SDRAM's last
 * megabyte, its IRQ the PLIC's source 9.
 *
 * ALSA's GUS library (sound/isa/gus) is for ISA cards: port I/O and ISA DMA.
 * What it gives, PCM through the card's voices, still has the CPU mixing;
 * the card saves the CPU's time only when a program plays its music on the
 * voices, as DOS programs did. So the card is a program's, as /dev/opl3 is:
 *
 * - /dev/gus, opened by one program at a time (-EBUSY meanwhile)
 * - mmap, shared: offset 0 is the ports' page, offset 4096 on the card's
 *   memory (a mapping may take both: 4096 + 1 MB from 0). The memory can be
 *   written directly, the chip seeing it once it's started (register 0x4C's
 *   bit 0 set; starting it empties its cache), or through the poke port as
 *   on the card
 * - read, 4 bytes: waits for the card's IRQ and gives the count of them so
 *   far; poll waits for it too. The IRQ is let out by the mixer control's
 *   bit 3 (0x240's), as on the card; when it comes it's turned off there,
 *   so the program can clear its cause. Writing a nonzero 4-byte value
 *   turns it back on, zero turns it off (as UIO's read and write); a
 *   program can set the bit itself, as DOS programs do
 *
 * The IRQ is turned off at the card, not masked at the PLIC: the PLIC keeps
 * a request it's taken while masked, and the kernel, which takes its line
 * for an edge, would replay one too, so each IRQ would come twice.
 *
 * The program finds the chip as at power-on: held in reset (0x4C clear),
 * its IRQ not let out (the mixer control's bit 3 clear). It's put back that
 * way when the program closes it, and at boot: held in reset, the chip
 * doesn't read its memory, which is the SDRAM the video uses.
 */
#include <linux/fs.h>
#include <linux/interrupt.h>
#include <linux/io.h>
#include <linux/miscdevice.h>
#include <linux/mm.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/poll.h>
#include <linux/uaccess.h>
#include <linux/wait.h>

/* The ports */
#define MIX_CTRL	0x00	/* 0x240 */
#define REG_SELECT	0x13	/* 0x343 */
#define DATA_HIGH	0x15	/* 0x345 */

#define MIX_IRQ		0x08	/* the mixer control's: the IRQ let out */
#define REG_RESET	0x4c

struct skinkmax_gus {
	void __iomem *base;
	phys_addr_t ports;
	phys_addr_t mem;
	resource_size_t mem_size;
	atomic_t irqs;
	u32 seen;		/* the count read last */
	atomic_t open;
	wait_queue_head_t wait;
	struct miscdevice misc;
};

/* The IRQ let out or not; read back, so the line's settled before the
 * PLIC's told the IRQ's done */
static void skinkmax_gus_irq_on(struct skinkmax_gus *gus, bool on)
{
	writeb(on ? MIX_IRQ : 0, gus->base + MIX_CTRL);
	readb(gus->base + MIX_CTRL);
}

static irqreturn_t skinkmax_gus_irq(int irq, void *data)
{
	struct skinkmax_gus *gus = data;

	skinkmax_gus_irq_on(gus, false);
	atomic_inc(&gus->irqs);
	wake_up_interruptible(&gus->wait);
	return IRQ_HANDLED;
}

/* As at power-on: the IRQ not let out, the chip held in reset */
static void skinkmax_gus_power_on(struct skinkmax_gus *gus)
{
	skinkmax_gus_irq_on(gus, false);
	writeb(REG_RESET, gus->base + REG_SELECT);
	writeb(0, gus->base + DATA_HIGH);
}

static int skinkmax_gus_open(struct inode *inode, struct file *file)
{
	struct skinkmax_gus *gus = container_of(file->private_data, struct skinkmax_gus, misc);

	if (atomic_cmpxchg(&gus->open, 0, 1))
		return -EBUSY;
	skinkmax_gus_power_on(gus);
	gus->seen = atomic_read(&gus->irqs);
	return 0;
}

static int skinkmax_gus_release(struct inode *inode, struct file *file)
{
	struct skinkmax_gus *gus = container_of(file->private_data, struct skinkmax_gus, misc);

	skinkmax_gus_power_on(gus);
	atomic_set(&gus->open, 0);
	return 0;
}

static ssize_t skinkmax_gus_read(struct file *file, char __user *buf, size_t count, loff_t *ppos)
{
	struct skinkmax_gus *gus = container_of(file->private_data, struct skinkmax_gus, misc);
	u32 irqs;
	int err;

	if (count != sizeof(irqs))
		return -EINVAL;
	if (file->f_flags & O_NONBLOCK) {
		if (atomic_read(&gus->irqs) == gus->seen)
			return -EAGAIN;
	} else {
		err = wait_event_interruptible(gus->wait, atomic_read(&gus->irqs) != gus->seen);
		if (err)
			return err;
	}
	irqs = atomic_read(&gus->irqs);
	if (copy_to_user(buf, &irqs, sizeof(irqs)))
		return -EFAULT;
	gus->seen = irqs;
	return sizeof(irqs);
}

static ssize_t skinkmax_gus_write(struct file *file, const char __user *buf, size_t count,
				  loff_t *ppos)
{
	struct skinkmax_gus *gus = container_of(file->private_data, struct skinkmax_gus, misc);
	u32 on;

	if (count != sizeof(on))
		return -EINVAL;
	if (copy_from_user(&on, buf, sizeof(on)))
		return -EFAULT;
	skinkmax_gus_irq_on(gus, on);
	return sizeof(on);
}

static __poll_t skinkmax_gus_poll(struct file *file, poll_table *wait)
{
	struct skinkmax_gus *gus = container_of(file->private_data, struct skinkmax_gus, misc);

	poll_wait(file, &gus->wait, wait);
	return atomic_read(&gus->irqs) != gus->seen ? EPOLLIN | EPOLLRDNORM : 0;
}

/* The ports' page at 0, the memory from 4096 */
static int skinkmax_gus_mmap(struct file *file, struct vm_area_struct *vma)
{
	struct skinkmax_gus *gus = container_of(file->private_data, struct skinkmax_gus, misc);
	unsigned long pages = vma_pages(vma), off = vma->vm_pgoff, addr = vma->vm_start;
	unsigned long mem_pages = gus->mem_size >> PAGE_SHIFT;
	int err;

	if (!(vma->vm_flags & VM_SHARED))
		return -EINVAL;
	if (off > mem_pages || pages > 1 + mem_pages - off)
		return -EINVAL;
	vma->vm_page_prot = pgprot_noncached(vma->vm_page_prot);
	if (off == 0) {
		err = io_remap_pfn_range(vma, addr, PHYS_PFN(gus->ports), PAGE_SIZE,
					 vma->vm_page_prot);
		if (err || pages == 1)
			return err;
		addr += PAGE_SIZE;
		pages--;
		off = 1;
	}
	return io_remap_pfn_range(vma, addr, PHYS_PFN(gus->mem) + off - 1, pages << PAGE_SHIFT,
				  vma->vm_page_prot);
}

static const struct file_operations skinkmax_gus_fops = {
	.owner = THIS_MODULE,
	.open = skinkmax_gus_open,
	.release = skinkmax_gus_release,
	.read = skinkmax_gus_read,
	.write = skinkmax_gus_write,
	.poll = skinkmax_gus_poll,
	.mmap = skinkmax_gus_mmap,
	.llseek = noop_llseek,
};

static void skinkmax_gus_misc_off(void *misc)
{
	misc_deregister(misc);
}

static int skinkmax_gus_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct skinkmax_gus *gus;
	struct resource *res;
	int irq, err;

	gus = devm_kzalloc(dev, sizeof(*gus), GFP_KERNEL);
	if (!gus)
		return -ENOMEM;
	init_waitqueue_head(&gus->wait);

	gus->base = devm_platform_get_and_ioremap_resource(pdev, 0, &res);
	if (IS_ERR(gus->base))
		return PTR_ERR(gus->base);
	gus->ports = res->start;

	res = platform_get_resource(pdev, IORESOURCE_MEM, 1);
	if (!res)
		return -EINVAL;
	if (!devm_request_mem_region(dev, res->start, resource_size(res), dev_name(dev)))
		return -EBUSY;
	gus->mem = res->start;
	gus->mem_size = resource_size(res);
	if (!PAGE_ALIGNED(gus->mem) || !PAGE_ALIGNED(gus->mem_size))
		return -EINVAL;

	/* Held before the IRQ can come */
	skinkmax_gus_power_on(gus);

	irq = platform_get_irq(pdev, 0);
	if (irq < 0)
		return irq;
	err = devm_request_irq(dev, irq, skinkmax_gus_irq, 0, "skinkmax-gus", gus);
	if (err)
		return err;

	gus->misc.minor = MISC_DYNAMIC_MINOR;
	gus->misc.name = "gus";
	gus->misc.fops = &skinkmax_gus_fops;
	gus->misc.parent = dev;
	err = misc_register(&gus->misc);
	if (err)
		return err;
	err = devm_add_action_or_reset(dev, skinkmax_gus_misc_off, &gus->misc);
	if (err)
		return err;

	platform_set_drvdata(pdev, gus);
	dev_info(dev, "GF1, %llu KB of memory at %pa, IRQ %d\n",
		 (unsigned long long)gus->mem_size >> 10, &gus->mem, irq);
	return 0;
}

static const struct of_device_id skinkmax_gus_of_match[] = {
	{ .compatible = "skinkmax,gus" },
	{}
};
MODULE_DEVICE_TABLE(of, skinkmax_gus_of_match);

static struct platform_driver skinkmax_gus_driver = {
	.probe = skinkmax_gus_probe,
	.driver = {
		.name = "skinkmax-gus",
		.of_match_table = skinkmax_gus_of_match,
	},
};
module_platform_driver(skinkmax_gus_driver);

MODULE_DESCRIPTION("Skink Max's Gravis Ultrasound");
MODULE_LICENSE("GPL");
