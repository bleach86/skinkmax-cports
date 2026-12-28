# GNU coreutils in place of chimerautils' BSD versions of the same commands,
# which are slower on Skink Max (ls 2.7x, sort 1.6x); one program each, as
# upstream builds them. chimerautils keeps its other commands.
pkgname = "coreutils"
pkgver = "9.13"
pkgrel = 0
build_style = "gnu_configure"
configure_args = [
    "--disable-nls",
    "--without-selinux",
    "--without-openssl",
    "--without-libgmp",
]
# fails to regen due to gnulib junk
configure_gen = []
hostmakedepends = ["pkgconf"]
makedepends = ["linux-headers"]
checkdepends = ["perl"]
# versioned, so -man also replaces chimerautils-man
replaces = ["chimerautils>=0"]
replaces_priority = 100
pkgdesc = "GNU core utilities"
license = "GPL-3.0-or-later"
url = "https://www.gnu.org/software/coreutils"
source = f"$(GNU_SITE)/coreutils/coreutils-{pkgver}.tar.xz"
sha256 = "10eecd69e248a3c78c8103acbedb28eaa40e8d411f0f2bc779ba1c016daa78f9"
hardening = ["vis", "cfi"]
# chimerautils stays installed and keeps providing the commands both have,
# as in main/base-cbuild-progs
options = ["!scancmd"]
