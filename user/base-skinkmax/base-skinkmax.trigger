#!/bin/sh
# OpenSBI or the boot picture changed: make the boot file again

[ -f /.cbuild_chroot_init ] && exit 0

/usr/lib/kernel.d/99-skinkmax-kernel.sh || :
