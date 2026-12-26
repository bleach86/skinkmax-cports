pkgname = "dune2"
pkgver = "0.9_git20261129"
pkgrel = 0
_commit = "5b3905d59e80c85ef0e0e6d8123b9934b0da29ac"
archs = ["riscv64"]
build_style = "makefile"
make_build_args = ["-f", "skinkmax/Makefile", f"VERSION={pkgver}"]
hostmakedepends = ["pkgconf"]
makedepends = [
    "adplug-devel",
    "libbinio-devel",
    "libgus-devel",
    "libgusmidi-devel",
    "libopl3-devel",
    "libskinkmax-devel",
    "linux-headers",
]
# AdPlug with its OPL on libopl3's OPL3
depends = [
    "adplug>=2.4-r1",
    "libgusmidi>=1.0-r2",
    "libskinkmax>=1.2-r1",
]
pkgdesc = "OpenDUNE, Dune II: The Building of a Dynasty on Skink Max"
license = "GPL-2.0-only"
url = "https://github.com/OpenDUNE/OpenDUNE"
source = f"{url}/archive/{_commit}.tar.gz"
sha256 = "4c4f130151359efe7fb4265e6fd9fd36b18e66a2d8dfce6b7cd4911afa9f4655"
# A Skink Max backend (files/, on libskinkmax) in place of SDL: the
# 320x200 screen in the framebuffer's 8-bit mode, its 256 colours the
# hardware palette; the keyboard from the virtual terminal, the mouse
# from its event device; the speech and digitized effects on the Gravis
# Ultrasound (/dev/gus, libgus); the music, and the effects that have no
# speech or samples, the AdLib's (the .ADL files) on the OPL3, played by
# AdPlug's Westwood ADL player (files/src/adlib.c, adlplay.cpp;
# patches/02-adlib.patch), or with opendune.ini's adlib = 0, or no OPL3,
# the General MIDI ones (the .C55 files) on the GUS (libgusmidi). It
# needs the player's own Dune II 1.07 files, in ~/.local/share/opendune;
# its setup (opendune.ini) and saves are in ~/.config/opendune
tool_flags = {
    "CFLAGS": ["-O3", "-flto", "-mtune=sifive-7-series"],
    "CXXFLAGS": ["-O3", "-flto", "-mtune=sifive-7-series"],
    "LDFLAGS": ["-flto", "-mtune=sifive-7-series"],
}
# no tests
options = ["!check"]


def post_extract(self):
    self.cp(self.files_path / "skinkmax", "skinkmax", recursive=True)
    self.cp(self.files_path / "src/video_skinkmax.c", "src/video/")
    for f in [
        "gus_skinkmax.c",
        "adlib.c",
        "adlib.h",
        "adlplay.cpp",
        "adlplay.h",
    ]:
        self.cp(self.files_path / "src" / f, "src/audio/")


def install(self):
    self.install_bin("build-skinkmax/dune2")
    # a menu entry, with upstream's icon
    self.install_file(
        self.files_path / "dune2.desktop", "usr/share/applications"
    )
    self.install_file(
        "os/png_icon/dune2_32x32.png",
        "usr/share/icons/hicolor/32x32/apps",
        name="dune2.png",
    )
