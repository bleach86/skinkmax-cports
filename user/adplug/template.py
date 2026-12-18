pkgname = "adplug"
pkgver = "2.4"
pkgrel = 1
build_style = "gnu_configure"
# libopl3 for realopl.cpp (patches/01-opl3.patch), and in adplug.pc for
# the static library
configure_env = {"LIBS": "-lopl3"}
hostmakedepends = ["automake", "libtool", "pkgconf", "texinfo"]
makedepends = ["libbinio-devel", "libopl3-devel"]
pkgdesc = "Replayer library for AdLib (OPL2 and OPL3) music formats"
license = "LGPL-2.1-or-later"
url = "https://github.com/adplug/adplug"
source = f"{url}/releases/download/adplug-{pkgver}/adplug-{pkgver}.tar.bz2"
sha256 = "de18463bf7c0cb639a3228ad47e69eb7f78a5a197802d325f3a5ed7e1c56d57f"
# patches/01-opl3.patch: the real hardware OPL (CRealopl, realopl.cpp) on
# Linux without x86's port I/O writes Skink Max's OPL3 through libopl3,
# each access an ISA bus cycle's time, so its reads after each write wait
# as they did on a card


@split("devel")
def _(self):
    return self.default_devel()


@split("progs")
def _(self):
    self.subdesc = "adplugdb, the song database tool"
    return self.default_progs()
