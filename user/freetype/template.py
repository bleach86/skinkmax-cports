pkgname = "freetype"
pkgver = "2.15.0_p1"
pkgrel = 0
build_style = "meson"
# Skink Max: Chimera's, without HarfBuzz (-Dharfbuzz=disabled). FreeType
# uses it only so that its auto-hinter can reach a font's OpenType
# alternates (small caps, ligatures); it brought cairo, ICU, graphite2,
# fontconfig and pixman to ScummVM and anything else on freetype, which
# don't shape text. Programs that do link HarfBuzz themselves. In user,
# 2.15.0_p1 (apk's versions can't carry a name) above Chimera's 2.15.0,
# so that a plain upgrade puts it in Chimera's place
configure_args = [
    "-Dbrotli=enabled",
    "-Dbzip2=enabled",
    "-Dharfbuzz=disabled",
    "-Dmmap=enabled",
    "-Dpng=enabled",
    "-Dtests=enabled",
    "-Dzlib=enabled",
]
hostmakedepends = ["meson", "pkgconf"]
makedepends = [
    "brotli-devel",
    "bzip2-devel",
    "libpng-devel",
    "zlib-ng-compat-devel",
]
pkgdesc = "Font rendering engine"
license = "FTL OR GPL-2.0-or-later"
url = "https://freetype.org"
source = f"$(SOURCEFORGE_SITE)/freetype/freetype-{pkgver[:-3]}.tar.xz"
sha256 = "93cd47eb719c325107f2d3cf087d06299e944c3b48a40b55537302304dea1dd5"
hardening = ["!vis", "!cfi"]
# data files missing
options = ["!check"]


def post_install(self):
    self.install_license("LICENSE.TXT")
    self.install_license("docs/FTL.TXT")


@split("devel")
def _(self):
    return self.default_devel()
