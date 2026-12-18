pkgname = "scummvm-cjk-fonts"
pkgver = "2026.4.0"
# r4: the r3 it replaces was scummvm's subpackage, which needed scummvm
# 2026.4.0-r3 exactly
pkgrel = 4
depends = ["scummvm"]
pkgdesc = "ScummVM: Chinese, Japanese and Korean fonts"
license = "GPL-3.0-or-later"
url = "https://www.scummvm.org"
source = f"https://downloads.scummvm.org/frs/scummvm/{pkgver}/scummvm-{pkgver}.tar.xz"
sha256 = "cd660b34104da7f85ed0a11b7c6c2320c629bb87ee297935711ebc1e09731f12"
# ScummVM's fonts-cjk.dat, for its games in Chinese, Japanese and Korean,
# as upstream ships it: a package of its own, so that scummvm's updates
# don't fetch it again
# data alone: nothing to test
options = ["!check"]


def install(self):
    self.install_file("dists/engine-data/fonts-cjk.dat", "usr/share/scummvm")
