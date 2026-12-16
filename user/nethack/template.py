pkgname = "nethack"
pkgver = "5.0.0"
pkgrel = 0
_lua = "5.4.8"
build_style = "makefile"
make_build_args = ["WANT_WIN_TTY=1", "MUSL=1", "HACKDIR=/usr/share/nethack"]
hostmakedepends = ["ncurses-devel", "pkgconf"]
makedepends = ["linux-headers", "ncurses-devel"]
pkgdesc = "Roguelike dungeon exploration game"
license = "NGPL AND MIT"
url = "https://www.nethack.org"
source = [
    f"{url}/download/{pkgver}/nethack-{pkgver.replace('.', '')}-src.tgz",
    f"https://www.lua.org/ftp/lua-{_lua}.tar.gz",
]
source_paths = [".", f"lib/lua-{_lua}"]
sha256 = [
    "2959b7886aac76185b90aea0c9f80d14343f604de0ae96b3dd2a760f7ab3bde9",
    "4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae",
]
# The tty interface, upstream's default, with upstream's Lua built in.
# makedefs and dlb run during the build, so they're built for the build
# machine in a copy of the tree first (.host), then kept as they are when
# the game is built. The static parts in /usr/share/nethack; each
# player's scores, saves and bones in ~/.local/share/nethack (01)
# no tests
options = ["!check"]


def configure(self):
    self.do("sh", "setup.sh", "hints/linux.500", wrksrc="sys/unix")


def build(self):
    self.do("sh", "-c", "mkdir .host && cp -a $(ls -A | grep -vx .host) .host")
    henv = {
        "CC": self.get_tool("CC", target="host"),
        "AR": "ar",
        "LFLAGS": self.get_ldflags(target="host", shell=True),
    }
    self.do(
        "make",
        *self.make_build_args,
        f"CCFLAGS={self.get_cflags(target='host', shell=True)}",
        "makedefs",
        "dlb",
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
    targs = [*self.make_build_args, f"CCFLAGS={self.get_cflags(shell=True)}"]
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
    self.do(
        "make",
        f"-j{self.make_jobs}",
        *targs,
        # the util programs linked as nothing: makedefs and dlb stay the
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
    self.install_license(f"lib/lua-{_lua}/doc/readme.html", name="lua")
