/* SPDX-License-Identifier: GPL-2.0 */
/*
 * What Skink Max's sound drivers share: on a core with the Sound Blaster 16
 * (skinkmax_sb.c) it has the digital sound and the OPL3, as the card did;
 * on one without, each is a card of its own (skinkmax_sound.c,
 * skinkmax_opl3.c).
 */
#ifndef SKINKMAX_SOUND_H
#define SKINKMAX_SOUND_H

#include <linux/types.h>

struct device;
struct snd_hwdep;
struct snd_opl3;

#ifdef CONFIG_SND_SKINKMAX_SB
bool skinkmax_sb_present(void);
#else
static inline bool skinkmax_sb_present(void) { return false; }
#endif

/* /dev/opl3, for the chip and its hwdep device, its ports at phys */
int skinkmax_opl3_add_dev(struct device *dev, struct snd_opl3 *opl3,
			  struct snd_hwdep *hwdep, phys_addr_t phys);

#endif
