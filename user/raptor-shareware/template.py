pkgname = "raptor-shareware"
pkgver = "1.2"
pkgrel = 0
pkgdesc = "Raptor: Call of the Shadows, the shareware episode"
license = "custom:raptor-shareware"
url = "https://www.gamers.org/pub/mirrors/ftp.3drealms.com/share"
# Apogee's own shareware release, version 1.2 of 1 October 1994, from a
# mirror of 3D Realms' FTP site; the raptor package's game reads 1.2's
# files only
source = f"{url}/1rap12.zip"
sha256 = "7d6b062dcdc76d9ea02d8d71af14e5043223581d792f6ead4eb1316fd0351552"
# VENDOR.DOC, key points and [3][A]: free to copy, upload and pass around
# by on-line service without charge, with all of the program's files as
# released, unchanged
options = ["!check"]


def build(self):
    # the installer's archive, itself a zip
    self.mkdir("game")
    self.do("bsdtar", "xf", "RAPSW12.SHR", "-C", "game")


def install(self):
    for f in sorted((self.cwd / "game").iterdir()):
        self.install_file(f, "usr/share/games/raptor")
    self.install_license("game/VENDOR.DOC")
