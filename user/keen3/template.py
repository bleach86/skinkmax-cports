pkgname = "keen3"
pkgver = "0.9.4_git20260328"
pkgrel = 3
_commit = "5a7665e80b19d7f0dedbc3806bfc20f0925ae38f"
archs = ["riscv64"]
build_style = "makefile"
make_dir = "build/skinkmax"
# keen1's patches (patches/ is a link): Chocolate Keen with Keen 3 alone,
# as keen1 builds it with Keen 1
make_build_args = ["EPISODE=3"]
hostmakedepends = ["pkgconf"]
# SDL's headers alone, for its types: no SDL library is linked
makedepends = [
    "libgus-devel",
    "libskinkmax-devel",
    "linux-headers",
    "sdl2-compat-devel",
]
pkgdesc = "Commander Keen 3 (Chocolate Keen), on Skink Max's framebuffer"
license = "GPL-2.0-or-later"
url = "https://github.com/jamesfmackenzie/chocolatekeen"
source = f"{url}/archive/{_commit}.tar.gz"
sha256 = "fce11949c3c1867ec30af1c9c9ba21cef8de5d92acb7a6ee674d4264d49c5035"
# Keen 3 was never shareware: its files, v1.31 (Steam's and GOG's
# Complete Pack), go in ~/.local/share/games/keen3; each player's settings
# and saves are in ~/.local/share/chocolate-keen, as keen1's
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
    self.install_bin("build/skinkmax/chocolate-keen3", name="keen3")
    # a menu entry, with upstream's icon, as keen3
    self.install_file(
        self.files_path / "keen3.desktop", "usr/share/applications"
    )
    self.install_file(
        "rsrc/chocolate_bar_256_256.png",
        "usr/share/icons/hicolor/256x256/apps",
        name="keen3.png",
    )
