# The console font: Terminus normal 8x16 as Terminus builds it for
# IBM-437 (ter-i16n), with the rarest CP437 characters' places given to
# Terminus's own glyphs for kew's bars, braille and icons. 256 glyphs, so
# the console keeps its 16 colours
pkgname = "font-terminus-skinkmax"
pkgver = "4.49.1"
pkgrel = 0
hostmakedepends = ["python"]
pkgdesc = "Terminus console font for Skink Max"
license = "OFL-1.1"
url = "https://terminus-font.sourceforge.net"
source = f"$(SOURCEFORGE_SITE)/terminus-font/terminus-font-{pkgver}.tar.gz"
sha256 = "d961c1b781627bf417f9b340693d64fc219e0113ad3a3af1a3424c7aa373ef79"
# no tests
options = ["!check"]

# out: the 18 mixed single/double box corners and ₧ ⌐ ⁿ; in: ▁▂▃▅▆▇,
# the braille kew's visualizer uses, ━ ↻ © ‖
_swap = {
    "2552": "2581",
    "2553": "2582",
    "2555": "2583",
    "2556": "2585",
    "2558": "2586",
    "2559": "2587",
    "255B": "2840",
    "255C": "28C0",
    "255E": "28C4",
    "255F": "28E0",
    "2561": "28E4",
    "2562": "28E6",
    "2564": "28F4",
    "2565": "28F6",
    "2567": "28F7",
    "2568": "28FE",
    "256A": "28FF",
    "256B": "2501",
    "20A7": "21BB",
    "2310": "00A9",
    "207F": "2016",
}

# characters Terminus hasn't, shown with a glyph that has: pause ⏸ as ‖,
# stop ⏹ as ■, previous ⏮ and next ⏭ as < > (kew's own choice where
# those are missing), shuffle ⇄ as ↔, ⇉ ⇇ as » «, ❤ as ♥
_alias = [
    "2016 23F8",
    "25A0 23F9",
    "003C 23EE",
    "003E 23ED",
    "2194 21C4",
    "00BB 21C9",
    "00AB 21C7",
    "2665 2764",
]


def build(self):
    with open(self.cwd / "uni/ibm-437.uni") as f:
        uni = f.read().split()
    for k in _swap:
        if k not in uni:
            self.error(f"{k} is not in Terminus's IBM-437 set")
    with open(self.cwd / "skinkmax.uni", "w") as f:
        f.write("".join(_swap.get(u, u) + "\n" for u in uni))
    with open(self.cwd / "skinkmax.dup", "w") as f:
        f.write("".join(a + "\n" for a in _alias))

    # Terminus's Makefile rule for ter-i16n.psf, with our tables
    self.do(
        "sh",
        "-c",
        "python3 bin/ucstoany.py ter-u16n.bdf IBM CP437 "
        "uni/cntrl.uni uni/ascii-h.uni skinkmax.uni | "
        "python3 bin/bdftopsf.py -o SkinkMax-Terminus16.psf "
        "dup/cntrl.dup dup/ascii-h.dup dup/ibm-437.dup skinkmax.dup",
    )
    self.do("gzip", "-9n", "SkinkMax-Terminus16.psf")


def install(self):
    self.install_file("SkinkMax-Terminus16.psf.gz", "usr/share/consolefonts")
    self.install_license("OFL.TXT")
