pkgname = "keen1-shareware"
pkgver = "1.31"
pkgrel = 0
hostmakedepends = ["dynamite"]
pkgdesc = "Commander Keen 1: Marooned on Mars, shareware"
license = "custom:keen1-shareware"
url = "https://www.gamers.org/pub/mirrors/ftp.3drealms.com/share"
# Apogee's own shareware release, from gamers.org's mirror of 3D Realms'
# files, as game-data-packager has it (data/keen.yaml): its MD5s of
# 1keen.zip, CK1SW131.SHR and the game's files match. The shareware
# episode is the whole of Keen 1.
source = f"{url}/1keen.zip"
sha256 = "c1b6c2ba73183a4e4fa049694a4da68628113229346fc6d0ed410d740d17791b"
# VENDOR.DOC: free to copy, upload and pass around without charge, with
# all of the files, unmodified
options = ["!check"]


def build(self):
    # the installer's archive of the game's files, id's own format
    self.mkdir("game")
    self.do("id-shr-extract", "../CK1SW131.SHR", wrksrc="game")


def install(self):
    for f in sorted((self.cwd / "game").iterdir()):
        self.install_file(f, "usr/share/games/keen1")
    self.install_file("FILE_ID.DIZ", "usr/share/games/keen1")
    self.install_license("game/vendor.doc")
