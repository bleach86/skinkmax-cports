pkgname = "opentyrian"
pkgver = "2.1.20260913"
pkgrel = 6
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
# the game's data, Tyrian 2.1, freeware
depends = ["tyrian-data"]
pkgdesc = "OpenTyrian, the Tyrian 2.1 shoot 'em up, on Skink Max's framebuffer"
license = "GPL-2.0-or-later"
url = "https://github.com/opentyrian/opentyrian"
source = f"{url}/archive/refs/tags/v{pkgver}.tar.gz"
sha256 = "dbcd96383d4fa571137242c36bd7eca054cf5a08a9bf2eec15ef230d6e60680d"
# libskinkmax-sdl in place of SDL 2, with the game's own surfaces and
# picture (files/skinkmax/, on libskinkmax): the game's 8-bit 320x200
# frames on the framebuffer, the keyboard from the virtual terminal, the
# mouse and joysticks from their event devices, the sound effects through
# ALSA, and the music on the OPL3, the Loudness player
# (patches/01-skinkmax.patch) writing the chip's registers as on DOS, its
# volume and silence set on the chip. No network game, which needs
# SDL_net. SDL's window gets the focus as it's shown, and the game, as it
# plays, waits for it: the focus is sent at the start. TYRIAN_FPS=n gives
# the frame rate every n seconds, TYRIAN_BENCH=from,to the frames between
# those seconds, then quits: with --no-xmas and left alone, the title
# screen plays demo.1 from 43 s on, and 45,145 gives 34.78 fps against the
# game's 34.8 (its 69.57 Hz timer, a frame every 2 ticks); 32.6 at -O2.
# The data in /usr/share/games/tyrian, tyrian-data's; each player's
# settings and saves in ~/.config/opentyrian
tool_flags = {"CFLAGS": ["-O3", "-flto"], "LDFLAGS": ["-flto"]}
# no tests
options = ["!check"]


def post_extract(self):
    self.cp(self.files_path / "skinkmax", "skinkmax", recursive=True)


def install(self):
    self.install_bin("build-skinkmax/opentyrian")
    self.install_man("linux/man/opentyrian.6")
    # the Makefile's menu entry and icons
    self.install_file("linux/opentyrian.desktop", "usr/share/applications")
    for s in [22, 24, 32, 48, 128]:
        self.install_file(
            f"linux/icons/tyrian-{s}.png",
            f"usr/share/icons/hicolor/{s}x{s}/apps",
            name="opentyrian.png",
        )
