pkgname = "vanillara"
pkgver = "0_git20261118"
pkgrel = 4
_commit = "9103a8e5aa9189ac222b74b5e439d0ae2c4fc39a"
archs = ["riscv64"]
build_style = "cmake"
configure_args = [
    "-DSKINKMAX=ON",
    "-DBUILD_VANILLATD=OFF",
    "-DBUILD_VANILLARA=ON",
]
hostmakedepends = ["cmake", "git", "ninja"]
makedepends = ["libgus-devel", "libskinkmax-devel", "linux-headers"]
pkgdesc = "Red Alert (Vanilla Conquer), on Skink Max's framebuffer"
license = "GPL-3.0-or-later"
url = "https://github.com/TheAssemblyArmada/Vanilla-Conquer"
source = f"{url}/archive/{_commit}.tar.gz"
sha256 = "f075f2cd0249f873bd1197dbc7c298aa89f0c3c4829a5d50af1148d4fb9e4f8d"
# vanillatd's patches and files (patches/ and files/common/ are links),
# its Skink Max backends and all: Red Alert alone, as vanillatd builds
# Tiberian Dawn. The game's data isn't packaged: each player's copy goes in
# ~/.local/share/games/vanillara (the freeware CDs' files, the Allied and
# Soviet discs' in allied/ and soviet/); settings and saves stay in
# ~/.config/vanilla-conquer/vanillara
tool_flags = {
    "CFLAGS": ["-O3", "-flto", "-mtune=sifive-7-series"],
    "CXXFLAGS": ["-O3", "-flto", "-mtune=sifive-7-series"],
    "LDFLAGS": ["-flto", "-mtune=sifive-7-series"],
}
# As vanillatd: 1996 code, never written to avoid signed overflow, which
# the int hardening turns into a trap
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
    self.install_bin("build/vanillara")
    # a menu entry, with upstream's icon
    self.install_file(
        self.files_path / "vanillara.desktop", "usr/share/applications"
    )
    self.install_file(
        "resources/vanillara_icon.svg",
        "usr/share/icons/hicolor/scalable/apps",
        name="vanillara.svg",
    )
