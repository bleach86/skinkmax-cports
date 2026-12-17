pkgname = "curseofwar"
pkgver = "1.3.0"
pkgrel = 0
build_style = "makefile"
make_build_args = ["CC=cc"]
make_install_args = ["CC=cc"]
makedepends = ["ncurses-devel"]
pkgdesc = "Fast-paced real-time strategy game for the terminal"
license = "GPL-3.0-or-later"
url = "https://github.com/a-nikolaev/curseofwar"
source = f"{url}/archive/refs/tags/v{pkgver}.tar.gz"
sha256 = "2a90204d95a9f29a0e5923f43e65188209dc8be9d9eb93576404e3f79b8a652b"
# The ncurses version, upstream's default; the SDL one is left out.
# Upstream waits for the next 10 ms timer tick after each redraw, so
# ticks that come during a slow redraw are lost and the game slows;
# they're counted and caught up, with one redraw, for up to 200 ms
# (01). The date drawn 3 columns to the left, so that it fits in 80
# (02). The default map made smaller in a terminal too small for it,
# as the 80x30 console is: 19 wide there, not 21 (03)
# no tests
options = ["!check"]


def post_install(self):
    # a menu entry, in a terminal, with upstream's icon
    self.install_file(
        self.files_path / "curseofwar.desktop", "usr/share/applications"
    )
    self.install_file(
        "pixmaps/curseofwar-32x32.xpm",
        "usr/share/icons/hicolor/32x32/apps",
        name="curseofwar.xpm",
    )
