pkgname = "libchipplay"
pkgver = "1.0"
pkgrel = 0
build_style = "makefile"
make_use_env = True
hostmakedepends = ["pkgconf"]
makedepends = [
    "adplug-devel",
    "libbinio-devel",
    "libmikmod-devel",
    "libopenmpt-devel",
    "libopl3-devel",
    "libskinkmax-devel",
    "zlib-ng-compat-devel",
]
depends = ["virtual:libmikmod-gus!libmikmod"]
pkgdesc = "Library for music played by Skink Max's GUS and OPL3"
license = "GPL-2.0-or-later"
url = "https://github.com/bleach86/skinkmax-cports"
# Skink Max's own (files/): modules played on the GUS (libmikmod's GUS
# driver), AdLib music and OPL2 and OPL3 VGM recordings on the OPL3
# (AdPlug), the chips playing them themselves; which chip a file is for,
# and its length, title and author (libopenmpt, AdPlug). The music
# players' code: skinkplay's, and kew's
# no tests
options = ["!check"]


def post_extract(self):
    for f in [
        "Makefile",
        "chipplay.map",
        "chipplay.h",
        "chipplay_int.h",
        "chip.c",
        "kind.c",
        "text.c",
        "gus.c",
        "opl.cpp",
    ]:
        self.cp(self.files_path / f, f)


def install(self):
    self.install_file("libchipplay.so.1", "usr/lib", mode=0o755)
    self.install_link("usr/lib/libchipplay.so", "libchipplay.so.1")
    self.install_file("chipplay.h", "usr/include")


@split("devel")
def _(self):
    return self.default_devel()
