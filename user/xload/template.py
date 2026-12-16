pkgname = "xload"
pkgver = "1.2.2"
pkgrel = 0
build_style = "gnu_configure"
# libXt's pkg-config directory comes with the sysroot in front when cross
# compiling
configure_args = ["--with-appdefaultdir=/usr/share/X11/app-defaults"]
hostmakedepends = ["automake", "gettext-devel", "pkgconf", "xorg-util-macros"]
makedepends = [
    "libxaw-devel",
    "libxmu-devel",
    "libxt-devel",
]
pkgdesc = "System load average display for X"
license = "MIT"
url = "https://xorg.freedesktop.org"
source = f"$(XORG_SITE)/app/xload-{pkgver}.tar.xz"
sha256 = "112a75e481783b52a20d37367f57983d60919f78059f0e107458dde236804131"
hardening = ["vis", "cfi"]


def post_install(self):
    self.install_license("COPYING")
    self.install_file(
        self.files_path / "xload.desktop", "usr/share/applications"
    )
