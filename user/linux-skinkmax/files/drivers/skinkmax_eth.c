// SPDX-License-Identifier: GPL-2.0
/*
 * Skink Max's network: the MiSTer's Ethernet port, which is the ARM side's.
 * The two sides trade frames through a mailbox, 64 KB of the DDR3 that the
 * core gives the CPU uncached (rtl/skinkmax_io.sv), and the MiSTer's main
 * program carries them to and from the wire (Main_MiSTer,
 * support/skinkmax/skinkmax_enet.cpp).
 *
 * The mailbox is 64-bit little-endian words. Each side writes only its own,
 * and the frame counts run on without going back to zero. To start, we clear
 * MAGIC, set our words, with a new GEN, and MAGIC last; the bridge zeroes its
 * counts and answers with that GEN. The rings are nobody's until then, and a
 * MiSTer whose main program hasn't got the bridge never answers.
 *
 * Nothing interrupts us when a frame comes, so a timer looks: often while
 * frames go by, seldom while they don't.
 */
#include <linux/bitfield.h>
#include <linux/crc32.h>
#include <linux/delay.h>
#include <linux/etherdevice.h>
#include <linux/ethtool.h>
#include <linux/hrtimer.h>
#include <linux/if_vlan.h>
#include <linux/io.h>
#include <linux/module.h>
#include <linux/netdevice.h>
#include <linux/of_address.h>
#include <linux/platform_device.h>
#include <linux/random.h>

/* The device tree's regs */
#define REG_MAILBOX	0
#define REG_STATUS	1	/* with the core's version */
#define VERSION		GENMASK_ULL(63, 56)
#define VERSION_MAILBOX	2	/* the first core with it */

#define MAGIC		0x0000	/* ours; 0 while the interface is down */
#define GEN		0x0008	/* ours, new at every start */
#define TXW		0x0010	/* ours: frames sent */
#define TXR		0x0018	/* the bridge's: frames taken */
#define RXW		0x0020	/* the bridge's: frames received */
#define RXR		0x0028	/* ours: frames taken */
#define MAC		0x0030	/* ours: bit 63 valid, bits 47:40 the first byte */
#define ANSWER		0x0038	/* the bridge's */
#define HOSTMAC		0x0040	/* the bridge's: an address for us, as MAC */
#define TX_SLOTS	0x1000
#define RX_SLOTS	0x5000
#define SLOT_SIZE	0x800
#define TX_RING		8
#define RX_RING		16

#define SKMETH01	0x534B4D4554483031ULL
#define ANSWER_GEN	GENMASK_ULL(31, 0)
#define ANSWER_LINK	BIT_ULL(32)	/* the cable is in */
#define MAC_VALID	BIT_ULL(63)

/*
 * A slot: its header, two bytes of nothing, and the frame, so the IP header
 * is aligned there as it is in an skb
 */
#define SLOT_FRAME	8
#define HEAD_LEN	GENMASK_ULL(10, 0)
#define HEAD_HASH	GENMASK_ULL(21, 16)	/* received: see skinkmax_eth_groups() */
#define HEAD_GROUP	BIT_ULL(22)		/* received: to a group, or everyone */

#define MAX_LEN		(VLAN_ETH_HLEN + ETH_DATA_LEN)

/* Between looks at the mailbox */
#define LOOK_BUSY	(1 * NSEC_PER_MSEC)
#define LOOK_IDLE	(10 * NSEC_PER_MSEC)
/* Without a frame for this long, it's idle */
#define IDLE_AFTER	(HZ / 5)

struct skinkmax_eth {
	struct net_device *dev;
	struct napi_struct napi;
	struct hrtimer timer;
	void __iomem *mb;
	u64 groups;		/* the hashes of the groups we're in */
	unsigned long last;	/* jiffies at the last frame */
	u32 gen;
	u32 txw, rxr;
	bool answered;		/* the rings are ours and the bridge's */
	bool idle;
};

static u64 mac_word(const u8 *addr)
{
	return MAC_VALID | ether_addr_to_u64(addr);
}

