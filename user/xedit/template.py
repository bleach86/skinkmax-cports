pkgname = "xedit"
pkgver = "1.2.5"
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
pkgdesc = "Simple text editor for X"
license = "MIT"
url = "https://xorg.freedesktop.org"
source = f"$(XORG_SITE)/app/xedit-{pkgver}.tar.xz"
sha256 = "733460cbf20a9d88e2a482ff1b288f51a97150cff807c7ffb98d2430546c8867"
hardening = ["vis", "cfi"]


def post_install(self):
    self.install_license("COPYING")
    self.install_file(
        self.files_path / "xedit.desktop", "usr/share/applications"
    )
