pkgname = "kew"
pkgver = "4.4.5"
pkgrel = 0
build_style = "makefile"
# kew's Makefile sets CFLAGS itself but only appends to DEFINES. NDEBUG:
# miniaudio's asserts cost a fifth of FLAC decoding; kew has none of its own
make_env = {"DEFINES": "-DNDEBUG"}
make_build_args = ["ARCH=riscv64", "PREFIX=/usr", "USE_DBUS=0"]
make_install_args = ["ARCH=riscv64", "PREFIX=/usr", "USE_DBUS=0"]
make_use_env = True
hostmakedepends = ["gettext", "pkgconf"]
makedepends = [
    "chafa-devel",
    "faad2-devel",
    "fftw-devel",
    "gdk-pixbuf-devel",
    "glib-devel",
    "libchipplay-devel",
    "libogg-devel",
    "libvorbis-devel",
    "opus-devel",
    "opusfile-devel",
    "taglib-devel",
]
pkgdesc = "Terminal music player"
license = "GPL-2.0-or-later"
url = "https://kewplayer.com"
source = f"https://codeberg.org/ravachol/kew/archive/v{pkgver}.tar.gz"
sha256 = "41b3615ed2fcbf52800f108df8b99aa9d54279ae970c00f09e7d228d795f183e"
# no tests
options = ["!check"]


def post_extract(self):
    # Skink Max's own: music its GUS and OPL3 play, as a decoder
    # (patches/skinkmax-chips.patch hooks it in)
    for f in ["chip.c", "chip.h"]:
        self.cp(self.files_path / f, "src/sound")
