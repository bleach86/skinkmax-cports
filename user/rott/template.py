pkgname = "rott"
pkgver = "2026.11.29"
pkgrel = 9
_tag = "20261129"
archs = ["riscv64"]
build_style = "makefile"
make_build_args = ["-f", "skinkmax/Makefile"]
hostmakedepends = ["pkgconf"]
makedepends = ["jfaudiolib-devel", "libskinkmax-devel", "linux-headers"]
# the shareware episode, so it plays as installed
depends = ["rott-shareware"]
pkgdesc = "Rise of the Triad (Taradino) on Skink Max's framebuffer"
license = "GPL-2.0-or-later"
url = "https://github.com/fabiangreffrath/taradino"
source = f"{url}/archive/refs/tags/{_tag}.tar.gz"
sha256 = "8c109a7084fe7f6c3f812aa21842532413652e4762dd7d50cce6a193267242a9"
# The Skink Max layer (files/skinkmax/, on libskinkmax; 01) in place of
# SDL: the picture on the framebuffer, the keyboard from the virtual
# terminal, the mouse and joysticks from their event devices, the sound
# effects on the GUS, each a voice of the card's, the card mixing them, or
# through ALSA without one, the music on the OPL3 by Apogee's own AL_MIDI:
# jfaudiolib, the shared library duke3d's also on. The shareware game's
# demos played: its demo header has 5 players' PlayerHasGun, not 11, so
# upstream read them 4 bytes off. ROTT_FPS=n gives the frame rate every n
# seconds, ROTT_BENCH=from,to the frames between those seconds, then
# quits: with DEMOEXIT, 33.7 fps in the demos against the game's 35. The
# game's data where upstream has it: each player's own in
# ~/.local/share/taradino, then /usr/share/games/rott, the shareware
# episode's
tool_flags = {"CFLAGS": ["-O3", "-flto"], "LDFLAGS": ["-flto"]}
# As duke3d: DOS-era code, never written to avoid signed overflow, which
# the int hardening turns into a trap
hardening = ["!int"]
# no tests
options = ["!check"]


def post_extract(self):
    self.cp(self.files_path / "skinkmax", "skinkmax", recursive=True)


def install(self):
    self.install_bin("build-skinkmax/rott")
    # CMake's menu entry and icon, as rott
    self.install_file(
        self.files_path / "rott.desktop", "usr/share/applications"
    )
    self.install_file(
        "misc/taradino.png",
        "usr/share/icons/hicolor/128x128/apps",
        name="rott.png",
    )
