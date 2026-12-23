pkgname = "libgusmidi"
pkgver = "1.0"
pkgrel = 2
build_style = "makefile"
make_use_env = True
makedepends = ["libgus-devel", "linux-headers"]
depends = ["libgus>=3.3.17-r1", "timgm6mb-patches"]
pkgdesc = "General MIDI on Skink Max's GUS"
license = "GPL-2.0-only"
url = "https://github.com/bleach86/skinkmax-cports"
# Skink Max's own (files/), gusmidi's synth made a library: Linux 2.4's
# OSS GUS synth (gus_wave.c, gus_vol.c) and its sequencer's channels
# (sequencer.c), Hannu Savolainen's, with playmidi 2.4's patch loading
# (patchload.c, gmvoices.h) and MIDI emulation, Nathan Laredo's, in user
# space on libgus, for gusmidi's ALSA sequencer port and for the games
# that play their music on the card beside their effects (jfaudiolib);
# TimGM6mb's patches, or a user's own in ~/ultrasnd, played as a game's
# own ULTRAMID.INI, or a DMX game's DMXGUS lump, maps them, if it has
# one. libgus 3.3.17-r1 for its memory shared out (gus_voice_alloc)
# no tests
options = ["!check"]


def post_extract(self):
    for f in [
        "Makefile",
        "libgusmidi.map",
        "libgusmidi.h",
        "libgusmidi.c",
        "synth.h",
        "gmvoices.h",
        "gus_linearvol.h",
        "gus_wave.c",
        "gus_vol.c",
        "sequencer.c",
        "patchload.c",
    ]:
        self.cp(self.files_path / f, f)


def install(self):
    self.install_file("libgusmidi.so.1", "usr/lib", mode=0o755)
    self.install_link("usr/lib/libgusmidi.so", "libgusmidi.so.1")
    self.install_file("libgusmidi.h", "usr/include")


@split("devel")
def _(self):
    return self.default_devel()
