pkgname = "openjazz"
pkgver = "20260301"
pkgrel = 1
archs = ["riscv64"]
build_style = "makefile"
make_build_args = ["-f", "skinkmax/Makefile"]
hostmakedepends = ["pkgconf"]
makedepends = [
    "libmikmod-devel",
    "libskinkmax-devel",
    "libskinkmax-sdl-devel",
    "linux-headers",
]
# the game's data, Jazz Jackrabbit's shareware episode; libmikmod with the
# GUS's driver and the MASI loader, and libskinkmax-sdl's
# SDL_MixAudioFormat
depends = [
    "jazz-shareware",
    "libskinkmax-sdl>=1.1",
    "virtual:libmikmod-gus>=3.3.17_p1-r1!libmikmod",
]
pkgdesc = "OpenJazz, the Jazz Jackrabbit engine, on Skink Max's framebuffer"
license = "GPL-2.0-or-later"
url = "https://github.com/AlisterT/openjazz"
source = f"{url}/releases/download/{pkgver}/openjazz-{pkgver}.tar.gz"
sha256 = "d7630650f67a1b2d9eb9823005f1efc8876b54f3757e68d88384d917155d8a2a"
# libskinkmax-sdl in place of SDL 2, with the game's own surfaces and
# screen (files/skinkmax/, on libskinkmax): the game's 8-bit 320x200
# frames on the framebuffer, its palette the hardware's, set with the
# frame it was set for; the keyboard from the virtual terminal, the
# joysticks from their event devices; the sound effects through ALSA, and
# the music, Epic's MASI modules, on the Gravis Ultrasound, libmikmod's
# GUS driver playing them, the card mixing them, in place of the bundled
# psmplug (patches/01-skinkmax.patch); mixed in software with the effects
# when another program has the card. The player's palette made opaque,
# as the screen's, so that the player's sprite isn't searched colour by
# colour each frame (02). Saving from the game's menu, upstream's
# f2aed10 of 20 May 2026, after this release (03): the level, planet and
# difficulty, in the DOS game's save format; with <ctime>, which it uses
# and musl doesn't bring in by its other headers (04). The data in
# /usr/share/games/openjazz, jazz-shareware's or a player's own in
# ~/.local/share/openjazz; each player's settings and saves in
# ~/.config/openjazz
tool_flags = {
    "CFLAGS": ["-O3", "-flto"],
    "CXXFLAGS": ["-O3", "-flto"],
    "LDFLAGS": ["-flto"],
}
# The game's code reads and writes the DOS game's 16-bit formats with
# sums that overflow signed ints, wrapping as on a PC (the save files'
# key generator, as the game saves), which the int hardening turns into a
# trap (SIGILL)
hardening = ["!int"]
# no tests
options = ["!check"]


def post_extract(self):
    self.cp(self.files_path / "skinkmax", "skinkmax", recursive=True)


def install(self):
    self.install_bin("build-skinkmax/openjazz")
    self.install_man("res/unix/OpenJazz.6", name="openjazz")
    # upstream's menu entry and icons
    self.install_file("res/unix/OpenJazz.desktop", "usr/share/applications")
    self.install_file(
        "res/unix/OpenJazz.png", "usr/share/icons/hicolor/48x48/apps"
    )
    self.install_file(
        "res/unix/OpenJazz.svg", "usr/share/icons/hicolor/scalable/apps"
    )
