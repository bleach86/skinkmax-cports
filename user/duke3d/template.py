pkgname = "duke3d"
pkgver = "0_git20260102"
pkgrel = 3
_commit = "55c5f9592d2a78e427a2bbdb13ce3c4c9ccf6f04"
# the submodules' commits, as JFDuke3D's own pins them
_jfbuild = "40a98be571e359a70fc60476899e4650e285dbca"
_jfmact = "731c0cc4aabd3cc0f510c9322825f1b61b2e47b3"
_jfaudiolib = "68be97f6d33d7be2421a6bea437f21c60d70f8bb"
archs = ["riscv64"]
build_style = "makefile"
make_build_args = ["-f", "skinkmax/Makefile"]
makedepends = ["alsa-lib-devel"]
# the shareware episode, so it plays as installed
depends = ["duke3d-shareware"]
pkgdesc = "Duke Nukem 3D (JFDuke3D) on Skink Max's framebuffer"
license = "GPL-2.0-or-later AND custom:BUILDLIC"
url = "https://github.com/jonof/jfduke3d"
source = [
    f"{url}/archive/{_commit}.tar.gz",
    f"https://github.com/jonof/jfbuild/archive/{_jfbuild}.tar.gz",
    f"https://github.com/jonof/jfmact/archive/{_jfmact}.tar.gz",
    f"https://github.com/jonof/jfaudiolib/archive/{_jfaudiolib}.tar.gz",
]
source_paths = [".", "jfbuild", "jfmact", "jfaudiolib"]
sha256 = [
    "cac7159bb7aa4f7b2519a29946c33f60ef4af21e51a2ae9d90fb3ed6bc4e88c1",
    "0b456114551810baa55f82bc3e2f2897816a9216277f564a22cf853fdcdc10bf",
    "64d4378500aaa47341734f79f7ae7b99e4171fdc03f4d6452fd0f5cb3ce41792",
    "407d98620648ba6beb231d728950a98f261c4fc3127be4f0dbcdd984e7476676",
]
# The Skink Max layer (patches/01-skinkmax.patch, from czduke's) in place
# of SDL: the picture on the framebuffer, the keyboard from the virtual
# terminal, the mouse from its event device, the sound effects through
# ALSA, the music on the OPL3 by Apogee's own AL_MIDI (from Rise of the
# Triad's source release) with the game's own instruments; the original
# 1.5 demos played (02); the renderer's line loops rewritten for RV64 (03),
# built -O3 with LTO: 22.3 fps in a demo against 15.6 before. The game's
# data where upstream has it: each player's own in ~/.jfduke3d, with its
# configuration, saves and log, then DATADIR, /usr/share/games/jfduke3d,
# the shareware episode's (06)
tool_flags = {"CFLAGS": ["-O3", "-flto"], "LDFLAGS": ["-flto"]}
# The Build engine's fixed-point maths overflows signed integers by design
hardening = ["!int"]
# no tests
options = ["!check"]


def install(self):
    self.install_bin("build-skinkmax/duke3d")
    self.install_license("jfbuild/buildlic.txt")
    # a menu entry, which upstream hasn't, with upstream's icon
    self.install_file(
        self.files_path / "duke3d.desktop", "usr/share/applications"
    )
    self.install_file(
        "rsrc/game.png",
        "usr/share/icons/hicolor/128x128/apps",
        name="duke3d.png",
    )
