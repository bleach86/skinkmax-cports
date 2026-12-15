pkgname = "abuse"
pkgver = "0.9.1"
pkgrel = 2
# jfaudiolib as duke3d and rott have it, with the same ALSA and OPL3
# drivers (02, 03)
_jfaudiolib = "68be97f6d33d7be2421a6bea437f21c60d70f8bb"
archs = ["riscv64"]
build_style = "makefile"
make_build_args = ["-f", "skinkmax/Makefile"]
makedepends = ["alsa-lib-devel"]
# the sound effects and music, Bobby Prince's, downloaded
depends = ["abuse-sfx"]
pkgdesc = "Abuse, Crack dot Com's run and gun, on Skink Max's framebuffer"
license = "GPL-2.0-or-later AND custom:public-domain AND WTFPL"
url = "https://github.com/Xenoveritas/abuse"
source = [
    f"{url}/archive/refs/tags/v{pkgver}.tar.gz",
    f"https://github.com/jonof/jfaudiolib/archive/{_jfaudiolib}.tar.gz",
]
source_paths = [".", "jfaudiolib"]
sha256 = [
    "73d41d11a1d3681d32a2073182a4132fe4cf92bf45db344b516aa915259bee09",
    "407d98620648ba6beb231d728950a98f261c4fc3127be4f0dbcdd984e7476676",
]
# The Skink Max layer (patches/01-skinkmax.patch) in place of
# src/sdlport's SDL 2: the 320x200 picture on the framebuffer, the
# keyboard from the virtual terminal, the mouse and pads from their event
# devices (the pads as upstream's SDL game controllers), the sound
# effects through jfaudiolib's ALSA driver, the music (the HMI files as
# MIDI, upstream's hmi.cpp) on the OPL3 by Apogee's AL_MIDI (02, 03, as
# duke3d's). ABUSE_FPS=n gives the frame rate every n seconds,
# ABUSE_BENCH=from,to the frames between those seconds, then quits.
# The data, public domain, in /usr/share/games/abuse, with abuse-sfx's
# sfx and music; each player's settings and saves in ~/.abuse
tool_flags = {
    "CFLAGS": ["-O3", "-flto"],
    "CXXFLAGS": ["-O3", "-flto"],
    "LDFLAGS": ["-flto"],
}
# As duke3d and rott: DOS-era code, never written to avoid signed
# overflow, which the int hardening turns into a trap
hardening = ["!int"]
# no tests
options = ["!check"]


def install(self):
    self.install_bin("build-skinkmax/abuse")
    # data/CMakeLists.txt's list: all of data/ but the desktop files
    for f in ["abuse.lsp", "edit.lsp", "hardness.lsp", "defaults.prp"]:
        self.install_file(f"data/{f}", "usr/share/games/abuse")
    for d in ["lisp", "addon", "art", "levels", "netlevel"]:
        self.install_files(f"data/{d}", "usr/share/games/abuse")
    self.install_license("COPYING")
    # the menu entry upstream has but doesn't install, with its 32-pixel icon:
    # the menu's is 160, no size hicolor has
    self.install_file(
        "data/freedesktop/com.github.Xenoveritas.abuse.desktop",
        "usr/share/applications",
    )
    self.install_file(
        "doc/abuse.png",
        "usr/share/icons/hicolor/32x32/apps",
        name="com.github.Xenoveritas.abuse.png",
    )