/* Set our words, and have the bridge start over: it answers with e->gen */
static void skinkmax_eth_hello(struct skinkmax_eth *e)
{
	u32 was = FIELD_GET(ANSWER_GEN, readq(e->mb + ANSWER));

	do {
		e->gen = get_random_u32();
	} while (e->gen == was);
	e->txw = 0;
	e->rxr = 0;
	e->answered = false;

	writeq(0, e->mb + MAGIC);
	writeq(0, e->mb + TXW);
	writeq(0, e->mb + RXR);
	writeq(mac_word(e->dev->dev_addr), e->mb + MAC);
	writeq(e->gen, e->mb + GEN);
	writeq(SKMETH01, e->mb + MAGIC);
}

static void skinkmax_eth_look_in(struct skinkmax_eth *e, u64 ns)
{
	hrtimer_start(&e->timer, ns_to_ktime(ns), HRTIMER_MODE_REL);
}

static enum hrtimer_restart skinkmax_eth_look(struct hrtimer *timer)
{
	struct skinkmax_eth *e = container_of(timer, struct skinkmax_eth, timer);

	napi_schedule(&e->napi);
	return HRTIMER_NORESTART;
}

/* What the bridge says of itself and the cable */
static void skinkmax_eth_hear(struct skinkmax_eth *e)
{
	u64 answer = readq(e->mb + ANSWER);
	struct net_device *dev = e->dev;

	if (FIELD_GET(ANSWER_GEN, answer) != e->gen)
		return;
	if (!e->answered) {
		/* Its counts are zero, and seen so from here on */
		smp_store_release(&e->answered, true);
		netif_start_queue(dev);
	}
	if (!!(answer & ANSWER_LINK) == netif_carrier_ok(dev))
		return;
	if (answer & ANSWER_LINK) {
		netdev_info(dev, "the MiSTer's cable is in\n");
		netif_carrier_on(dev);
	} else {
		netdev_info(dev, "the MiSTer's cable is out\n");
		netif_carrier_off(dev);
	}
}

static bool skinkmax_eth_tx_full(struct skinkmax_eth *e)
{
	return e->txw - (u32)readq(e->mb + TXR) >= TX_RING;
}

/*
 * Copy a frame into a slot, whole words on both sides: one whose IP header
 * isn't where the slot's is would be a misaligned load a word, which the CPU
 * hasn't got. This can read up to 10 bytes before the frame and 8 after it;
 * the skb has them (skinkmax_eth_xmit(), and skb_shared_info).
 */
static void skinkmax_eth_copy_out(void __iomem *to, const u8 *frame, unsigned int len)
{
	const u8 *from = frame - NET_IP_ALIGN;
	unsigned int shift = 8 * ((unsigned long)from % sizeof(u64));
	const u64 *word = PTR_ALIGN_DOWN((const u64 *)from, sizeof(u64));
	unsigned int n = DIV_ROUND_UP(NET_IP_ALIGN + len, sizeof(u64));
	u64 low, high;

	if (!shift) {
		for (; n; n--, to += sizeof(u64))
			__raw_writeq(*word++, to);
		return;
	}
	for (low = *word++; n; n--, to += sizeof(u64), low = high) {
		high = *word++;
		__raw_writeq(low >> shift | high << (64 - shift), to);
	}
}

static netdev_tx_t skinkmax_eth_xmit(struct sk_buff *skb, struct net_device *dev)
{
	struct skinkmax_eth *e = netdev_priv(dev);
	void __iomem *slot;

	if (!smp_load_acquire(&e->answered))
		goto drop;
	if (skinkmax_eth_tx_full(e)) {
		/* skinkmax_eth_poll() starts it again */
		netif_stop_queue(dev);
		return NETDEV_TX_BUSY;
	}

	if (eth_skb_pad(skb)) {
		dev->stats.tx_dropped++;
		return NETDEV_TX_OK;
	}
	if (skb->len > MAX_LEN || (skb_headroom(skb) < 16 &&
				   pskb_expand_head(skb, 16, 0, GFP_ATOMIC)))
		goto drop;

	slot = e->mb + TX_SLOTS + SLOT_SIZE * (e->txw % TX_RING);
	skinkmax_eth_copy_out(slot + SLOT_FRAME, skb->data, skb->len);
	__raw_writeq(skb->len, slot);
	e->txw++;
	writeq(e->txw, e->mb + TXW);

	dev->stats.tx_packets++;
	dev->stats.tx_bytes += skb->len;
	skb_tx_timestamp(skb);
	dev_consume_skb_any(skb);

	/* There may well be an answer soon */
	e->last = jiffies;
	if (e->idle) {
		e->idle = false;
		skinkmax_eth_look_in(e, LOOK_BUSY);
	}
	if (skinkmax_eth_tx_full(e))
		netif_stop_queue(dev);
	return NETDEV_TX_OK;

drop:
	dev->stats.tx_dropped++;
	dev_kfree_skb_any(skb);
	return NETDEV_TX_OK;
}

