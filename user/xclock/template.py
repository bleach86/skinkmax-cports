pkgname = "xclock"
pkgver = "1.2.1"
pkgrel = 0
build_style = "gnu_configure"
# libXt's pkg-config directory comes with the sysroot in front when cross
# compiling
configure_args = ["--with-appdefaultdir=/usr/share/X11/app-defaults"]
hostmakedepends = ["automake", "gettext-devel", "pkgconf", "xorg-util-macros"]
makedepends = [
    "libxaw-devel",
    "libxft-devel",
    "libxkbfile-devel",
    "libxmu-devel",
    "libxrender-devel",
]
pkgdesc = "Analog and digital clock for X"
license = "MIT"
url = "https://xorg.freedesktop.org"
source = f"$(XORG_SITE)/app/xclock-{pkgver}.tar.xz"
sha256 = "e326cac20f7ad2af5412b9c4b70b1c3d392e08cd3cc6246e0a77b7c3935a4851"
hardening = ["vis", "cfi"]


def post_install(self):
    self.install_license("COPYING")
    self.install_file(
        self.files_path / "xclock.desktop", "usr/share/applications"
    )
