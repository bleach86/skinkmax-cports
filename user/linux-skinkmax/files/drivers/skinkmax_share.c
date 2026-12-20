// SPDX-License-Identifier: GPL-2.0
/*
 * The MiSTer's shared folder, for v9fs: 9P2000.L to the MiSTer's main program
 * (Main_MiSTer, support/skinkmax/skinkmax_share.cpp), which serves the folder
 * ao486 and Minimig share. Mount it with
 *
 *	mount -t 9p -o trans=skinkmax,version=9p2000.L,access=any,msize=524288 \
 *		mister /media/mister
 *
 * Messages go one at a time through a buffer in our RAM, which the main
 * program reads and writes past our caches; a few words after the network's
 * rings in its mailbox (skinkmax_eth.c) say where it is and when there's
 * something in it. They're 64-bit little-endian words, each side writing
 * only its own: we put a message in the buffer, say where it starts in
 * REQOFF and count it in REQ, and the main program puts its answer over it,
 * says where that starts in ANSOFF and counts it in ANS. To start, we clear
 * MAGIC, zero REQ, set a new GEN, the buffer's place and MAGIC last, and wait
 * for HELLO to be that GEN; a main program without the shared folder never
 * says it. To stop, we clear MAGIC, and the buffer is ours again when the
 * main program clears HELLO.
 *
 * A message starts where a write's data falls on a whole word, and the main
 * program starts an answer where a read's does, so that the data goes
 * between the buffer and the reader's or writer's pages (zc_request) in a
 * word-wide copy: this CPU copies a byte at a time between places that
 * aren't aligned alike. That's done by the process reading or writing, in
 * its own address space, so every message is sent by the one that asks.
 *
 * Nothing interrupts us when an answer comes, so we look for it: often at
 * first, then less often while the main program is busy with the card.
 */
#include <linux/bitfield.h>
#include <linux/delay.h>
#include <linux/dma-mapping.h>
#include <linux/io.h>
#include <linux/jiffies.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <linux/random.h>
#include <linux/slab.h>
#include <linux/uio.h>
#include <linux/unaligned.h>
#include <net/9p/9p.h>
#include <net/9p/client.h>
#include <net/9p/transport.h>

/* In the network's mailbox, after its rings */
#define SHARE_OFF	0xD000
#define SHARE_SIZE	0x1000

#define MAGIC		0x00	/* ours; 0 while nothing's mounted */
#define GEN		0x08	/* ours, new at every mount */
#define REQ		0x10	/* ours: messages sent */
#define HELLO		0x18	/* the main program's: the GEN it serves */
#define ANS		0x20	/* the main program's: messages answered */
#define BUFADDR		0x28	/* ours: the buffer's physical address */
#define BUFSIZE		0x30	/* ours: its size, and the largest message */
#define REQOFF		0x38	/* ours: where in the buffer the message starts, 0-7 */
#define ANSOFF		0x40	/* the main program's: where its answer starts, 0-7 */

#define SKM9P002	0x534B4D3950303032ULL

/* The largest buffer: a 256 KB read or write and its header fit */
#define BUF_MAX		(512 * 1024)
#define BUF_MIN		(16 * 1024)

/* The network's device tree node, whose regs these are */
#define REG_MAILBOX	0
#define REG_STATUS	1	/* with the core's version */
#define VERSION		GENMASK_ULL(63, 56)
#define VERSION_MAILBOX	2

/* How long the main program has to say hello, to answer and to let go */
#define HELLO_WAIT	(2 * HZ)
#define BYE_WAIT	(2 * HZ)
#define ANSWER_WAIT	(30 * HZ)

struct skinkmax_share {
	void __iomem *mb;
	struct device *dev;	/* the network's, whose mailbox it is */
	void *buf;
	dma_addr_t buf_dma;
	size_t buf_size;
	struct p9_client *client;
	struct mutex io;	/* one message at a time */
	u64 sent;
	bool dead;		/* the main program stopped answering */
};

/* One mount at a time: there's one set of words */
static DEFINE_MUTEX(skinkmax_share_lock);
static bool skinkmax_share_busy;

/*
 * Send what's in the buffer from off, len bytes, and wait for the answer:
 * where it starts, or a negative error
 */
static int skinkmax_share_rpc(struct skinkmax_share *s, unsigned int off, size_t len)
{
	unsigned long until = jiffies + ANSWER_WAIT;
	unsigned int at;
	int looks;

	dma_sync_single_for_device(s->dev, s->buf_dma, off + len, DMA_TO_DEVICE);
	writeq(off, s->mb + REQOFF);
	writeq(++s->sent, s->mb + REQ);

	for (looks = 0; readq(s->mb + ANS) != s->sent; looks++) {
		if (time_after(jiffies, until)) {
			pr_warn("skinkmax-share: the MiSTer's main program stopped answering\n");
			s->dead = true;
			s->client->status = Disconnected;
			return -EIO;
		}
		if (looks < 50)
			usleep_range(20, 40);
		else
			usleep_range(250, 500);
	}

	at = readq(s->mb + ANSOFF);
	if (at > 7)
		return -EIO;
	dma_sync_single_for_cpu(s->dev, s->buf_dma, at + 4, DMA_FROM_DEVICE);
	len = get_unaligned_le32(s->buf + at);
	if (len < 7 || len > s->buf_size - at) {
		pr_warn_ratelimited("skinkmax-share: an answer of %zu bytes\n", len);
		return -EIO;
	}
	dma_sync_single_for_cpu(s->dev, s->buf_dma, at + len, DMA_FROM_DEVICE);
	return at;
}

