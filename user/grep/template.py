# GNU grep as plain grep, in place of chimerautils' BSD grep, which is far
# slower on Skink Max; based on main/ggrep
pkgname = "grep"
pkgver = "3.12"
pkgrel = 0
build_style = "gnu_configure"
configure_args = ["--disable-nls", "--disable-perl-regexp"]
# fails to regen due to gnulib junk
configure_gen = []
hostmakedepends = ["pkgconf"]
checkdepends = ["perl"]
# versioned, so -man also replaces chimerautils-man
replaces = ["chimerautils>=0"]
replaces_priority = 100
pkgdesc = "GNU grep"
license = "GPL-3.0-or-later"
url = "https://www.gnu.org/software/grep"
source = f"$(GNU_SITE)/grep/grep-{pkgver}.tar.xz"
sha256 = "2649b27c0e90e632eadcd757be06c6e9a4f48d941de51e7c0f83ff76408a07b9"
hardening = ["vis", "cfi"]
# chimerautils stays installed and keeps providing cmd:grep, as in
# main/base-cbuild-progs
options = ["!scancmd"]


def post_install(self):
    # chimerautils' rgrep is a link to grep, which only BSD grep honours;
    # this is Debian's rgrep script
    self.install_bin(self.files_path / "rgrep")
