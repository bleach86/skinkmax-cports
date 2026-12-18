pkgname = "wolf3d"
pkgver = "2026.12.14"
pkgrel = 6
_tag = "20261214"
archs = ["riscv64"]
build_style = "makefile"
make_build_args = ["-f", "skinkmax/Makefile"]
hostmakedepends = ["pkgconf"]
makedepends = [
    "libgus-devel",
    "libopl3-devel",
    "libskinkmax-devel",
    "libskinkmax-sdl-devel",
    "linux-headers",
]
# the shareware episode, so it plays as installed
depends = ["wolf3d-shareware"]
pkgdesc = "Wolfenstein 3D (Intenseflow), on Skink Max's framebuffer"
# Intenseflow's choice of id's licence or the GPL, version 2
license = "GPL-2.0-only"
url = "https://github.com/fabiangreffrath/intenseflow"
source = f"{url}/archive/refs/tags/{_tag}.tar.gz"
sha256 = "f9605a7aa15442f50bc9bcfc9bc4f03b055c31491c200aab53e838fa765629ae"
# libskinkmax-sdl in place of SDL 3, with the game's own surfaces and
# window (files/skinkmax/, on libskinkmax): the game's 320x200 screen in
# the framebuffer's 8-bit mode with the hardware's palette, at the core's
# 70 Hz; the keyboard from the virtual terminal, the mouse and pads from
# their event devices; the AdLib music and sound effects on the OPL3
# (libopl3), its registers written at the AdLib timer's 700 Hz, in place
# of the OPL emulator, and the digitized sounds and the PC speaker on the
# Gravis Ultrasound (/dev/gus, libgus). Upstream's intenseflow, as wolf3d;
# it finds the data in ~/.local/share/games/wolf3d first, then in
# /usr/share/games/wolf3d, and keeps each player's settings and saves in
# ~/.local/share/intenseflow
tool_flags = {
    "CFLAGS": ["-O3", "-flto", "-mtune=sifive-7-series"],
    "CXXFLAGS": ["-O3", "-flto", "-mtune=sifive-7-series"],
    "LDFLAGS": ["-flto", "-mtune=sifive-7-series"],
}
# id's fixed-point maths overflows signed integers by design
hardening = ["!int"]
# no tests
options = ["!check"]


def post_extract(self):
    self.cp(self.files_path / "skinkmax", "skinkmax", recursive=True)


def install(self):
    self.install_bin("build-skinkmax/intenseflow", name="wolf3d")
    # a menu entry, with upstream's icon, as wolf3d
    self.install_file(
        self.files_path / "wolf3d.desktop", "usr/share/applications"
    )
    self.install_file(
        "dist/intenseflow.png",
        "usr/share/icons/hicolor/128x128/apps",
        name="wolf3d.png",
    )
