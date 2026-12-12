pkgname = "alsa-tools"
pkgver = "1.2.15"
pkgrel = 0
# sbiload alone, which loads FM instruments into an OPL3's synth port, and
# its instrument files; the other tools are for other cards' hardware, or
# need GTK or FLTK
build_wrksrc = "seq/sbiload"
build_style = "gnu_configure"
make_dir = "."
hostmakedepends = ["alsa-lib-devel", "automake", "pkgconf"]
makedepends = ["alsa-lib-devel"]
pkgdesc = "ALSA's sbiload, the OPL3 FM instrument loader"
license = "GPL-2.0-or-later"
url = "https://www.alsa-project.org"
source = f"{url}/files/pub/tools/alsa-tools-{pkgver}.tar.bz2"
sha256 = "800498d35233672ef67f4bf74cc6e1d37e1fe70c0540e2d2e062f2319e7b5df7"
hardening = ["vis", "cfi"]
