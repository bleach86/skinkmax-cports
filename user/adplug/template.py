pkgname = "adplug"
pkgver = "2.4"
pkgrel = 0
build_style = "gnu_configure"
hostmakedepends = ["automake", "libtool", "pkgconf", "texinfo"]
makedepends = ["libbinio-devel"]
pkgdesc = "Replayer library for AdLib (OPL2 and OPL3) music formats"
license = "LGPL-2.1-or-later"
url = "https://github.com/adplug/adplug"
source = f"{url}/releases/download/adplug-{pkgver}/adplug-{pkgver}.tar.bz2"
sha256 = "de18463bf7c0cb639a3228ad47e69eb7f78a5a197802d325f3a5ed7e1c56d57f"
# patches/01-opl3.patch: the real hardware OPL (CRealopl, realopl.cpp) on
# Linux without x86's port I/O writes an OPL3 whose four ports a driver
# maps, /dev/opl3 (Skink Max's), each access at least the shortest ISA bus
# cycle's time, so its reads after each write wait as they did on a card


@split("devel")
def _(self):
    return self.default_devel()


@split("progs")
def _(self):
    self.subdesc = "adplugdb, the song database tool"
    return self.default_progs()
