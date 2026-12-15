pkgname = "keen4-shareware"
pkgver = "1.4"
pkgrel = 0
hostmakedepends = ["dynamite"]
pkgdesc = "Commander Keen 4: Secret of the Oracle, shareware"
license = "custom:keen4-shareware"
url = "https://www.gamers.org/pub/mirrors/ftp.3drealms.com/share"
# Apogee's own shareware release, from gamers.org's mirror of 3D Realms'
# files, as game-data-packager has it (data/keen4.yaml): its SHA-256s of
# 4keen.zip and of the game's files match
source = f"{url}/4keen.zip"
sha256 = "f7c63feb8bbec817646d95aa26313df1654c01eda8f7ccc5cfd0c0bc0b5e305e"
# VENDOR.DOC: free to copy, upload and pass around without charge, with
# all of the files, unmodified
options = ["!check"]


def build(self):
    # the installer's archive of the game's files, id's own format
    self.mkdir("game")
    self.do("id-shr-extract", "../CK4SW14.SHR", wrksrc="game")


def install(self):
    for f in sorted((self.cwd / "game").iterdir()):
        self.install_file(f, "usr/share/games/keen4")
    self.install_file("FILE_ID.DIZ", "usr/share/games/keen4")
    self.install_license("game/vendor.doc")
