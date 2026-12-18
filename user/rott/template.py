pkgname = "rott"
pkgver = "2026.11.29"
pkgrel = 7
_tag = "20261129"
# jfaudiolib as duke3d has it, with the same ALSA, OPL3 and GUS drivers (02,
# 03, 04)
_jfaudiolib = "68be97f6d33d7be2421a6bea437f21c60d70f8bb"
archs = ["riscv64"]
build_style = "makefile"
make_build_args = ["-f", "skinkmax/Makefile"]
makedepends = ["alsa-lib-devel", "libgus-devel"]
# the shareware episode, so it plays as installed
depends = ["rott-shareware"]
pkgdesc = "Rise of the Triad (Taradino) on Skink Max's framebuffer"
license = "GPL-2.0-or-later"
url = "https://github.com/fabiangreffrath/taradino"
source = [
    f"{url}/archive/refs/tags/{_tag}.tar.gz",
    f"https://github.com/jonof/jfaudiolib/archive/{_jfaudiolib}.tar.gz",
]
source_paths = [".", "jfaudiolib"]
sha256 = [
    "8c109a7084fe7f6c3f812aa21842532413652e4762dd7d50cce6a193267242a9",
    "407d98620648ba6beb231d728950a98f261c4fc3127be4f0dbcdd984e7476676",
]
# The Skink Max layer (patches/01-skinkmax.patch) in place of SDL: the
# picture on the framebuffer, the keyboard from the virtual terminal, the
# mouse and joysticks from their event devices, the sound effects on the
# GUS, each a voice of the card's, the card mixing them, or through
# jfaudiolib's ALSA driver without one, the music on the OPL3 by Apogee's
# own AL_MIDI (02, 03, 04, as duke3d's). The shareware game's demos
# played: its demo header has 5 players' PlayerHasGun, not 11, so upstream
# read them 4 bytes off. ROTT_FPS=n gives the frame rate every n seconds,
# ROTT_BENCH=from,to the frames between those seconds, then quits: with
# DEMOEXIT, 33.7 fps in the demos against the game's 35. The game's data
# where upstream has it: each player's own in ~/.local/share/taradino,
# then /usr/share/games/rott, the shareware episode's
tool_flags = {"CFLAGS": ["-O3", "-flto"], "LDFLAGS": ["-flto"]}
# As duke3d: DOS-era code, never written to avoid signed overflow, which
# the int hardening turns into a trap
hardening = ["!int"]
# no tests
options = ["!check"]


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
