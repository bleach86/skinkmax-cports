pkgname = "duke2"
pkgver = "0_git20261225"
pkgrel = 0
_commit = "18a4d11eabe87724b0c612edec7675bdd5c11267"
archs = ["riscv64"]
build_wrksrc = "src"
build_style = "makefile"
makedepends = [
    "libgus-devel",
    "libopl3-devel",
    "libskinkmax-devel",
    "linux-headers",
]
# the shareware episode, so it plays as installed
depends = ["duke2-shareware"]
pkgdesc = "Duke Nukem II (Duke2Reconstructed), on Skink Max's framebuffer"
license = "GPL-2.0-or-later AND MIT"
url = "https://github.com/bleach86/Duke2Reconstructed"
source = f"{url}/archive/{_commit}.tar.gz"
sha256 = "9db08cbf2a5a91fb2fea730b39ef6f8fd595d4ada4830eb78c635aad24f997a8"
# Duke2Reconstructed, the game's original source rebuilt from its
# executable, with the Skink Max port in the branch skinkmax: the game's
# code as it was, compiled with Borland C's sizes and char signedness,
# and in skinkmax/ in place of DOS and the PC's hardware, on libskinkmax:
# the VGA's planes and registers, drawn into the framebuffer's 8-bit
# 320x200 at the core's 70 Hz with the hardware palette; the keyboard from
# the virtual terminal, the joystick from the first pad; the PC timer's
# interrupt at the rate the game sets (libskinkmax's timer); the AdLib
# music and sounds on the OPL3 (libopl3); the Sound Blaster's digitized
# sounds, as its DSP decoded them, on a voice of libskinkmax's mixer; the
# PC speaker on a voice of the Gravis Ultrasound (/dev/gus, libgus's
# gusspeaker.h). The registered game and the shareware one are built
# apart, as the original was; duke2 runs the registered one when the
# player has installed its files (game-install duke2, from the floppies),
# and the shareware episode otherwise. The game's files are found in
# ~/.local/share/games/duke2 first, then in /usr/share/games/duke2; each
# player's settings, high scores and saves are kept in
# ~/.local/share/duke2
tool_flags = {
    "CFLAGS": ["-O3", "-flto", "-mtune=sifive-7-series"],
    "LDFLAGS": ["-flto", "-mtune=sifive-7-series"],
}
# built with -fwrapv: the game's arithmetic wraps, as Borland C's did
hardening = ["!int"]
# no tests
options = ["!check"]


def install(self):
    self.install_file("duke2", "usr/lib/duke2", mode=0o755)
    self.install_file("duke2-shareware", "usr/lib/duke2", mode=0o755)
    self.install_bin(self.files_path / "duke2")
    # a menu entry; upstream has no icon
    self.install_file(
        self.files_path / "duke2.desktop", "usr/share/applications"
    )
    self.install_license("../LICENSE_Cosmore")
