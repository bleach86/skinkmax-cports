pkgname = "mawk"
pkgver = "1.3.4.20260302"
pkgrel = 0
# as mawk alone: /usr/bin/awk stays chimerautils' awk. Built in its own
# tree, as its manual page's install needs
build_style = "gnu_configure"
configure_gen = []
make_dir = "."
pkgdesc = "Thomas Dickey's AWK interpreter"
license = "GPL-2.0-only"
url = "https://invisible-island.net/mawk"
source = f"https://invisible-island.net/archives/mawk/mawk-{pkgver[:5]}-{pkgver[6:]}.tgz"
sha256 = "e2c08a77d0a84a01f9be454d1ca3872d4f103f9ada683d075198b0c6e965633d"
hardening = ["vis", "cfi"]
