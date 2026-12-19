pkgname = "keen5"
pkgver = "1.1_git20261212"
pkgrel = 6
_commit = "64652f1b3f5005c928c9867630e2008c7a5f34b1"
archs = ["riscv64"]
build_style = "makefile"
# keen4's patches (patches/ is a link): Omnispeak with Keen 5 alone, as
# keen4 builds it with Keen 4
make_build_args = ["-f", "skinkmax/Makefile", "EPISODE=5"]
makedepends = [
    "libgus-devel",
    "libopl3-devel",
    "libskinkmax-devel",
    "linux-headers",
]
pkgdesc = "Commander Keen 5 (Omnispeak), on Skink Max's framebuffer"
license = "GPL-2.0-or-later"
url = "https://github.com/sulix/omnispeak"
source = f"{url}/archive/{_commit}.tar.gz"
sha256 = "9968a72c0cfade11ec7d7c05c521af13a269c95acd0137fe6ad11b8efd90ca4d"
# Keen 5 was never shareware: its files, v1.4 EGA (Steam's and GOG's
# Complete Pack), go in ~/.local/share/games/keen5; Omnispeak's own are
# in /usr/share/omnispeak/keen5, each player's settings and saves in
# ~/.local/share/omnispeak, as keen4's
tool_flags = {
    "CFLAGS": ["-O3", "-flto", "-mtune=sifive-7-series"],
    "LDFLAGS": ["-flto", "-mtune=sifive-7-series"],
}
# id's fixed-point maths overflows signed integers by design
hardening = ["!int"]
# no tests
options = ["!check"]


def post_extract(self):
    # keen4's, through the link
    self.cp(
        (self.files_path / "skinkmax").resolve(), "skinkmax", recursive=True
    )
    self.cp(self.files_path / "src/id_in_skinkmax.c", "src/id_in_skinkmax.c")
    self.cp(self.files_path / "src/id_sd_skinkmax.c", "src/id_sd_skinkmax.c")
    self.cp(self.files_path / "src/id_vl_skinkmax.c", "src/id_vl_skinkmax.c")


def install(self):
    self.install_bin("build-skinkmax/omnispeak", name="keen5")
    # Omnispeak's own files for the episode (its actions, the tables
    # taken from the original's executable)
    for f in sorted((self.cwd / "data/keen5").iterdir()):
        self.install_file(f, "usr/share/omnispeak/keen5")
    # a menu entry, with upstream's icon, as keen5
    self.install_file(
        self.files_path / "keen5.desktop", "usr/share/applications"
    )
    self.install_file(
        "unixicon.png",
        "usr/share/icons/hicolor/64x64/apps",
        name="keen5.png",
    )
