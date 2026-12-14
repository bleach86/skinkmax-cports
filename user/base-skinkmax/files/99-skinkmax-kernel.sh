#!/bin/sh
# Skink Max's boot file: /boot/SKINKMAX.BIN, which the boot loader reads from
# the card's FAT partition into the bottom of RAM and starts. OpenSBI
# (opensbi-skinkmax's fw_jump, the device tree built in) jumps 2M up, so the
# installed kernel goes there; OpenSBI copies the device tree 34M up, so the
# kernel, its bss included, has 32M. And the boot loader's picture,
# /boot/SKINKMAX.PIC.
#
# The installed kernel is the one whose package files are there (apk-dist,
# as 00-setup-kernels takes them): after an upgrade the old one's modules
# stay until the reboot, but its package files are gone. Not the highest
# version in /boot: linux-version can't order 6.18.67-10-skinkmax after
# 6.18.67-9-skinkmax (apk sees the same version in both, and the strings
# compare with 10 first)

KERNVER=$(for k in /usr/lib/modules/*/apk-dist/.apk-series; do
    [ -f "$k" ] || continue
    k=${k%/apk-dist/.apk-series}
    echo "${k#/usr/lib/modules/}"
done | linux-version sort | tail -n1)
FW=/usr/lib/opensbi/skinkmax/fw_jump.bin
PIC=/usr/lib/skinkmax/SKINKMAX.PIC

# no kernel or no firmware yet?
[ -n "$KERNVER" ] || exit 0
[ -f "$FW" ] || exit 0

IMAGE="/boot/vmlinux-${KERNVER}"
OFFSET=$((0x200000))
ROOM=$((0x2000000))

if [ ! -f "$IMAGE" ]; then
    echo "SKINKMAX.BIN: no ${IMAGE}" >&2
    exit 1
fi

fwsize=$(wc -c < "$FW")
if [ "$fwsize" -gt "$OFFSET" ]; then
    echo "SKINKMAX.BIN: OpenSBI is over 2M" >&2
    exit 1
fi
# The RISC-V Image header's image_size, bytes 16-23, little-endian: what the
# kernel takes in memory, bss included
ksize=$(od -An -tu8 -j16 -N8 "$IMAGE" | tr -d ' ')
if [ -z "$ksize" ] || [ "$ksize" -gt "$ROOM" ]; then
    echo "SKINKMAX.BIN: kernel ${KERNVER} doesn't fit in 32M" >&2
    exit 1
fi

echo "Setting up Skink Max kernel ${KERNVER}..."

{
    cat "$FW"
    head -c $((OFFSET - fwsize)) /dev/zero
    cat "$IMAGE"
} > /boot/SKINKMAX.BIN.new || exit 1
mv /boot/SKINKMAX.BIN.new /boot/SKINKMAX.BIN || exit 1

# Only the kernel in SKINKMAX.BIN boots, so the others' files in /boot are
# dead weight on the FAT partition. Their modules stay: the running
# kernel's are needed until the reboot, and 05-prune-kernels drops them.
for f in /boot/vmlinux-* /boot/config-* /boot/System.map-*; do
    [ -f "$f" ] || continue
    [ "${f#/boot/*-}" = "$KERNVER" ] && continue
    rm -f "$f"
done

if [ -f "$PIC" ] && ! cmp -s "$PIC" /boot/SKINKMAX.PIC; then
    cp "$PIC" /boot/SKINKMAX.PIC.new && mv /boot/SKINKMAX.PIC.new /boot/SKINKMAX.PIC
fi
exit 0
