pkgname = "cosmo-shareware"
pkgver = "1.20"
pkgrel = 0
hostmakedepends = ["dynamite"]
pkgdesc = "Cosmo's Cosmic Adventure: Forbidden Planet, shareware"
license = "custom:cosmo-shareware"
url = "https://www.gamers.org/pub/mirrors/ftp.3drealms.com/share"
# Apogee's own shareware release, version 1.20 of 15 April 1992, from a
# mirror of 3D Realms' FTP site; its three game files are the sizes
# VENDOR.DOC lists
source = f"{url}/1cosmo.zip"
sha256 = "45e30c651e2676b818187d466a1135701b0b26145c7ad2f40775ed2d43acec4c"
# VENDOR.DOC, key points and [3][A]: free to copy, upload and pass around
# by on-line service without charge, with all of the program's files as
# released, unchanged
options = ["!check"]


def build(self):
    # the installer's archive of the game's files, id's own format
    self.mkdir("game")
    self.do("id-shr-extract", "../COSSW12.SHR", wrksrc="game")


def install(self):
    for f in sorted((self.cwd / "game").iterdir()):
        self.install_file(f, "usr/share/games/cosmo")
    self.install_file("FILE_ID.DIZ", "usr/share/games/cosmo")
    self.install_license("game/vendor.doc")
