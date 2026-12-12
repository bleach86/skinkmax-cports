pkgname = "doas-sudo-shim"
pkgver = "0.2.0"
pkgrel = 0
build_style = "makefile"
# the man page, from its AsciiDoc
make_build_target = "man"
make_install_args = ["prefix=/usr"]
hostmakedepends = ["asciidoctor"]
depends = ["opendoas"]
pkgdesc = "Shim for the sudo command that runs doas"
license = "ISC"
url = "https://github.com/jirutka/doas-sudo-shim"
source = f"{url}/archive/v{pkgver}.tar.gz"
sha256 = "ee65fc0ddce47300dafaed1206806e6d84b26434472c5a155e7e2ea727bb1902"
# no test suite
options = ["!check"]


def post_install(self):
    self.install_license("LICENSE")
