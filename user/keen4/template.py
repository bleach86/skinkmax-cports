pkgname = "keen4"
pkgver = "1.1_git20261212"
pkgrel = 7
_commit = "64652f1b3f5005c928c9867630e2008c7a5f34b1"
archs = ["riscv64"]
build_style = "makefile"
make_build_args = ["-f", "skinkmax/Makefile"]
makedepends = [
    "libgus-devel",
    "libopl3-devel",
    "libskinkmax-devel",
    "linux-headers",
]
# the shareware episode, so it plays as installed
depends = ["keen4-shareware"]
pkgdesc = "Commander Keen 4 (Omnispeak), on Skink Max's framebuffer"
license = "GPL-2.0-or-later"
url = "https://github.com/sulix/omnispeak"
source = f"{url}/archive/{_commit}.tar.gz"
sha256 = "9968a72c0cfade11ec7d7c05c521af13a269c95acd0137fe6ad11b8efd90ca4d"
# Skink Max backends for Omnispeak's video, input and sound
# (files/src/id_*_skinkmax.c, on libskinkmax) in place of SDL: the EGA's
# 320x200 screen in the framebuffer's 8-bit mode, its 16 colours the
# hardware palette's first, at the core's 70 Hz; the keyboard from the
# virtual terminal as the XT's scancodes, the pads from their event
# devices; the AdLib music and sound effects on the OPL3 (libopl3), the
# PIT's timer 0 libskinkmax's, in place of the OPL emulator, and the PC
# speaker on the Gravis Ultrasound (/dev/gus, libgus's gusspeaker.h). Keen
# 4 only, the episode whose data is packaged; it finds the data in
# ~/.local/share/games/keen4 first, then in /usr/share/games/keen4, and
# keeps each player's settings and saves in ~/.local/share/omnispeak
tool_flags = {
    "CFLAGS": ["-O3", "-flto", "-mtune=sifive-7-series"],
    "LDFLAGS": ["-flto", "-mtune=sifive-7-series"],
}
# id's fixed-point maths overflows signed integers by design
hardening = ["!int"]
# no tests
options = ["!check"]


def post_extract(self):
    self.cp(self.files_path / "skinkmax", "skinkmax", recursive=True)
    self.cp(self.files_path / "src/id_in_skinkmax.c", "src/id_in_skinkmax.c")
    self.cp(self.files_path / "src/id_sd_skinkmax.c", "src/id_sd_skinkmax.c")
    self.cp(self.files_path / "src/id_vl_skinkmax.c", "src/id_vl_skinkmax.c")


def install(self):
    self.install_bin("build-skinkmax/omnispeak", name="keen4")
    # Omnispeak's own files for the episode (its actions, the tables
    # taken from the original's executable)
    for f in sorted((self.cwd / "data/keen4").iterdir()):
        self.install_file(f, "usr/share/omnispeak/keen4")
    # a menu entry, with upstream's icon, as keen4
    self.install_file(
        self.files_path / "keen4.desktop", "usr/share/applications"
    )
    self.install_file(
        "unixicon.png",
        "usr/share/icons/hicolor/64x64/apps",
        name="keen4.png",
    )
