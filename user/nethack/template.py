pkgname = "nethack"
pkgver = "5.0.1"
pkgrel = 0
build_style = "makefile"
make_build_args = ["WANT_WIN_TTY=1", "MUSL=1", "HACKDIR=/usr/share/nethack"]
hostmakedepends = ["ncurses-devel", "pkgconf"]
makedepends = ["linux-headers", "ncurses-devel"]
pkgdesc = "Roguelike dungeon exploration game"
license = "NGPL AND MIT"
url = "https://www.nethack.org"
source = f"{url}/download/{pkgver}/nethack-{pkgver.replace('.', '')}-src.tgz"
sha256 = "4cf201bd1871ae3124d15ebe7d4189af03a0909a13a524f42e383e6fb610745e"
# The tty interface, upstream's default, with upstream's Lua built in.
# makedefs, dlb and tilemap run during the build, so they're built for the
# build machine in a copy of the tree first (.host), then kept as they are
# when the game is built. The static parts in /usr/share/nethack; each
# player's scores, saves and bones in ~/.local/share/nethack (01)
# no tests
options = ["!check"]


def configure(self):
    self.do("sh", "setup.sh", "hints/linux.501", wrksrc="sys/unix")


def build(self):
    # CCFLAGS here replaces the hints' own, Lua's headers among them
    lua = "-I../nhlua/lua/src"
    self.do("sh", "-c", "mkdir .host && cp -a $(ls -A | grep -vx .host) .host")
    henv = {
        "CC": self.get_tool("CC", target="host"),
        "AR": "ar",
        "LFLAGS": self.get_ldflags(target="host", shell=True),
    }
    self.do(
        "make",
        *self.make_build_args,
        f"CCFLAGS={self.get_cflags(target='host', shell=True)} {lua}",
        "makedefs",
        "dlb",
        "tilemap",
        wrksrc=".host/util",
        env=henv,
    )
    # the hints set CCFLAGS (-g) and replace CFLAGS with it; LFLAGS from
    # the environment is added to
    tenv = {
        "CC": self.get_tool("CC"),
        "AR": self.get_tool("AR"),
        "LFLAGS": self.get_ldflags(shell=True),
    }
    targs = [
        *self.make_build_args,
        f"CCFLAGS={self.get_cflags(shell=True)} {lua}",
    ]
    # monst.o and objects.o first: making them removes makedefs
    self.do(
        "make",
        *targs,
        "monst.o",
        "objects.o",
        wrksrc="src",
        env=tenv,
    )
    self.cp(".host/util/makedefs", "util/makedefs")
    self.cp(".host/util/dlb", "util/dlb")
    self.cp(".host/util/tilemap", "util/tilemap")
    self.do(
        "make",
        f"-j{self.make_jobs}",
        *targs,
        # the util programs linked as nothing: the three above stay the
        # build machine's; recover isn't needed (SELF_RECOVER)
        "CLINK=true",
        "all",
        env=tenv,
    )


def install(self):
    self.install_bin("src/nethack")
    for f in ["nhdat", "license", "symbols"]:
        self.install_file(f"dat/{f}", "usr/share/nethack")
    self.install_file("sys/unix/sysconf", "usr/share/nethack")
    # without gdb, as the hints' install has it
    sc = self.destdir / "usr/share/nethack/sysconf"
    sc.write_text(
        sc.read_text()
        .replace("\nGDBPATH=/usr/bin/gdb", "\n#GDBPATH=/usr/bin/gdb")
        .replace("PANICTRACE_GDB=1", "PANICTRACE_GDB=0")
    )
    self.install_man("doc/nethack.6")
    # a menu entry, in a terminal, with upstream's icon (its Windows one)
    self.install_file(
        self.files_path / "nethack.desktop", "usr/share/applications"
    )
    for size in [48, 256]:
        self.install_file(
            "sys/windows/vs/Images/"
            f"Square44x44Logo.altform-unplated_targetsize-{size}.png",
            f"usr/share/icons/hicolor/{size}x{size}/apps",
            name="nethack.png",
        )
    self.install_license("dat/license")
    self.install_license("nhlua/lua/doc/readme.html", name="lua")
