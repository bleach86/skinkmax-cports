pkgname = "raptor-cots"
pkgver = "0.8.2"
pkgrel = 10
archs = ["riscv64"]
build_style = "makefile"
make_build_args = ["-f", "skinkmax/Makefile"]
makedepends = [
    "libgus-devel",
    "libgusmidi-devel",
    "libopl3-devel",
    "libskinkmax-devel",
    "libskinkmax-txt-devel",
    "linux-headers",
]
# the shareware episode, so it plays as installed
depends = [
    "libgusmidi>=1.0-r2",
    "libskinkmax-txt>=1.1",
    "libskinkmax>=1.2",
    "raptor-shareware",
]
pkgdesc = "Raptor: Call of the Shadows, on Skink Max's framebuffer"
license = "GPL-2.0-only"
url = "https://github.com/skynettx/raptor"
source = f"{url}/archive/refs/tags/v{pkgver}.tar.gz"
sha256 = "b60c9036cda1097941ab3a16d48b93650a3b79a986f2c72425079574404b9abc"
# A Skink Max backend (files/, on libskinkmax) in place of SDL: the
# 320x200 screen in the framebuffer's 8-bit mode, its 256 colours the
# hardware palette, at the core's 70 Hz; the keyboard from the virtual
# terminal, the mouse and pads from their event devices; the digitized
# effects on the Gravis Ultrasound (/dev/gus, libgus), each a voice of the
# card's, in place of mixing; the music on the GUS too (libgusmidi), or
# on the OPL3 (libopl3) in place of the OPL emulator, as SETUP.INI's
# music card says, -gus or -opl3 over it, and the AdLib's effects on the
# OPL3, timed by libskinkmax's timer. A new player's SETUP.INI is
# upstream's default with the music and the effects on the GUS. It finds
# the data in ~/.local/share/Raptor first, then in /usr/share/games/raptor,
# and keeps each player's setup and saves in ~/.local/share/Raptor.
# Upstream's built-in setup (its start screen, SETUP.INI's setup_menu)
# on libskinkmax-txt, textscreen's screen, keys and mouse, its pads as
# game controllers. No exit screen's window: the exit screen is written
# to the console
tool_flags = {
    "CFLAGS": ["-O3", "-flto", "-mtune=sifive-7-series"],
    "CXXFLAGS": ["-O3", "-flto", "-mtune=sifive-7-series"],
    "LDFLAGS": ["-flto", "-mtune=sifive-7-series"],
}
# no tests
options = ["!check"]


def post_extract(self):
    self.cp(self.files_path / "skinkmax", "skinkmax", recursive=True)
    for f in ["i_video_skinkmax.cpp", "mpugus.cpp", "txt_skinkmax.c"]:
        self.cp(self.files_path / "src" / f, "src/" + f)


def install(self):
    self.install_bin("build-skinkmax/raptor")
    # a menu entry, with upstream's icon
    self.install_file(
        self.files_path / "raptor.desktop", "usr/share/applications"
    )
    self.install_file("rsrc/raptor.png", "usr/share/icons/hicolor/256x256/apps")
