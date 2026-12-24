pkgname = "freedoom"
pkgver = "0.13.0"
pkgrel = 1
hostmakedepends = ["asciidoc", "python-pillow"]
# upstream's launchers (freedoom1, freedoom2) are bash scripts; doom
# plays the game, the first port they try
depends = ["bash", "doom"]
pkgdesc = "Freedoom: Phase 1 and Phase 2, free games for Doom's engine"
license = "BSD-3-Clause"
url = "https://freedoom.github.io"
# The release's WADs, and the source for what upstream's install adds
# (dist/: the launchers, menu entries, icons and man pages)
source = [
    f"https://github.com/freedoom/freedoom/releases/download/v{pkgver}/freedoom-{pkgver}.zip",
    f"https://github.com/freedoom/freedoom/archive/refs/tags/v{pkgver}.tar.gz",
]
source_paths = ["release", "."]
sha256 = [
    "3f9b264f3e3ce503b4fb7f6bdcb1f419d93c7b546f4df3e874dd878db9688f59",
    "860edb005bcf0b2acf29d10fd9130c91025301764a4d0d6dcffc503fdf8d2c77",
]
# data, no tests
options = ["!check"]


def build(self):
    self.do(
        "make",
        "-C",
        "dist",
        "freedoom1.6",
        "freedoom2.6",
        "io.github.freedoom.Phase1.png",
        "io.github.freedoom.Phase2.png",
    )


# as upstream's install-freedoom, with the release's WADs and documents
def install(self):
    for n in ["1", "2"]:
        self.install_file(f"release/freedoom{n}.wad", "usr/share/games/doom")
        self.install_file(
            "dist/freedoom", "usr/bin", mode=0o755, name=f"freedoom{n}"
        )
        self.install_man(f"dist/freedoom{n}.6")
        self.install_file(
            f"dist/io.github.freedoom.Phase{n}.desktop",
            "usr/share/applications",
        )
        self.install_file(
            f"dist/io.github.freedoom.Phase{n}.metainfo.xml",
            "usr/share/metainfo",
        )
        self.install_file(
            f"dist/io.github.freedoom.Phase{n}.png",
            "usr/share/icons/hicolor/64x64/apps",
        )
    for f in [
        "CREDITS.txt",
        "CREDITS-MUSIC.txt",
        "NEWS.html",
        "README.html",
        "freedoom-manual-en.pdf",
        "freedoom-manual-es.pdf",
        "freedoom-manual-fr.pdf",
    ]:
        self.install_file(f"release/{f}", "usr/share/doc/freedoom")
    self.install_license("release/COPYING.txt")
