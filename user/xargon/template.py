pkgname = "xargon"
pkgver = "0_git20150712"
pkgrel = 4
_commit = "adda88b1de96f112ad57882459a5444f756abe69"
archs = ["riscv64"]
build_style = "makefile"
make_build_args = ["-f", "skinkmax/Makefile"]
hostmakedepends = ["pkgconf"]
makedepends = [
    "adplug-devel",
    "libbinio-devel",
    "libgus-devel",
    "libskinkmax-devel",
    "linux-headers",
]
# the three episodes, so it plays as installed
depends = ["xargon-data"]
pkgdesc = "Xargon, Epic MegaGames' platformer, on Skink Max's framebuffer"
license = "GPL-3.0-only"
url = "https://github.com/Malvineous/xargon"
source = f"{url}/archive/{_commit}.tar.gz"
sha256 = "d8284aa6ea065847c9a238aade4d6003aad4cc4dd6480c158f533b99dbe39803"
# Adam Nielsen's port of Allen Pilgrim's source (released with the game
# as freeware in 2008), with a Skink Max layer (files/skinkmax/, on libskinkmax)
# in place of SDL 1.2: VGA's 320x200 page in the framebuffer's 8-bit
# mode, shown as the game flips to it, at VGA's 70 Hz; the keyboard as
# the game's own KEYBOARD.C and the BIOS had it, from the virtual
# terminal, the first pad's buttons as its keys; the clock the BIOS's
# 18.2 Hz tick; WORX's Sound Blaster calls on Skink Max's hardware, the
# CMF music on the OPL3 (/dev/opl3) by AdPlug's CMF player and real OPL,
# in place of the OPL emulator and libgamemusic, the sound effects on the
# Gravis Ultrasound (/dev/gus, libgus). The game's code is
# compiled as the C it is. Its data in /usr/share/games/xargon; each
# player's settings, high scores and saves in ~/.local/share/xargon
tool_flags = {
    "CFLAGS": ["-O3", "-flto", "-mtune=sifive-7-series"],
    "CXXFLAGS": ["-O3", "-flto", "-mtune=sifive-7-series"],
    "LDFLAGS": ["-flto", "-mtune=sifive-7-series"],
}
# As duke3d and rott: DOS-era code, never written to avoid signed
# overflow, which the int hardening turns into a trap
hardening = ["!int"]
# no tests
options = ["!check"]


def post_extract(self):
    self.cp(self.files_path / "skinkmax", "skinkmax", recursive=True)


def install(self):
    for episode in ["1", "2", "3"]:
        self.install_bin(f"build-skinkmax/xargon{episode}")
        self.install_file(
            self.files_path / f"xargon{episode}.desktop",
            "usr/share/applications",
        )
