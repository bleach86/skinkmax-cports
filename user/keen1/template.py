pkgname = "keen1"
pkgver = "0.9.4_git20260328"
pkgrel = 3
_commit = "5a7665e80b19d7f0dedbc3806bfc20f0925ae38f"
archs = ["riscv64"]
build_style = "makefile"
make_dir = "build/skinkmax"
make_build_args = ["EPISODE=1"]
hostmakedepends = ["pkgconf"]
# SDL's headers alone, for its types: no SDL library is linked
makedepends = [
    "libgus-devel",
    "libskinkmax-devel",
    "linux-headers",
    "sdl2-compat-devel",
]
# the shareware episode, which is the whole of Keen 1, so it plays as
# installed
depends = ["keen1-shareware"]
pkgdesc = "Commander Keen 1 (Chocolate Keen), on Skink Max's framebuffer"
license = "GPL-2.0-or-later"
url = "https://github.com/jamesfmackenzie/chocolatekeen"
source = f"{url}/archive/{_commit}.tar.gz"
sha256 = "fce11949c3c1867ec30af1c9c9ba21cef8de5d92acb7a6ee674d4264d49c5035"
# Skink Max's platform for Chocolate Keen (files/, on libskinkmax) in
# place of SDL: the emulated EGA's memory shown in the framebuffer's
# 8-bit mode, its 16 colours the hardware palette's first, 320x200 at the
# core's 70 Hz (the VGA's rate, the game's timing's), text mode 640x400;
# the keyboard from the virtual terminal, the pads and the mouse from
# their event devices, as SDL's events for upstream's input mapping; the
# sounds' beeps on the PC speaker, a voice of the Gravis Ultrasound
# (/dev/gus, libgus), at ticks of the PC's timer from a
# thread. No launcher (upstream's needs SDL's renderer). Keen 1 only:
# its files in ~/.local/share/games/keen1 first, then in
# /usr/share/games/keen1; each player's settings and saves in
# ~/.local/share/chocolate-keen
tool_flags = {
    "CFLAGS": ["-O3", "-flto", "-mtune=sifive-7-series"],
    "LDFLAGS": ["-flto", "-mtune=sifive-7-series"],
}
# no tests
options = ["!check"]


def post_extract(self):
    self.cp(
        self.files_path / "build/skinkmax", "build/skinkmax", recursive=True
    )
    self.cp(
        self.files_path / "src/platform/skinkmax",
        "src/platform/skinkmax",
        recursive=True,
    )
    self.cp(
        self.files_path / "src/render/gfx_skinkmax.c",
        "src/render/gfx_skinkmax.c",
    )


def install(self):
    self.install_bin("build/skinkmax/chocolate-keen1", name="keen1")
    # a menu entry, with upstream's icon, as keen1
    self.install_file(
        self.files_path / "keen1.desktop", "usr/share/applications"
    )
    self.install_file(
        "rsrc/chocolate_bar_256_256.png",
        "usr/share/icons/hicolor/256x256/apps",
        name="keen1.png",
    )
