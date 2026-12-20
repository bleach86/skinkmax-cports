pkgname = "fbdoom"
pkgver = "0_git20261021"
pkgrel = 7
_commit = "e52885ff8a4cba99586c33b09339a9a56a69c041"
# Chocolate Doom at its 2.1.0 release's commit, for the files fbDOOM lacks
_choco = "d61a8018fd43137342a587b6e05a487e8c3a566b"
archs = ["riscv64"]
build_style = "makefile"
make_dir = "fbdoom"
# fbDOOM's Makefile adds its own CFLAGS to the environment's, and sets CC
# itself (gcc), so CC alone goes on the command line (pre_build)
make_use_env = True
makedepends = ["libopl3-devel", "libskinkmax-devel", "linux-headers"]
# the shareware episode, so it plays as installed
depends = ["doom-wad-shareware", "libskinkmax>=1.1"]
pkgdesc = "Doom on Skink Max's framebuffer, its music on the OPL3"
license = "GPL-2.0-or-later"
url = "https://github.com/maximevince/fbDOOM"
source = [
    f"{url}/archive/{_commit}.tar.gz",
    f"https://github.com/chocolate-doom/chocolate-doom/archive/{_choco}.tar.gz",
]
source_paths = [".", "chocolate-doom"]
sha256 = [
    "216901bd4afeb0d37fd0100e986c909d8b4300d9c4eb9feeabe569b1e8b0551e",
    "c9c8b3873822c77063a3de39124289413d3fe6f8b0006c1f9d765898c1721b17",
]
# Doom's fixed-point maths overflows signed integers by design
hardening = ["!int"]
# no tests
options = ["!check"]


def post_extract(self):
    # Chocolate Doom 2.1.0's OPL library, midifile.c and mus2mid.c, as
    # released, which patches/ then fit: the music on the OPL3, the sound
    # effects through ALSA, the picture and keyboard on the framebuffer
    # and a virtual terminal, no SDL; the IWAD looked for in ., DOOMWADDIR,
    # DOOMWADPATH, ~/.local/share/games/doom, then /usr/share/games/doom
    # (doom-wad-shareware's)
    for f in [
        "opl/opl.c",
        "opl/opl.h",
        "opl/opl_internal.h",
        "opl/opl_queue.c",
        "opl/opl_queue.h",
        "opl/opl_timer.c",
        "opl/opl_timer.h",
        "src/midifile.c",
        "src/midifile.h",
        "src/mus2mid.c",
        "src/mus2mid.h",
    ]:
        self.cp(f"chocolate-doom/{f}", "fbdoom")
    # and the Skink Max files fbDOOM lacks
    self.cp(self.files_path / "fbdoom", ".", recursive=True)


def pre_build(self):
    self.make_build_args += ["CC=" + self.get_tool("CC")]


def install(self):
    self.install_bin("fbdoom/fbdoom")
    # Chocolate Doom's menu entry and icon, as fbdoom
    self.install_file(
        self.files_path / "fbdoom.desktop", "usr/share/applications"
    )
    self.install_file(
        "chocolate-doom/data/doom.png",
        "usr/share/icons/hicolor/64x64/apps",
        name="fbdoom.png",
    )
