pkgname = "solitaire-games"
pkgver = "0_git20261220"
pkgrel = 3
_commit = "e34e84ba83652f0d436241113e5c29cdb39b1283"
archs = ["riscv64"]
build_style = "makefile"
make_build_args = ["-f", "skinkmax/Makefile"]
hostmakedepends = ["imagemagick", "pkgconf", "unzip", "zip"]
makedepends = [
    "libskinkmax-devel",
    "libskinkmax-sdl-devel",
    "linux-headers",
]
# the flips that wait for the screen, the double-clicks' counts
depends = ["libskinkmax>=1.1-r2", "libskinkmax-sdl>=1.0-r2"]
pkgdesc = "Klondike, FreeCell, Spider and Pyramid, on Skink Max's framebuffer"
license = "MIT AND GPL-2.0-or-later"
url = "https://github.com/jasonbrianhall/solitaire"
source = f"{url}/archive/{_commit}.tar.gz"
sha256 = "350976958e8b06d2dbba5fd15e3c16f0e2da4a9eb3b506cf5bb699ced84df31b"
# Upstream's SDL 3 front end, which draws in software, on libskinkmax-sdl,
# with its screen and sound on libskinkmax (files/skinkmax/): the
# framebuffer's 640x480 mode, the keyboard from the virtual terminal, the
# mouse from its event device. The card pictures are scaled as the package
# is built, since it takes the board a minute, and only what changed is
# drawn again. Each player's settings in ~/.local/share/solitaire-sdl, as
# upstream has them. The programs are solitaire-klondike and so on:
# ace-of-penguins has a freecell and a spider. The menu's icons are the
# deck's aces
_games = {
    "klondike": "spades",
    "freecell": "hearts",
    "spider": "clubs",
    "pyramid": "diamonds",
}
_icon_sizes = [16, 32, 48, 128]
tool_flags = {
    "CXXFLAGS": ["-O3", "-flto", "-mtune=sifive-7-series"],
    "LDFLAGS": ["-flto", "-mtune=sifive-7-series"],
}
# no tests
options = ["!check"]


def post_extract(self):
    self.cp(self.files_path / "skinkmax", "skinkmax", recursive=True)


def init_build(self):
    with self.use_profile("host"):
        self.make_build_args += [f"HOSTCXX={self.get_tool('CXX')}"]


def post_build(self):
    for game, suit in _games.items():
        for size in _icon_sizes:
            self.do(
                "magick",
                f"build-skinkmax/cards/ace_of_{suit}.png",
                "-background",
                "none",
                "-resize",
                f"{size}x{size}",
                "-gravity",
                "center",
                "-extent",
                f"{size}x{size}",
                "-strip",
                f"build-skinkmax/{game}-{size}.png",
            )


def install(self):
    for game in _games:
        self.install_bin(f"build-skinkmax/{game}", name=f"solitaire-{game}")
        self.install_file(
            self.files_path / f"solitaire-{game}.desktop",
            "usr/share/applications",
        )
        for size in _icon_sizes:
            self.install_file(
                f"build-skinkmax/{game}-{size}.png",
                f"usr/share/icons/hicolor/{size}x{size}/apps",
                name=f"solitaire-{game}.png",
            )
    self.install_file(
        "build-skinkmax/data/*",
        "usr/share/games/solitaire-games",
        glob=True,
    )
    self.install_license("LICENSE.md")
