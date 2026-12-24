pkgname = "doom"
pkgver = "3.1.1"
pkgrel = 1
archs = ["riscv64"]
build_style = "makefile"
# heretic's patches and files (links): Chocolate Doom alone, as heretic
# builds Chocolate Heretic
make_build_args = ["-f", "skinkmax/Makefile", "GAME=doom"]
make_use_env = True
makedepends = [
    "libgus-devel",
    "libgusmidi-devel",
    "libopl3-devel",
    "libskinkmax-devel",
    "libskinkmax-txt-devel",
]
# the shareware episode, so it plays as installed
depends = [
    "doom-wad-shareware",
    "libgusmidi>=1.0-r2",
    "libskinkmax-txt>=1.1",
    "libskinkmax>=1.2-r1",
]
pkgdesc = "Doom on Skink Max's framebuffer, its sound on the GUS and OPL3"
license = "GPL-2.0-or-later"
url = "https://www.chocolate-doom.org"
source = f"https://github.com/chocolate-doom/chocolate-doom/archive/refs/tags/chocolate-doom-{pkgver}.tar.gz"
sha256 = "1edcc41254bdc194beb0d33e267fae306556c4d24110a1d3d3f865717f25da23"
# scheduled for an in-order core, as Skink Max's is
tool_flags = {
    "CFLAGS": ["-O3", "-flto", "-mtune=sifive-7-series"],
    "LDFLAGS": ["-flto", "-mtune=sifive-7-series"],
}
# Doom's fixed-point maths overflows signed integers by design
hardening = ["!int"]
# no tests
options = ["!check"]


def post_extract(self):
    # the Skink Max files, upstream lacks: into the tree (files/'s are
    # links to heretic's)
    for d in ["opl", "skinkmax", "src"]:
        self.cp((self.files_path / d).resolve(), ".", recursive=True)


def pre_build(self):
    self.make_build_args += ["CC=" + self.get_tool("CC")]


def install(self):
    self.install_bin("build-skinkmax/doom/doom")
    # chocolate-setup, Doom's: its sound, controls and the IWAD to play
    self.install_bin("build-skinkmax/doom/doom-setup")
    # Chocolate Doom's menu entry and icon, as doom
    self.install_file(
        self.files_path / "doom.desktop", "usr/share/applications"
    )
    self.install_file(
        "data/doom.png",
        "usr/share/icons/hicolor/128x128/apps",
    )
    self.install_file(
        self.files_path / "doom-setup.desktop", "usr/share/applications"
    )
    self.install_file(
        "data/setup.png",
        "usr/share/icons/hicolor/128x128/apps",
        name="doom-setup.png",
    )
