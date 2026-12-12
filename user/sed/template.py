# GNU sed as plain sed, in place of chimerautils' BSD sed, which is slower
# on Skink Max; based on main/gsed
pkgname = "sed"
pkgver = "4.10"
pkgrel = 0
build_style = "gnu_configure"
configure_args = [
    "--disable-nls",
    "--disable-acl",
    "--without-selinux",
    "ac_cv_lib_error_at_line=no",
    "ac_cv_header_sys_cdefs_h=no",
]
# fails to regen due to gnulib stuff
configure_gen = []
makedepends = ["linux-headers"]
checkdepends = ["perl", "bash"]
# versioned, so -man also replaces chimerautils-man
replaces = ["chimerautils>=0"]
replaces_priority = 100
pkgdesc = "GNU stream editor"
license = "GPL-3.0-or-later"
url = "http://www.gnu.org/software/sed"
source = f"$(GNU_SITE)/sed/sed-{pkgver}.tar.xz"
sha256 = "b8e72182b2ec96a3574e2998c47b7aaa64cc20ce000d8e9ac313cc07cecf28c7"
hardening = ["vis", "cfi"]
# mostly only gnulib tests run as they are; chimerautils stays installed
# and keeps providing cmd:sed, as in main/base-cbuild-progs
options = ["!check", "!scancmd"]
