pkgname = "jfaudiolib"
pkgver = "0_git20261228"
pkgrel = 2
_commit = "7c3c1ce088ba1d69267580c458735ce46b5f7cbe"
build_style = "makefile"
make_use_env = True
hostmakedepends = ["pkgconf"]
makedepends = [
    "alsa-lib-devel",
    "libgus-devel",
    "libgusmidi-devel",
    "libopl3-devel",
    "libskinkmax-devel",
]
depends = ["libgusmidi>=1.0-r3", "libskinkmax>=1.1"]
pkgdesc = "Apogee Sound System, as Jonathon Fowler's ports have it"
license = "GPL-2.0-or-later"
url = "https://github.com/jonof/jfaudiolib"
source = f"{url}/archive/{_commit}.tar.gz"
sha256 = "5c8182411e314a27834f77619e5a7ba9c576933199b5130f446e902381fcaa1c"
# The sound of the games on it (duke3d, sw, rott, abuse, xu4), which each
# built a copy of it until now, with Skink Max's drivers (files/src/,
# fitted in by patches/): the effects out through ALSA's PCM, on
# libskinkmax, with no SDL (01); the music on the OPL3 by Apogee's own
# AL_MIDI, from Rise of the Triad's source, on libopl3 (02); the
# effects on the GUS's voices, through libgus, when FX_Init auto-detects
# the card (03); upstream's ALSA sequencer driver for the music, the
# GUS's through gusmidi, by number only, so the OPL3 stays the default,
# to the port the game's music parameters name, gusmidi's ("GUS") if none
# (04); and the music on the GUS itself, through libgusmidi, beside the
# effects when they're on the card, as the DOS games played it, by number
# (ASS_GUS, after the OPL3), the OPL3 staying the default, its parameters
# the game's own patch map, its ULTRAMID.INI (05); the music's thread
# asleep until the song's next event, not woken every tick (06); and the
# song's programs and notes given to the GUS's before it plays, so their
# recordings are read by then (07). Built by files/Makefile, as a shared
# library; its headers in /usr/include/jfaudiolib, found by pkg-config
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
