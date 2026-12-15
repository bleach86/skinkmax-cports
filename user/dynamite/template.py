pkgname = "dynamite"
pkgver = "0.1.2"
pkgrel = 0
_commit = "9b3835fd9183e0de424799908469a70cc07aeb0e"
build_style = "gnu_configure"
# bootstrap makes configure.ac from configure.ac.in, with VERSION's number
configure_gen = ["./bootstrap"]
# src/Makefile.am finds the library header by -I../lib, so build in tree
make_dir = "."
hostmakedepends = [
    "automake",
    "libtool",
    "pkgconf",
]
pkgdesc = "PKWARE DCL decompressor, with id's .SHR file extractor"
license = "MIT"
url = "https://github.com/twogood/dynamite"
source = f"{url}/archive/{_commit}.tar.gz"
sha256 = "5b0bf8996078a3f9d0b87f89db0ede4fee6968834436c97a0438897ca90666e7"


def post_install(self):
    self.install_license("LICENSE")


@split("devel")
def _(self):
    return self.default_devel()