static int skinkmax_share_request(struct p9_client *client, struct p9_req_t *req)
{
	struct skinkmax_share *s = client->trans;
	int at = -EIO;
	u32 len;

	mutex_lock(&s->io);
	if (!s->dead && req->tc.size <= s->buf_size) {
		memcpy(s->buf, req->tc.sdata, req->tc.size);
		at = skinkmax_share_rpc(s, 0, req->tc.size);
	}
	if (at >= 0) {
		len = get_unaligned_le32(s->buf + at);
		if (len <= req->rc.capacity) {
			memcpy(req->rc.sdata, s->buf + at, len);
			req->rc.size = len;
			req->rc.offset = 0;
		} else {
			at = -EIO;
		}
	}
	mutex_unlock(&s->io);

	if (at < 0) {
		req->t_err = at;
		p9_client_cb(client, req, REQ_STATUS_ERROR);
	} else {
		p9_client_cb(client, req, REQ_STATUS_RCVD);
	}
	return 0;
}

/*
 * A read's or a write's data straight between the pages and the buffer: the
 * answer's first in_hdr_len bytes are the message's, the rest the reader's
 */
static int skinkmax_share_zc_request(struct p9_client *client, struct p9_req_t *req,
				     struct iov_iter *uidata, struct iov_iter *uodata,
				     int inlen, int outlen, int in_hdr_len)
{
	struct skinkmax_share *s = client->trans;
	unsigned int off = 0;
	size_t len = req->tc.size, n = 0, hdr, data;
	int at = -EIO;

	mutex_lock(&s->io);
	if (s->dead)
		goto out;

	if (uodata) {
		/* the data on a whole word, and the counts what we've got */
		off = -len & 7;
		n = min_t(size_t, outlen, iov_iter_count(uodata));
		if (off + len + n > s->buf_size || len < 4)
			goto out;
		put_unaligned_le32(n, req->tc.sdata + len - 4);
		put_unaligned_le32(len + n, req->tc.sdata);
		memcpy(s->buf + off, req->tc.sdata, len);
		if (copy_from_iter(s->buf + off + len, n, uodata) != n) {
			at = -EFAULT;
			goto out;
		}
	} else {
		if (len > s->buf_size)
			goto out;
		memcpy(s->buf, req->tc.sdata, len);
	}

	at = skinkmax_share_rpc(s, off, len + n);
	if (at < 0)
		goto out;

	len = get_unaligned_le32(s->buf + at);
	hdr = min_t(size_t, len, in_hdr_len);
	data = len - hdr;
	if (hdr > req->rc.capacity || (data && (!uidata || data > inlen))) {
		at = -EIO;
		goto out;
	}
	memcpy(req->rc.sdata, s->buf + at, hdr);
	if (data && copy_to_iter(s->buf + at + hdr, data, uidata) != data) {
		at = -EFAULT;
		goto out;
	}
	/* the whole answer's size, as its header says */
	req->rc.size = len;
	req->rc.offset = 0;
out:
	mutex_unlock(&s->io);

	if (at < 0) {
		req->t_err = at;
		p9_client_cb(client, req, REQ_STATUS_ERROR);
		/* the client gives up on the mount at EIO */
		return s->dead ? -EIO : 0;
	}
	p9_client_cb(client, req, REQ_STATUS_RCVD);
	return 0;
}

/* Every message is answered before request returns: there's nothing to take back */
static int skinkmax_share_cancel(struct p9_client *client, struct p9_req_t *req)
{
	return 1;
}

/* The mailbox's words and its device, if the core has the mailbox */
static int skinkmax_share_map(struct skinkmax_share *s)
{
	struct device_node *np = of_find_compatible_node(NULL, NULL, "skinkmax,eth");
	struct platform_device *pdev;
	void __iomem *status;
	struct resource res;
	u64 version = 0;

	if (!np)
		return -ENODEV;
	status = of_iomap(np, REG_STATUS);
	if (status) {
		version = FIELD_GET(VERSION, readq(status));
		iounmap(status);
	}
	/* the network's driver has the mailbox's region: this part is ours */
	if (version >= VERSION_MAILBOX && !of_address_to_resource(np, REG_MAILBOX, &res) &&
	    resource_size(&res) >= SHARE_OFF + SHARE_SIZE) {
		pdev = of_find_device_by_node(np);
		if (pdev) {
			s->mb = ioremap(res.start + SHARE_OFF, SHARE_SIZE);
			if (s->mb)
				s->dev = &pdev->dev;
			else
				put_device(&pdev->dev);
		}
	}
	of_node_put(np);
	return s->mb ? 0 : -ENODEV;
}

