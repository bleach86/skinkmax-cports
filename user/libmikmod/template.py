pkgname = "libmikmod"
pkgver = "3.3.17_p1"
pkgrel = 0
build_style = "gnu_configure"
# Skink Max: the Gravis Ultrasound driver (drv_ultra), as on DOS, on
# libgus (patches/skinkmax-ultra.patch), so that modules play on the
# board's GUS, the card mixing them. In user, 3.3.17_p1 (apk's versions
# can't carry a name) above every Chimera build of 3.3.17, so that a plain
# upgrade puts it in Chimera's place
configure_args = ["--enable-ultra"]
hostmakedepends = ["automake", "libtool", "pkgconf"]
makedepends = ["libgus-devel"]
# what the GUS's players depend on, so that Chimera's, if ever a later
# version, isn't put in its place
provides = [f"libmikmod-gus={pkgver}-r{pkgrel}"]
pkgdesc = "Mikmod module player and library"
license = "LGPL-2.1-or-later"
url = "http://mikmod.shlomifish.org"
source = f"$(SOURCEFORGE_SITE)/mikmod/libmikmod-{pkgver[:-3]}.tar.gz"
sha256 = "5bc13934eea726d6a8d6494ddce76b5a56a0388c1439bc48b857e384b164726b"
# CFI: crashes in sc2 ucm
hardening = ["vis", "!cfi"]


@split("devel")
def _(self):
    return self.default_devel(extra=["usr/share/info"])
