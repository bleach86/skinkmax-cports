pkgname = "timgm6mb-patches"
pkgver = "1.3"
pkgrel = 1
hostmakedepends = ["fluidsynth", "python-numpy"]
pkgdesc = "TimGM6mb's General MIDI sounds as GUS patches"
license = "GPL-2.0-only"
url = "https://sourceforge.net/p/mscore/code/HEAD/tree/trunk/mscore/share/sound"
# Debian's tarball of the soundfont, its General MIDI instruments and drum
# kits recorded as FluidSynth plays them and made into GUS patches, with a
# TiMidity config of them (files/): libgusmidi's default sounds
source = f"$(DEBIAN_SITE)/main/t/timgm6mb-soundfont/timgm6mb-soundfont_{pkgver}.orig.tar.gz"
sha256 = "af8f3a00e416dfb262bcaa904a1c84df04a51b72bbc1313aed012bc754bdf99b"
# no tests
options = ["!check"]


def post_extract(self):
    self.cp(self.files_path / "soundfont-to-gus.py", ".")


def build(self):
    self.do("python3", "soundfont-to-gus.py", "TimGM6mb.sf2", "TimGM6mb")


def install(self):
    self.install_files("TimGM6mb", "usr/share/midi", name="timgm6mb")
