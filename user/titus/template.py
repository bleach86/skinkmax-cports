pkgname = "titus"
pkgver = "0.7.0_git20120216"
pkgrel = 0
_commit = "6540e8f2867f99aff54ad1a710ae6379ecb9c590"
archs = ["riscv64"]
build_style = "makefile"
make_build_args = ["-f", "skinkmax/Makefile"]
hostmakedepends = ["pkgconf"]
makedepends = [
    "libopl3-devel",
    "libskinkmax-devel",
    "libskinkmax-sdl-devel",
    "linux-headers",
]
depends = ["libskinkmax-sdl>=1.2"]
pkgdesc = "OpenTitus, Titus the Fox: To Marrakech and Back on Skink Max"
license = "GPL-3.0-or-later"
url = "https://github.com/stople/OpenTitus"
source = f"{url}/archive/{_commit}.tar.gz"
sha256 = "e520d1317bffd6f9a95806cc67bcb87746a85dca563f953bc2223327e6b6c8a1"
# On SDL 1.2's calls from libskinkmax-sdl: the 320x200 screen in the
# framebuffer's 32-bit mode, the keyboard from the virtual terminal; the
# AdLib's music and effects on the OPL3 (files/skinkmax/opl_skinkmax.c,
# Chocolate Doom 1.6.0's OPL calls on libopl3, in place of upstream's
# prebuilt library), the music from the game's own FOX.COM (files/
# skinkmax/skinkmax.c), not upstream's music.bin. It needs the player's
# own Titus the Fox for DOS, its TITUS folder in ~/.local/share/opentitus;
# its setup is /usr/share/titus/titus.conf, or a titus.conf there
tool_flags = {
    "CFLAGS": ["-O2", "-mtune=sifive-7-series"],
}
# no tests
options = ["!check"]


def post_extract(self):
    self.cp(self.files_path / "skinkmax", "skinkmax", recursive=True)


def install(self):
    self.install_bin("build-skinkmax/titus")
    self.install_file(self.files_path / "titus.conf", "usr/share/titus")
    self.install_file(
        self.files_path / "titus.desktop", "usr/share/applications"
    )
