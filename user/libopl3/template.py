pkgname = "libopl3"
pkgver = "1.0"
pkgrel = 0
build_style = "makefile"
make_use_env = True
pkgdesc = "Library for Skink Max's OPL3"
license = "MIT"
url = "https://github.com/bleach86/skinkmax-cports"
# Skink Max's own (files/): /dev/opl3's ports, read and written as on an
# ISA card, each access taking a card's bus cycle, so that programs
# written for an AdLib or a Sound Blaster wait as long as they did; the
# games' and players' OPL3 code, which each carried a copy of until now
# no tests
options = ["!check"]


def post_extract(self):
    for f in ["Makefile", "libopl3.h", "opl3.c"]:
        self.cp(self.files_path / f, f)


def install(self):
    self.install_file("libopl3.so.1", "usr/lib", mode=0o755)
    self.install_link("usr/lib/libopl3.so", "libopl3.so.1")
    self.install_file("libopl3.h", "usr/include")
    self.install_license(self.files_path / "LICENSE")


@split("devel")
def _(self):
    return self.default_devel()