/*
 * The buffer for the mount's msize, or less if that's all there is: the
 * main program says the size it serves in its answer to Tversion
 */
static int skinkmax_share_alloc(struct skinkmax_share *s, unsigned int msize)
{
	size_t size = PAGE_ALIGN(clamp_t(size_t, msize, BUF_MIN, BUF_MAX));

	for (; size >= BUF_MIN; size = PAGE_ALIGN(size / 2)) {
		s->buf = dma_alloc_noncoherent(s->dev, size, &s->buf_dma, DMA_BIDIRECTIONAL,
					       GFP_KERNEL | __GFP_NOWARN);
		if (s->buf) {
			s->buf_size = size;
			return 0;
		}
	}
	return -ENOMEM;
}

static void skinkmax_share_free(struct skinkmax_share *s)
{
	unsigned long until = jiffies + BYE_WAIT;
	u32 gen = (u32)readq(s->mb + GEN);

	writeq(0, s->mb + MAGIC);
	if (s->buf) {
		/* the main program may be writing to it: wait for it to let go */
		while ((u32)readq(s->mb + HELLO) == gen && !time_after(jiffies, until))
			msleep(20);
		if ((u32)readq(s->mb + HELLO) == gen)
			pr_warn("skinkmax-share: the MiSTer's main program kept the buffer; leaving it\n");
		else
			dma_free_noncoherent(s->dev, s->buf_size, s->buf, s->buf_dma,
					     DMA_BIDIRECTIONAL);
	}
	iounmap(s->mb);
	put_device(s->dev);
	kfree(s);
	mutex_lock(&skinkmax_share_lock);
	skinkmax_share_busy = false;
	mutex_unlock(&skinkmax_share_lock);
}

static int skinkmax_share_create(struct p9_client *client, struct fs_context *fc)
{
	struct skinkmax_share *s;
	unsigned long until;
	u32 gen;

	mutex_lock(&skinkmax_share_lock);
	if (skinkmax_share_busy) {
		mutex_unlock(&skinkmax_share_lock);
		return -EBUSY;
	}
	skinkmax_share_busy = true;
	mutex_unlock(&skinkmax_share_lock);

	s = kzalloc(sizeof(*s), GFP_KERNEL);
	if (!s) {
		mutex_lock(&skinkmax_share_lock);
		skinkmax_share_busy = false;
		mutex_unlock(&skinkmax_share_lock);
		return -ENOMEM;
	}
	if (skinkmax_share_map(s)) {
		kfree(s);
		mutex_lock(&skinkmax_share_lock);
		skinkmax_share_busy = false;
		mutex_unlock(&skinkmax_share_lock);
		pr_info("skinkmax-share: this core has no mailbox for a shared folder\n");
		return -ENODEV;
	}

	/* Is the main program there? Its main loop can be busy for a moment */
	do {
		gen = get_random_u32();
	} while (!gen || gen == (u32)readq(s->mb + HELLO));
	writeq(0, s->mb + MAGIC);
	if (skinkmax_share_alloc(s, client->msize)) {
		skinkmax_share_free(s);
		return -ENOMEM;
	}
	writeq(0, s->mb + REQ);
	writeq(gen, s->mb + GEN);
	writeq(s->buf_dma, s->mb + BUFADDR);
	writeq(s->buf_size, s->mb + BUFSIZE);
	writeq(SKM9P002, s->mb + MAGIC);
	for (until = jiffies + HELLO_WAIT; (u32)readq(s->mb + HELLO) != gen; msleep(20)) {
		if (time_after(jiffies, until)) {
			skinkmax_share_free(s);
			pr_info("skinkmax-share: this MiSTer's main program has no shared folder for us\n");
			return -ENODEV;
		}
	}

	s->client = client;
	mutex_init(&s->io);
	client->trans = s;
	client->status = Connected;
	return 0;
}

static void skinkmax_share_close(struct p9_client *client)
{
	struct skinkmax_share *s = client->trans;

	if (!s)
		return;
	client->trans = NULL;
	skinkmax_share_free(s);
}

static struct p9_trans_module skinkmax_share_trans = {
	.name = "skinkmax",
	.maxsize = BUF_MAX,
	.pooled_rbuffers = false,
	.def = 0,
	.owner = THIS_MODULE,
	.create = skinkmax_share_create,
	.close = skinkmax_share_close,
	.request = skinkmax_share_request,
	.zc_request = skinkmax_share_zc_request,
	.cancel = skinkmax_share_cancel,
};

static int __init skinkmax_share_init(void)
{
	v9fs_register_trans(&skinkmax_share_trans);
	return 0;
}

static void __exit skinkmax_share_exit(void)
{
	v9fs_unregister_trans(&skinkmax_share_trans);
}

module_init(skinkmax_share_init);
module_exit(skinkmax_share_exit);
MODULE_ALIAS_9P("skinkmax");
MODULE_DESCRIPTION("The MiSTer's shared folder, for Skink Max's v9fs");
MODULE_LICENSE("GPL");
