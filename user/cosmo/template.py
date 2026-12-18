pkgname = "cosmo"
pkgver = "0_git20260324"
pkgrel = 4
_commit = "6fff1a31cf12e33d48b51c56e1880fc20b4e6ceb"
archs = ["riscv64"]
build_style = "makefile"
make_build_args = ["-f", "skinkmax/Makefile"]
hostmakedepends = ["pkgconf"]
# SDL's headers alone, for its types: no SDL library is linked
makedepends = [
    "libgus-devel",
    "libopl3-devel",
    "libskinkmax-devel",
    "linux-headers",
    "sdl2-compat-devel",
]
# the shareware episode, so it plays as installed
depends = ["cosmo-shareware"]
pkgdesc = "Cosmo's Cosmic Adventure (Cosmo-Engine), on Skink Max's framebuffer"
license = "GPL-2.0-or-later"
url = "https://github.com/yuv422/cosmo-engine"
source = f"{url}/archive/{_commit}.tar.gz"
sha256 = "1aa34dc989008b14e72a64eaadce9444c70e6f21ed937ab0dbf214b45f3322bc"
# A Skink Max backend (files/skinkmax/, on libskinkmax) in place of SDL and
# SDL_mixer: the 320x200 screen in the framebuffer's 8-bit mode, its 16
# colours the hardware palette's first, and the exit screen's text in its
# 640x400; the keyboard from the virtual terminal, the first pad from its
# event device, as SDL's events; the sound as the game's own code played
# it (Cosmore's reconstruction of its source), from a thread at the PC
# timer's rate it set: the music on the OPL3 (libopl3), written as the
# game wrote the AdLib, in place of the OPL emulator; the effects' beeps
# on the PC speaker, a voice of the Gravis Ultrasound (/dev/gus,
# libgus). It finds the game's files in ~/.local/share/games/cosmo
# first, then in /usr/share/games/cosmo, and keeps each player's
# settings, high scores and saves in ~/.local/share/cosmo-engine
tool_flags = {
    "CFLAGS": ["-O3", "-flto", "-mtune=sifive-7-series"],
    "LDFLAGS": ["-flto", "-mtune=sifive-7-series"],
}
# no tests
options = ["!check"]


def post_extract(self):
    self.cp(self.files_path / "skinkmax", "skinkmax", recursive=True)


def install(self):
    self.install_bin("build-skinkmax/cosmo")
    # a menu entry; upstream has no icon
    self.install_file(
        self.files_path / "cosmo.desktop", "usr/share/applications"
    )
