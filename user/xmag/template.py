pkgname = "xmag"
pkgver = "1.0.9"
pkgrel = 0
build_style = "gnu_configure"
# libXt's pkg-config directory comes with the sysroot in front when cross
# compiling
configure_args = ["--with-appdefaultdir=/usr/share/X11/app-defaults"]
hostmakedepends = ["automake", "pkgconf", "xorg-util-macros"]
makedepends = [
    "libxaw-devel",
    "libxmu-devel",
    "libxt-devel",
]
pkgdesc = "Magnify parts of the screen"
license = "MIT"
url = "https://xorg.freedesktop.org"
source = f"$(XORG_SITE)/app/xmag-{pkgver}.tar.xz"
sha256 = "87d82c0c08c04ef1a9988705a3506295650777b26deae97ada96a1720982c024"
hardening = ["vis", "cfi"]


def post_install(self):
    self.install_license("COPYING")
    self.install_file(
        self.files_path / "xmag.desktop", "usr/share/applications"
    )
