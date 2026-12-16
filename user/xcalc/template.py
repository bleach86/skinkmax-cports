pkgname = "xcalc"
pkgver = "1.1.3"
pkgrel = 0
build_style = "gnu_configure"
# libXt's pkg-config directory comes with the sysroot in front when cross
# compiling
configure_args = ["--with-appdefaultdir=/usr/share/X11/app-defaults"]
hostmakedepends = ["automake", "pkgconf", "xorg-util-macros"]
makedepends = [
    "libxaw-devel",
    "libxt-devel",
]
# its keys' symbols (square root, pi, division) are in the Adobe Symbol
# bitmap font
depends = ["font-adobe-75dpi"]
pkgdesc = "Scientific calculator for X"
license = "MIT"
url = "https://xorg.freedesktop.org"
source = f"$(XORG_SITE)/app/xcalc-{pkgver}.tar.xz"
sha256 = "86e157b6174678675a4a912995dccd0ff4e2ce32b01bdd6f91bfe93333324980"
hardening = ["vis", "cfi"]


def post_install(self):
    self.install_license("COPYING")
    self.install_file(
        self.files_path / "xcalc.desktop", "usr/share/applications"
    )
