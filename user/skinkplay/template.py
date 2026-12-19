pkgname = "skinkplay"
pkgver = "1.0"
pkgrel = 0
build_style = "makefile"
make_use_env = True
hostmakedepends = ["pkgconf"]
makedepends = [
    "adplug-devel",
    "curl-devel",
    "libbinio-devel",
    "libgus-devel",
    "libmikmod-devel",
    "libopenmpt-devel",
    "libopl3-devel",
    "libskinkmax-devel",
    "linux-headers",
    "ncurses-devel",
    "zlib-ng-compat-devel",
]
depends = ["virtual:libmikmod-gus!libmikmod"]
pkgdesc = "Music player for Skink Max's GUS and OPL3"
license = "GPL-2.0-or-later"
url = "https://github.com/bleach86/skinkmax-cports"
# Skink Max's own (files/): a curses player for the music in ~/Music, the
# folders on the left and their tracks on the right, the keys always on
# the screen. Modules play on the GUS (libmikmod's GUS driver), AdLib
# music and OPL2 and OPL3 VGM recordings on the OPL3 (AdPlug), the chips
# playing them themselves; libopenmpt finds the modules' lengths. Its
# modland half searches modland.com's list of files, the ones the chips
# play, and downloads those picked into ~/Music/modland
# no tests
options = ["!check"]


def post_extract(self):
    for f in [
        "Makefile",
        "skinkplay.h",
        "main.c",
        "library.c",
        "gus.c",
        "opl.cpp",
        "info.c",
        "modland.c",
    ]:
        self.cp(self.files_path / f, f)


def install(self):
    self.install_bin("skinkplay")
    self.install_file(
        self.files_path / "skinkplay.desktop", "usr/share/applications"
    )
