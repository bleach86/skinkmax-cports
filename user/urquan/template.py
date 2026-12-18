pkgname = "urquan"
pkgver = "0.8.0"
pkgrel = 3
archs = ["riscv64"]
build_wrksrc = "sc2"
build_style = "makefile"
make_build_args = ["-f", "skinkmax/Makefile"]
makedepends = [
    "libgus-devel",
    "libmikmod-devel",
    "libpng-devel",
    "libvorbis-devel",
    "linux-headers",
    "zlib-ng-compat-devel",
]
# the game's content
depends = [f"urquan-data={pkgver}-r{pkgrel}"]
pkgdesc = "Ur-Quan Masters (Star Control II), on Skink Max's framebuffer"
license = "GPL-2.0-or-later"
url = "https://sc2.sourceforge.net"
source = (
    f"https://github.com/z-erica/sc2-uqm/archive/refs/tags/v{pkgver}.tar.gz"
)
sha256 = "bf65c4346ed316800e45f67805a14cf22bf96bb7585a5e42ad4999176b8301ed"
# The Skink Max layer (patches/01-skinkmax.patch) in place of SDL 2: the
# game's 320x240 screens composed and shown in the framebuffer's 320x240
# mode, 32 bits a pixel, doubled by the hardware; SDL's surfaces in
# software; the keyboard from the virtual terminal and pads from their
# event devices (Cave Story's code); the sound on the GUS, as the DOS game
# had it: the music, the original's MOD files, by MikMod's own GUS driver
# (drv_ultra on libgus) and the effects on voices of their own,
# their samples in the card's memory. Not Chimera's uqm, which is the
# SDL 2 build, for X: this one is urquan, its content apart, in
# /usr/share/games/urquan. Each player's settings and saves in ~/.uqm, as
# upstream has them
# no tests
options = ["!check"]


def install(self):
    self.install_bin("build-skinkmax/urquan")
    # COPYING holds the content's licence, CC BY-NC-SA 2.5
    self.install_license("COPYING", pkgname="urquan-data")
    self.install_files("content", "usr/share/games", name="urquan")
    # a menu entry, which upstream hasn't, with its Symbian port's icon
    self.install_file(
        self.files_path / "urquan.desktop", "usr/share/applications"
    )
    self.install_file(
        "src/symbian/uqm.svg",
        "usr/share/icons/hicolor/scalable/apps",
        name="urquan.svg",
    )
    # the 3DO's music and speech: not yet
    self.uninstall("usr/share/games/urquan/addons")


@split("data")
def _(self):
    self.subdesc = "content"
    self.license = "CC-BY-NC-SA-2.5"
    return ["usr/share/games/urquan", "usr/share/licenses/urquan-data"]
