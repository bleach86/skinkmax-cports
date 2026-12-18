pkgname = "cavestory-data"
pkgver = "2.6.5_git20261023"
# r2: the r1 it replaces was cavestory's subpackage, which needed
# cavestory 2.6.5_git20261023-r1 exactly
pkgrel = 2
_commit = "decfe2406e5b640153d0b77d34fc2d5c486ea433"
archs = ["riscv64"]
build_style = "makefile"
make_build_args = ["-f", "skinkmax/Makefile", "build-skinkmax/nxextract"]
hostmakedepends = ["pkgconf"]
makedepends = ["libskinkmax-sdl-devel", "linux-headers"]
# the trigger's
depends = ["cavestory", "coreutils", "curl", "libarchive-progs"]
# A package of its own, so that cavestory's updates don't fetch it again;
# from cavestory's source, for its nxextract, which takes the music and
# sounds out of Doukutsu.exe.
# Cave Story 1.0, with Aeon Genesis's English translation, was released
# as freeware, not clearly to redistribute, so the package holds none of
# it: its trigger, run as the package's own README lands in the directory
# it watches, downloads cavestoryen.zip from cavestory.one, where
# cavestory.org has moved (NXEngine-evo's builds use the same file),
# checks its SHA-256, takes the music and sounds out of Doukutsu.exe with
# nxextract, and adds the data to cavestory's; unless it's there already.
# A failed download fails the install; "apk fix cavestory-data" tries
# again. Removing the package can't remove the files the trigger made
triggers = ["/usr/share/cavestory-data"]
pkgdesc = "Cave Story's data, downloaded from its freeware release"
license = "custom:none"
url = "https://github.com/nxengine/nxengine-evo"
source = f"{url}/archive/{_commit}.tar.gz"
sha256 = "c98453aed87ebe9f92098a2970728e11b65fbaca698857725c708664399d48c1"
# no tests
options = ["!check"]


def post_extract(self):
    # cavestory's, through the link
    self.cp(
        (self.files_path / "skinkmax").resolve(), "skinkmax", recursive=True
    )


def install(self):
    self.install_file(
        "build-skinkmax/nxextract", "usr/lib/cavestory-data", mode=0o755
    )
    self.install_file(self.files_path / "README", "usr/share/cavestory-data")
