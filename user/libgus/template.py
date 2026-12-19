pkgname = "libgus"
pkgver = "3.3.13"
pkgrel = 3
build_style = "makefile"
make_use_env = True
pkgdesc = "Library for Skink Max's Gravis Ultrasound"
license = "LGPL-2.0-or-later"
url = "http://mikmod.shlomifish.org"
source = f"$(SOURCEFORGE_SITE)/mikmod/libmikmod-{pkgver}.tar.gz"
sha256 = "9fc1799f7ea6a95c7c5882de98be85fc7d20ba0a4a6fcacae11c8c6b382bb207"
# MikMod's libGUS-alike library for DOS (drivers/dos: dosgus.c, dosgus.h
# and libgus.h), which its GUS driver used there, ported to Skink Max's
# /dev/gus (patches/01-skinkmax.patch) and built on its own
# (files/Makefile): the games' GUS sound and music. libgus.h is the
# library's calls; dosgus.h the card's state and registers, for programs
# that drive the card themselves; ours (files/drivers/dos/), on the
# library's open, reset and registers: gusvoice.h, the voices and memory
# driven directly, and gusspeaker.h, the PC speaker on a voice
# no tests
options = ["!check"]


def post_extract(self):
    self.cp(self.files_path / "Makefile", "Makefile")
    self.cp(self.files_path / "drivers", ".", recursive=True)


def install(self):
    self.install_file("libgus.so.1", "usr/lib", mode=0o755)
    self.install_link("usr/lib/libgus.so", "libgus.so.1")
    self.install_file("drivers/dos/libgus.h", "usr/include")
    self.install_file("drivers/dos/dosgus.h", "usr/include")
    self.install_file("drivers/dos/gusvoice.h", "usr/include")
    self.install_file("drivers/dos/gusspeaker.h", "usr/include")


@split("devel")
def _(self):
    return self.default_devel()
