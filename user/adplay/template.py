pkgname = "adplay"
pkgver = "1.9"
pkgrel = 1
build_style = "gnu_configure"
# no SDL, ALSA, AO or EsounD output: the real OPL3's (files/src/opl3.h,
# patches/01-opl3.patch)
configure_args = [
    "--disable-output-sdl",
    "--disable-output-alsa",
    "--disable-output-ao",
    "--disable-output-esound",
]
hostmakedepends = ["automake", "libtool", "pkgconf"]
makedepends = ["adplug-devel", "libbinio-devel", "linux-headers"]
pkgdesc = "AdLib music player, on the real OPL3"
license = "GPL-2.0-or-later"
url = "https://github.com/adplug/adplay-unix"
source = f"{url}/releases/download/v{pkgver}/adplay-{pkgver}.tar.bz2"
sha256 = "949b2618092a3aae5c278a98dfa3231130ef35a791b3afcaa0ebe45443ce82c8"
# files/src/opl3.h, which patches/01-opl3.patch builds: an output, opl3
# and the default, that plays the song on a real OPL3 through AdPlug's
# real hardware OPL (CRealopl), on Linux /dev/opl3, updating it at its own
# refresh rate from the clock, as a timer interrupt would; no emulator, no
# sound output


def post_extract(self):
    self.cp(self.files_path / "src/opl3.h", "src/opl3.h")
