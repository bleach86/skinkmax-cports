pkgname = "heretic"
pkgver = "3.1.1"
pkgrel = 11
archs = ["riscv64"]
build_style = "makefile"
# files/skinkmax/Makefile: Chocolate Heretic alone, on Skink Max's
# framebuffer, a virtual terminal's keyboard, evdev's mouse and the first
# gamepad (libskinkmax), the sound effects on the GUS (libgus), or through ALSA
# without one, and the music on the GUS (libgusmidi), or the OPL3, the
# startup and exit text screens on libskinkmax-txt, no SDL
make_build_args = ["-f", "skinkmax/Makefile"]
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
    "heretic-shareware",
    "libgusmidi>=1.0-r2",
    "libskinkmax-txt>=1.1",
    "libskinkmax>=1.2-r1",
]
pkgdesc = "Heretic on Skink Max's framebuffer, its sound on the GUS and OPL3"
license = "GPL-2.0-or-later"
url = "https://www.chocolate-doom.org"
source = f"https://github.com/chocolate-doom/chocolate-doom/archive/refs/tags/chocolate-doom-{pkgver}.tar.gz"
sha256 = "1edcc41254bdc194beb0d33e267fae306556c4d24110a1d3d3f865717f25da23"
# scheduled for an in-order core, as Skink Max's is: 2% faster in demo 2
tool_flags = {
    "CFLAGS": ["-O3", "-flto", "-mtune=sifive-7-series"],
    "LDFLAGS": ["-flto", "-mtune=sifive-7-series"],
}
# Heretic's fixed-point maths overflows signed integers by design
hardening = ["!int"]
# no tests
options = ["!check"]


def post_extract(self):
    # the Skink Max files, upstream lacks: into the tree
    for d in ["opl", "skinkmax", "src"]:
        self.cp((self.files_path / d).resolve(), ".", recursive=True)


def pre_build(self):
    self.make_build_args += ["CC=" + self.get_tool("CC")]


def install(self):
    self.install_bin("build-skinkmax/heretic/heretic")
    # Chocolate Heretic's menu entry and icon, as heretic
    self.install_file(
        self.files_path / "heretic.desktop", "usr/share/applications"
    )
    self.install_file(
        "data/heretic.png",
        "usr/share/icons/hicolor/128x128/apps",
    )
