pkgname = "jfaudiolib"
pkgver = "0_git20261207"
pkgrel = 4
_commit = "9a10db00ae8053a549ccb745a1e240b51bb3a7e0"
build_style = "makefile"
make_use_env = True
hostmakedepends = ["pkgconf"]
makedepends = ["libgus-devel", "libopl3-devel", "libskinkmax-devel"]
depends = ["libskinkmax>=1.1"]
pkgdesc = "Apogee Sound System, as Jonathon Fowler's ports have it"
license = "GPL-2.0-or-later"
url = "https://github.com/jonof/jfaudiolib"
source = f"{url}/archive/{_commit}.tar.gz"
sha256 = "8d09653d6e91ffc66ebde14880d7d964a37c47cdaef99516d98f829d226b5583"
# The sound of the games on it (duke3d, sw, rott, abuse, xu4), which each
# built a copy of it until now, with Skink Max's drivers (files/src/,
# fitted in by patches/): the effects out through ALSA's PCM, on
# libskinkmax, with no SDL (01); the music on the OPL3 by Apogee's own
# AL_MIDI, from Rise of the Triad's source, on libopl3 (02); and the
# effects on the GUS's voices, through libgus, when FX_Init auto-detects
# the card (03). Built by files/Makefile, as a shared library; its headers
# in /usr/include/jfaudiolib, found by pkg-config
# no tests
options = ["!check"]


def post_extract(self):
    self.cp(self.files_path / "Makefile", "Makefile")
    self.cp(self.files_path / "src", ".", recursive=True)


def install(self):
    self.install_file("libjfaudiolib.so.1", "usr/lib", mode=0o755)
    self.install_link("usr/lib/libjfaudiolib.so", "libjfaudiolib.so.1")
    for h in ["cd.h", "fx_man.h", "music.h", "sndcards.h"]:
        self.install_file(f"include/{h}", "usr/include/jfaudiolib")
    self.install_file(self.files_path / "jfaudiolib.pc", "usr/lib/pkgconfig")


@split("devel")
def _(self):
    return self.default_devel()
