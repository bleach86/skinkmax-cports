pkgname = "opendoas"
pkgver = "6.8.2"
pkgrel = 4
build_style = "configure"
# Skink Max: no PAM, passwords from /etc/shadow (doas's shadow.c): PAM's
# module loading and its unix_chkpwd helper took most of each doas's
# 141-155 ms on the board
configure_args = [
    "--without-pam",
    "--with-shadow",
    "--with-timestamp",
    "--prefix=/usr",
]
hostmakedepends = ["byacc"]
pkgdesc = "Portable OpenBSD doas to execute commands as another user"
license = "ISC AND BSD-3-Clause"
url = "https://github.com/Duncaen/OpenDoas"
source = f"{url}/archive/v{pkgver}.tar.gz"
sha256 = "6da058a0e70b7543bc60624389b0b00b686189ec933828c522bf8b2600495a67"
file_modes = {"usr/bin/doas": ("root", "root", 0o4755)}
hardening = ["vis", "cfi"]
# no test suite
options = ["etcfiles", "!check"]


def post_install(self):
    self.install_license("LICENSE")
    # default conf
    self.install_file(self.files_path / "doas.conf", "etc")
