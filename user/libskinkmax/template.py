pkgname = "libskinkmax"
pkgver = "1.2"
pkgrel = 2
build_style = "makefile"
make_use_env = True
makedepends = ["alsa-lib-devel", "libinput-devel", "linux-headers"]
pkgdesc = "Library for Skink Max's console, input, screen and sound"
license = "GPL-2.0-or-later"
url = "https://github.com/bleach86/skinkmax-cports"
# Skink Max's own (files/): the console's keyboard and text mode, the
# mouse, through libinput at skinkmax-config's speed and acceleration, and
# the pads from the event devices, a pad as SDL's game controller,
# /dev/fb0's two pages and ALSA's PCM, put back as a game exits or dies,
# and a DOS game's timer interrupt; the ports' code, which each carried a
# copy of until now
# no tests
options = ["!check"]


def post_extract(self):
    for f in [
        "Makefile",
        "libskinkmax.h",
        "sys.c",
        "fb.c",
        "pad.c",
        "audio.c",
        "mix.c",
        "timer.c",
    ]:
        self.cp(self.files_path / f, f)


def install(self):
    self.install_file("libskinkmax.so.1", "usr/lib", mode=0o755)
    self.install_link("usr/lib/libskinkmax.so", "libskinkmax.so.1")
    self.install_file("libskinkmax.h", "usr/include")


@split("devel")
def _(self):
    return self.default_devel()