static void skinkmax_eth_receive(struct skinkmax_eth *e, void __iomem *slot)
{
	struct net_device *dev = e->dev;
	u64 head = readq(slot);
	unsigned int len = FIELD_GET(HEAD_LEN, head), n;
	struct sk_buff *skb;
	u64 *to;

	if (len < ETH_ZLEN || len > MAX_LEN) {
		dev->stats.rx_errors++;
		dev->stats.rx_length_errors++;
		return;
	}
	if (head & HEAD_GROUP &&
	    !(READ_ONCE(e->groups) & BIT_ULL(FIELD_GET(HEAD_HASH, head))))
		return;

	/* Its data is NET_IP_ALIGN past a word, and its end a cache line's */
	skb = napi_alloc_skb(&e->napi, len + sizeof(u64));
	if (!skb) {
		dev->stats.rx_dropped++;
		return;
	}
	BUILD_BUG_ON(NET_IP_ALIGN != 2);
	to = (u64 *)(skb->data - NET_IP_ALIGN);
	slot += SLOT_FRAME;
	for (n = DIV_ROUND_UP(NET_IP_ALIGN + len, sizeof(u64)); n;
	     n--, slot += sizeof(u64))
		*to++ = __raw_readq(slot);

	skb_put(skb, len);
	skb->protocol = eth_type_trans(skb, dev);
	dev->stats.rx_packets++;
	dev->stats.rx_bytes += len;
	napi_gro_receive(&e->napi, skb);
}

static int skinkmax_eth_poll(struct napi_struct *napi, int budget)
{
	struct skinkmax_eth *e = container_of(napi, struct skinkmax_eth, napi);
	struct net_device *dev = e->dev;
	int done = 0;

	skinkmax_eth_hear(e);
	if (e->answered) {
		u32 rxw = readq(e->mb + RXW);

		for (; done < budget && e->rxr != rxw; done++) {
			skinkmax_eth_receive(e, e->mb + RX_SLOTS +
					     SLOT_SIZE * (e->rxr % RX_RING));
			e->rxr++;
			writeq(e->rxr, e->mb + RXR);
		}
		if (netif_queue_stopped(dev) && !skinkmax_eth_tx_full(e))
			netif_wake_queue(dev);
	}

	if (done)
		e->last = jiffies;
	if (done < budget && napi_complete_done(napi, done)) {
		e->idle = time_after(jiffies, e->last + IDLE_AFTER);
		skinkmax_eth_look_in(e, e->idle ? LOOK_IDLE : LOOK_BUSY);
	}
	return done;
}

/*
 * The groups we're in, as a bit for each value of an address's hash, which
 * the bridge puts in the header: a frame for another group costs a word read
 */
static u64 skinkmax_eth_hash(const u8 *addr)
{
	return BIT_ULL(ether_crc_le(ETH_ALEN, addr) >> 26);
}

static void skinkmax_eth_groups(struct net_device *dev)
{
	struct skinkmax_eth *e = netdev_priv(dev);
	u64 groups = skinkmax_eth_hash(dev->broadcast);
	struct netdev_hw_addr *ha;

	if (dev->flags & (IFF_PROMISC | IFF_ALLMULTI))
		groups = ~0ULL;
	netdev_for_each_mc_addr(ha, dev)
		groups |= skinkmax_eth_hash(ha->addr);
	WRITE_ONCE(e->groups, groups);
}

static int skinkmax_eth_open(struct net_device *dev)
{
	struct skinkmax_eth *e = netdev_priv(dev);

	netif_carrier_off(dev);
	netif_stop_queue(dev);
	skinkmax_eth_hello(e);
	e->last = jiffies;
	e->idle = false;
	napi_enable(&e->napi);
	skinkmax_eth_look_in(e, LOOK_BUSY);
	return 0;
}

