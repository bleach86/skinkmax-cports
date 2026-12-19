pkgname = "keen6"
pkgver = "1.1_git20261212"
pkgrel = 6
_commit = "64652f1b3f5005c928c9867630e2008c7a5f34b1"
archs = ["riscv64"]
build_style = "makefile"
# keen4's patches (patches/ is a link): Omnispeak with Keen 6 alone, as
# keen4 builds it with Keen 4
make_build_args = ["-f", "skinkmax/Makefile", "EPISODE=6"]
makedepends = [
    "libgus-devel",
    "libopl3-devel",
    "libskinkmax-devel",
    "linux-headers",
]
pkgdesc = "Commander Keen 6 (Omnispeak), on Skink Max's framebuffer"
license = "GPL-2.0-or-later"
url = "https://github.com/sulix/omnispeak"
source = f"{url}/archive/{_commit}.tar.gz"
sha256 = "9968a72c0cfade11ec7d7c05c521af13a269c95acd0137fe6ad11b8efd90ca4d"
# Keen 6 was never shareware, nor is it in Steam's or GOG's Complete
# Pack: its files, v1.4 or v1.5 EGA, go in ~/.local/share/games/keen6;
# Omnispeak's own for each version in /usr/share/omnispeak/keen6e14 and
# keen6e15, the game's EGAGRAPH.CK6 choosing; each player's settings and
# saves in ~/.local/share/omnispeak, as keen4's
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
    self.install_bin("build-skinkmax/omnispeak", name="keen6")
    # Omnispeak's own files for the episode's two versions (its actions,
    # the tables taken from the original's executable)
    for v in ["keen6e14", "keen6e15"]:
        for f in sorted((self.cwd / "data" / v).iterdir()):
            self.install_file(f, f"usr/share/omnispeak/{v}")
    # a menu entry, with upstream's icon, as keen6
    self.install_file(
        self.files_path / "keen6.desktop", "usr/share/applications"
    )
    self.install_file(
        "unixicon.png",
        "usr/share/icons/hicolor/64x64/apps",
        name="keen6.png",
    )
