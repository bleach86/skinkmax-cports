#!/bin/sh
# The root filesystem grown to fill its partition, once, after
# skinkmax-config's Expand Filesystem has grown the partition, as
# raspi-config's resize2fs_once does: ext4 grows while it's mounted.
[ -e /etc/resize2fs_once ] || exit 0
echo "Growing the root filesystem to fill the card"
resize2fs "$(sed -n 's/.*root=\([^ ]*\).*/\1/p' /proc/cmdline)" &&
rm /etc/resize2fs_once
