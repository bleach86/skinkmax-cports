pkgname = "duke3d"
pkgver = "0_git20261208"
pkgrel = 5
_commit = "1f319c7c1c4914c0595b00943fa2e3fa68c0c67b"
# the submodules' commits, as JFDuke3D's own pins them
_jfbuild = "cea2e55cefb65bc5c3bf536a0aec6e115350c269"
_jfmact = "731c0cc4aabd3cc0f510c9322825f1b61b2e47b3"
_jfaudiolib = "9a10db00ae8053a549ccb745a1e240b51bb3a7e0"
archs = ["riscv64"]
build_style = "makefile"
make_build_args = ["-f", "skinkmax/Makefile"]
makedepends = ["alsa-lib-devel", "libgus-devel"]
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
    "0ddb362fed0e758ad6abecd74cda0b1407967d7fb9f83d73b31822ffe9ad8fce",
    "f2a76838e580b0311c307c697f15a9838b29bee549300b536db134e0792ae101",
    "64d4378500aaa47341734f79f7ae7b99e4171fdc03f4d6452fd0f5cb3ce41792",
    "8d09653d6e91ffc66ebde14880d7d964a37c47cdaef99516d98f829d226b5583",
]
# The Skink Max layer (patches/01-skinkmax.patch, from czduke's) in place
# of SDL: the picture on the framebuffer, the keyboard from the virtual
# terminal, the mouse from its event device, the sound effects on the
# GUS, each a voice of the card's, the card mixing them (07), or through
# ALSA without one, the music on the OPL3 by Apogee's own AL_MIDI (from
# Rise of the Triad's source release) with the game's own instruments;
# the original 1.5 demos played (02); the renderer's line loops rewritten for RV64 (03),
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
