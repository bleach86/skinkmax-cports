pkgname = "unsf"
pkgver = "1.0"
pkgrel = 0
pkgdesc = "SoundFont to GUS patch converter"
license = "CC0-1.0"
url = "https://github.com/psi29a/unsf"
source = f"{url}/archive/refs/tags/unsf-{pkgver}.tar.gz"
sha256 = "7476cce9ef7326e006121429b7bde7fb896139b4b815792eb232d2442e2ebdeb"
# Greg Lee's, from Allegro's pat2dat.c; what turns TimGM6mb into GUS
# patches for gusmidi (timgm6mb-patches). Its Makefile is cc's alone
# no tests
options = ["!check"]


def build(self):
    self.do(
        self.get_tool("CC"),
        *self.get_cflags(),
        *self.get_ldflags(),
        "-o",
        "unsf",
        "unsf.c",
        "-lm",
    )


def install(self):
    self.install_bin("unsf")
    self.install_man("unsf.1")
    self.install_license("LICENSE")
