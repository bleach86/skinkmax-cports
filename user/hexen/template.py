pkgname = "hexen"
pkgver = "3.1.1"
pkgrel = 4
archs = ["riscv64"]
build_style = "makefile"
# heretic's patches (patches/ is a link): Chocolate Hexen alone, as
# heretic builds Chocolate Heretic
make_build_args = ["-f", "skinkmax/Makefile", "GAME=hexen"]
make_use_env = True
makedepends = ["alsa-lib-devel", "libgus-devel", "libopl3-devel"]
# the demo, so it plays as installed
depends = ["hexen-demo"]
pkgdesc = "Hexen on Skink Max's framebuffer, its sound on the GUS and OPL3"
license = "GPL-2.0-or-later"
url = "https://www.chocolate-doom.org"
source = f"https://github.com/chocolate-doom/chocolate-doom/archive/refs/tags/chocolate-doom-{pkgver}.tar.gz"
sha256 = "1edcc41254bdc194beb0d33e267fae306556c4d24110a1d3d3f865717f25da23"
# scheduled for an in-order core, as Skink Max's is
tool_flags = {
    "CFLAGS": ["-O3", "-flto", "-mtune=sifive-7-series"],
    "LDFLAGS": ["-flto", "-mtune=sifive-7-series"],
}
# Hexen's fixed-point maths overflows signed integers by design
hardening = ["!int"]
# no tests
options = ["!check"]


def pre_build(self):
    self.make_build_args += ["CC=" + self.get_tool("CC")]


def install(self):
    self.install_bin("build-skinkmax/hexen/hexen")
    # Chocolate Hexen's menu entry and icon, as hexen
    self.install_file(
        self.files_path / "hexen.desktop", "usr/share/applications"
    )
    self.install_file(
        "data/hexen.png",
        "usr/share/icons/hicolor/128x128/apps",
    )
