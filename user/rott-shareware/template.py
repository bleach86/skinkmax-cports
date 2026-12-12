pkgname = "rott-shareware"
pkgver = "1.3"
pkgrel = 1
pkgdesc = "Rise of the Triad: The HUNT Begins, the shareware episode"
license = "custom:rott-shareware"
url = "https://www.gamers.org/pub/mirrors/ftp.3drealms.com/share"
# Apogee's own shareware release, from a mirror of 3D Realms' FTP site, as
# game-data-packager has it (data/rott.yaml, etc/3drealms-mirrors): its
# MD5s, 1rott13.zip 0fafd6b629eab80278fc726e31f9cf41, ROTTSW13.SHR
# 770356b78619e0566efaffdc1806bae0 and HUNTBGIN.WAD
# 37793500e3b1de2125a98604b69838e3, match
source = f"{url}/1rott13.zip"
sha256 = "eea67a85845d52fa0ee7272e3ae24b79769ed1e8bdff7b1360904078bc51ad1e"
# VENDOR.DOC, key points and [3][A]: free to copy, upload and pass around
# by on-line service without charge, with all of the program's files as
# released, unchanged
options = ["!check"]


def build(self):
    # the installer's archive, itself a zip
    self.mkdir("game")
    self.do("bsdtar", "xf", "ROTTSW13.SHR", "-C", "game")


def install(self):
    for f in sorted((self.cwd / "game").iterdir()):
        self.install_file(f, "usr/share/games/rott")
    self.install_license("game/VENDOR.DOC")