static int skinkmax_eth_stop(struct net_device *dev)
{
	struct skinkmax_eth *e = netdev_priv(dev);

	netif_stop_queue(dev);
	napi_disable(&e->napi);
	hrtimer_cancel(&e->timer);
	netif_carrier_off(dev);
	writeq(0, e->mb + MAGIC);
	return 0;
}

static const struct net_device_ops skinkmax_eth_ops = {
	.ndo_open		= skinkmax_eth_open,
	.ndo_stop		= skinkmax_eth_stop,
	.ndo_start_xmit		= skinkmax_eth_xmit,
	.ndo_set_rx_mode	= skinkmax_eth_groups,
	.ndo_set_mac_address	= eth_mac_addr,
	.ndo_validate_addr	= eth_validate_addr,
};

static const struct ethtool_ops skinkmax_eth_ethtool_ops = {
	.get_link	= ethtool_op_get_link,
	.get_ts_info	= ethtool_op_get_ts_info,
};

/* A core without the mailbox answers it with a bus error: ask the version */
static bool skinkmax_eth_in_core(struct device *dev)
{
	void __iomem *status = of_iomap(dev->of_node, REG_STATUS);
	u64 version = 0;

	if (status)
		version = FIELD_GET(VERSION, readq(status));
	iounmap(status);
	return version >= VERSION_MAILBOX;
}

static int skinkmax_eth_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct skinkmax_eth *e;
	struct net_device *ndev;
	u8 addr[ETH_ALEN];
	int err, tries;
	u64 mac;

	if (!skinkmax_eth_in_core(dev))
		return -ENODEV;

	ndev = devm_alloc_etherdev(dev, sizeof(*e));
	if (!ndev)
		return -ENOMEM;
	SET_NETDEV_DEV(ndev, dev);
	platform_set_drvdata(pdev, ndev);
	e = netdev_priv(ndev);
	e->dev = ndev;
	e->mb = devm_platform_ioremap_resource(pdev, REG_MAILBOX);
	if (IS_ERR(e->mb))
		return PTR_ERR(e->mb);
	eth_hw_addr_random(ndev);

	/* Is the bridge there? Its main loop can be busy for a moment */
	skinkmax_eth_hello(e);
	for (tries = 100; tries; tries--) {
		if (FIELD_GET(ANSWER_GEN, readq(e->mb + ANSWER)) == e->gen)
			break;
		msleep(20);
	}
	mac = readq(e->mb + HOSTMAC);
	writeq(0, e->mb + MAGIC);
	if (!tries) {
		dev_info(dev, "this MiSTer's main program has no network for us\n");
		return -ENODEV;
	}
	/* The address it gives is the same at every boot */
	u64_to_ether_addr(mac, addr);
	if (mac & MAC_VALID && is_valid_ether_addr(addr))
		eth_hw_addr_set(ndev, addr);

	hrtimer_setup(&e->timer, skinkmax_eth_look, CLOCK_MONOTONIC, HRTIMER_MODE_REL);
	netif_napi_add(ndev, &e->napi, skinkmax_eth_poll);
	ndev->netdev_ops = &skinkmax_eth_ops;
	ndev->ethtool_ops = &skinkmax_eth_ethtool_ops;
	ndev->needed_headroom = 16;
	/* We may pad or copy the skb we're given */
	ndev->priv_flags &= ~IFF_TX_SKB_SHARING;
	netif_carrier_off(ndev);

	err = devm_register_netdev(dev, ndev);
	if (err)
		return err;
	netdev_info(ndev, "the MiSTer's Ethernet port, address %pM\n", ndev->dev_addr);
	return 0;
}

static const struct of_device_id skinkmax_eth_of_match[] = {
	{ .compatible = "skinkmax,eth" },
	{ }
};
MODULE_DEVICE_TABLE(of, skinkmax_eth_of_match);

static struct platform_driver skinkmax_eth_driver = {
	.probe = skinkmax_eth_probe,
	.driver = {
		.name = "skinkmax-eth",
		.of_match_table = skinkmax_eth_of_match,
		/* An older main program is waited for: the rest of the boot isn't */
		.probe_type = PROBE_PREFER_ASYNCHRONOUS,
	},
};
module_platform_driver(skinkmax_eth_driver);

MODULE_DESCRIPTION("Skink Max's network, through the MiSTer's");
MODULE_LICENSE("GPL");
