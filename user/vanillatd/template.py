pkgname = "vanillatd"
pkgver = "0_git20261118"
pkgrel = 7
_commit = "9103a8e5aa9189ac222b74b5e439d0ae2c4fc39a"
archs = ["riscv64"]
build_style = "cmake"
configure_args = [
    "-DSKINKMAX=ON",
    "-DBUILD_VANILLATD=ON",
    "-DBUILD_VANILLARA=OFF",
]
hostmakedepends = ["cmake", "git", "ninja"]
makedepends = ["libgus-devel", "libskinkmax-devel", "linux-headers"]
pkgdesc = "Command & Conquer (Vanilla Conquer), on Skink Max's framebuffer"
license = "GPL-3.0-or-later"
url = "https://github.com/TheAssemblyArmada/Vanilla-Conquer"
source = f"{url}/archive/{_commit}.tar.gz"
sha256 = "f075f2cd0249f873bd1197dbc7c298aa89f0c3c4829a5d50af1148d4fb9e4f8d"
# Skink Max backends (files/common/, on libskinkmax; 01, the SKINKMAX
# option) in place of SDL2 and OpenAL: the game's 640x400 screen in the
# framebuffer's 8-bit mode, its palette the hardware's, set with the frame
# it was set for, at the core's 70 Hz, copied there only when something on
# it changed; the keyboard from the virtual terminal, the mouse and player
# 1's pad from their event devices, the pad as SDL2's game controller has
# it, its d-pad moving the pointer as its left stick does; the sounds,
# speech, music and the movies' sound on the Gravis Ultrasound (/dev/gus,
# libgus), each a voice of the card's playing its two buffers round in the
# card's memory, the card mixing them. A movie that falls behind sets the
# palette of a frame it skipped, not the empty one of the frame it draws,
# which upstream sets, the screen going black (02). A vehicle jumping to a
# new track shifts its path with memmove, not upstream's memcpy of the
# overlapping array, which fortify stops with a trap (SIGILL) (03).
# Tiberian Dawn only.
# The game's data isn't packaged: each player's copy goes in
# ~/.local/share/games/vanillatd (the freeware CD's files, the GDI and Nod
# discs' in gdi/ and nod/); settings and saves stay in
# ~/.config/vanilla-conquer/vanillatd
tool_flags = {
    "CFLAGS": ["-O3", "-flto", "-mtune=sifive-7-series"],
    "CXXFLAGS": ["-O3", "-flto", "-mtune=sifive-7-series"],
    "LDFLAGS": ["-flto", "-mtune=sifive-7-series"],
}
# As duke3d and rott: 1995 code, never written to avoid signed overflow,
# which the int hardening turns into a trap (SIGILL, mid-mission)
hardening = ["!int"]
# no tests
options = ["!check"]


def post_extract(self):
    for f in [
        "soundio_skinkmax.cpp",
        "soundio_skinkmax.h",
        "video_skinkmax.cpp",
        "vqaaudio_skinkmax.cpp",
        "wwkeyboard_skinkmax.cpp",
        "wwkeyboard_skinkmax.h",
    ]:
        self.cp(self.files_path / "common" / f, "common")


def install(self):
    self.install_bin("build/vanillatd")
    # a menu entry, with upstream's icon
    self.install_file(
        self.files_path / "vanillatd.desktop", "usr/share/applications"
    )
    self.install_file(
        "resources/vanillatd_icon.svg",
        "usr/share/icons/hicolor/scalable/apps",
        name="vanillatd.svg",
    )
