pkgname = "duke3d"
pkgver = "0_git20261228"
pkgrel = 2
_commit = "504ce63834615db8100e29fb40ef581d3dd3ba9c"
# the submodules' commits, as JFDuke3D's own pins them
_jfbuild = "cea2e55cefb65bc5c3bf536a0aec6e115350c269"
_jfmact = "731c0cc4aabd3cc0f510c9322825f1b61b2e47b3"
archs = ["riscv64"]
build_style = "makefile"
make_build_args = ["-f", "skinkmax/Makefile"]
hostmakedepends = ["pkgconf"]
makedepends = ["jfaudiolib-devel", "libskinkmax-devel", "linux-headers"]
# the shareware episode, so it plays as installed
depends = [
    "duke3d-shareware",
    "jfaudiolib>=0_git20261228-r2",
    "libskinkmax>=1.2",
]
pkgdesc = "Duke Nukem 3D (JFDuke3D) on Skink Max's framebuffer"
license = "GPL-2.0-or-later AND custom:BUILDLIC"
url = "https://github.com/jonof/jfduke3d"
source = [
    f"{url}/archive/{_commit}.tar.gz",
    f"https://github.com/jonof/jfbuild/archive/{_jfbuild}.tar.gz",
    f"https://github.com/jonof/jfmact/archive/{_jfmact}.tar.gz",
]
source_paths = [".", "jfbuild", "jfmact"]
sha256 = [
    "d596b021c674a60531c9bd8d0503c915694aa2f34f34fb78bcfa863923a32d6e",
    "f2a76838e580b0311c307c697f15a9838b29bee549300b536db134e0792ae101",
    "64d4378500aaa47341734f79f7ae7b99e4171fdc03f4d6452fd0f5cb3ce41792",
]
# The Skink Max layer (files/skinkmax/, from czduke's, on libskinkmax)
# in place of SDL: the picture on the framebuffer, the keyboard from the
# virtual terminal, the mouse from its event device, the first gamepad
# as SDL's game controller (libskinkmax's); the sound by Skink
# Max's jfaudiolib, the effects on the GUS, each a voice of the card's,
# the card mixing them, or through ALSA without one, the music on the
# GUS beside them, 8 voices the effects' at most and 16 the music's, the
# instruments each played as itself, or on the OPL3 by Apogee's own
# AL_MIDI with the game's own, with -opl3 or without a GUS (04). The
# original 1.5 demos played (02); the renderer's line loops rewritten
# for RV64, the slopes' as the DOS game's assembly has it (03), built
# -O3 with LTO. The game's data where upstream has it: each player's own
# in ~/.jfduke3d, with its configuration, saves and log, then DATADIR,
# /usr/share/games/jfduke3d, the shareware episode's
tool_flags = {"CFLAGS": ["-O3", "-flto"], "LDFLAGS": ["-flto"]}
# The Build engine's fixed-point maths overflows signed integers by design
hardening = ["!int"]
# no tests
options = ["!check"]


def post_extract(self):
    # the layer's file followed, sw's a link to duke3d's
    self.mkdir("skinkmax")
    for f in ["Makefile", "layer.c"]:
        self.cp((self.files_path / "skinkmax" / f).resolve(), "skinkmax")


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
