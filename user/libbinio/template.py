pkgname = "libbinio"
pkgver = "1.5"
pkgrel = 0
build_style = "gnu_configure"
hostmakedepends = ["automake", "libtool", "pkgconf", "texinfo"]
pkgdesc = "Binary I/O stream class library"
license = "LGPL-2.1-or-later"
url = "https://github.com/adplug/libbinio"
source = f"{url}/releases/download/libbinio-{pkgver}/libbinio-{pkgver}.tar.bz2"
sha256 = "398b2468e7838d2274d1f62dbc112e7e043433812f7ae63ef29f5cb31dc6defd"
# patches/01-upstream-fixes.patch: upstream's changes to the sources since
# 1.5, up to e2f8d50 ("Fix some compiler warnings"), without which C++17
# compilers stop at its register variable


def pre_configure(self):
    # the release's own binio.h, made from binio.h.in before the patch,
    # would be found before the one configure makes
    self.rm("src/binio.h")


@split("devel")
def _(self):
    return self.default_devel()
