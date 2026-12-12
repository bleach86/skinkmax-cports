pkgname = "ace-of-penguins"
pkgver = "1.4"
pkgrel = 0
archs = ["riscv64"]
build_style = "gnu_configure"
# One library, linked into each game, not a libcards.so of its own
configure_args = ["--disable-shared"]
# make-imglib and text2c, built and run during the build, read the
# PNGs for the host (06)
hostmakedepends = [
    "automake",
    "libpng-devel",
    "libtool",
    "pkgconf",
    "zlib-ng-compat-devel",
]
makedepends = [
    "libpng-devel",
    "libx11-devel",
    "zlib-ng-compat-devel",
]
pkgdesc = "Ace of Penguins, DJ Delorie's solitaire card games for X"
license = "GPL-2.0-or-later"
url = "http://www.delorie.com/store/ace"
source = f"{url}/ace-{pkgver}.tar.gz"
sha256 = "1fee3b0533921a42873c0623f33d873a067b1eec58f2c70c01449146e79a4cce"
# The fixes AUR's ace-of-penguins carries for today's libpng, Xlib and
# compilers (01 to 05), and their libraries for the link, as its
# PKGBUILD has them
tool_flags = {"LDFLAGS": ["-lpng", "-lz", "-lm"]}
# no tests
options = ["!check"]


def post_install(self):
    # the card library, linked into each game already
    self.uninstall("usr/lib")
    # AUR's menu entries, for the desktop's menu
    for f in [
        "canfield",
        "freecell",
        "golf",
        "mastermind",
        "merlin",
        "minesweeper",
        "pegged",
        "penguins",
        "solitaire",
        "spider",
        "taipei",
        "taipei-editor",
        "thornq",
    ]:
        self.install_file(
            self.files_path / f"{f}.desktop", "usr/share/applications"
        )
