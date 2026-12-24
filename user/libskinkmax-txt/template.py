pkgname = "libskinkmax-txt"
pkgver = "1.1"
pkgrel = 0
_choco = "3.1.1"
build_style = "makefile"
make_use_env = True
hostmakedepends = ["pkgconf"]
makedepends = ["libskinkmax-devel", "linux-headers"]
depends = ["libskinkmax>=1.2-r1"]
pkgdesc = "Textscreen's screen and input for Skink Max's ports"
license = "GPL-2.0-or-later"
url = "https://github.com/bleach86/skinkmax-cports"
source = f"https://github.com/chocolate-doom/chocolate-doom/archive/refs/tags/chocolate-doom-{_choco}.tar.gz"
sha256 = "1edcc41254bdc194beb0d33e267fae306556c4d24110a1d3d3f865717f25da23"
# Skink Max's own (files/): textscreen's txt_sdl.c, its screen, keys and
# mouse, on libskinkmax's framebuffer, console and mouse, for the
# programs that ship textscreen (Chocolate Doom's, Raptor's); each keeps
# its textscreen and its own TXT_Init, TXT_GetChar and TXT_Sleep. The
# font, code page and key names are textscreen's own, from Chocolate
# Doom's source.
# no tests
options = ["!check"]


def post_extract(self):
    for f in ["Makefile", "txt.c", "skinkmax-txt.h"]:
        self.cp(self.files_path / f, f)


def install(self):
    lib = "libskinkmax-txt.so"
    self.install_file(f"{lib}.0", "usr/lib", mode=0o755)
    self.install_link(f"usr/lib/{lib}", f"{lib}.0")
    self.install_file("skinkmax-txt.h", "usr/include")
    self.install_file(self.files_path / "skinkmax-txt.pc", "usr/lib/pkgconfig")


@split("devel")
def _(self):
    return self.default_devel()
