pkgname = "duke3d-shareware"
pkgver = "1.3d"
pkgrel = 1
pkgdesc = "Duke Nukem 3D shareware episode"
license = "custom:duke3d-shareware"
url = "https://3drealms.com/catalog/duke-nukem-3d_27"
# 3D Realms' own shareware release, from a mirror of its FTP site, as
# game-data-packager has it (data/duke3d.yaml, etc/3drealms-mirrors): its
# MD5s, 3dduke13.zip 04e4ca70b8a2d59ed56c451c5c1d5d39 and DUKE3D.GRP
# c03558e3a78d1c5356dc69b6134c5b55, match
source = (
    "https://www.gamers.org/pub/mirrors/ftp.3drealms.com/share/3dduke13.zip"
)
sha256 = "c67efd179022bc6d9bde54f404c707cbcbdc15423c20be72e277bc2bdddf3d0e"
# LICENSE.TXT, 3[B] and [C]: free WWW and FTP sites may offer it, with
# all of the game's files as released, unchanged
options = ["!check"]


def build(self):
    # the installer's archive, itself a zip
    self.mkdir("game")
    self.do("bsdtar", "xf", "DN3DSW13.SHR", "-C", "game")


def install(self):
    for f in sorted((self.cwd / "game").iterdir()):
        self.install_file(f, "usr/share/games/jfduke3d")
    self.install_license("game/LICENSE.TXT")
