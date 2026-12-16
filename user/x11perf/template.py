pkgname = "x11perf"
pkgver = "1.7.0"
pkgrel = 0
build_style = "gnu_configure"
hostmakedepends = ["automake", "pkgconf", "xorg-util-macros"]
makedepends = [
    "fontconfig-devel",
    "libx11-devel",
    "libxext-devel",
    "libxft-devel",
    "libxmu-devel",
    "libxrender-devel",
]
pkgdesc = "X server performance tests"
license = "MIT"
url = "https://xorg.freedesktop.org"
source = f"https://www.x.org/releases/individual/test/x11perf-{pkgver}.tar.xz"
sha256 = "24f80d84b0e96171a998932ff007698fd1776da9975ed42e51d57b9cfca91828"
hardening = ["vis", "cfi"]


def post_install(self):
    self.install_license("COPYING")
