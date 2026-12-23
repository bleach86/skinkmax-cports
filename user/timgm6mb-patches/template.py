pkgname = "timgm6mb-patches"
pkgver = "1.3"
pkgrel = 0
hostmakedepends = ["unsf"]
pkgdesc = "TimGM6mb's General MIDI sounds as GUS patches"
license = "GPL-2.0-only"
url = "https://sourceforge.net/p/mscore/code/HEAD/tree/trunk/mscore/share/sound"
# Debian's tarball of the soundfont, converted by unsf into GUS patches and
# a TiMidity config: gusmidi's default sounds. Only its General MIDI part,
# bank 0 and the standard drum set 0, is kept, as gusmidi plays only those
source = f"$(DEBIAN_SITE)/main/t/timgm6mb-soundfont/timgm6mb-soundfont_{pkgver}.orig.tar.gz"
sha256 = "af8f3a00e416dfb262bcaa904a1c84df04a51b72bbc1313aed012bc754bdf99b"
# no tests
options = ["!check"]


def build(self):
    self.mkdir("pat")
    self.do("unsf", "-s", "-m", "../TimGM6mb.sf2", wrksrc="pat")
    # The config's bank 0 and drumset 0, and the patches they name
    cfg = self.cwd / "pat/TimGM6mb.cfg"
    keep, names, section = [], set(), None
    for line in cfg.read_text().splitlines():
        words = line.split("#")[0].split()
        if words and words[0] in ("bank", "drumset"):
            section = words[0] if len(words) > 1 and words[1] == "0" else None
            if section:
                keep.append(line)
            continue
        if words and words[0].isdigit():
            if section:
                keep.append(line)
                names.add(words[1])
            continue
        if not section:
            keep.append(line)
    self.mkdir("gm")
    (self.cwd / "gm/TimGM6mb.cfg").write_text("\n".join(keep) + "\n")
    for n in sorted(names):
        name = n if n.endswith(".pat") else n + ".pat"
        self.mkdir(f"gm/{name}".rsplit("/", 1)[0], parents=True)
        self.cp(f"pat/{name}", f"gm/{name}")


def install(self):
    self.install_files("gm", "usr/share/midi", name="timgm6mb")
