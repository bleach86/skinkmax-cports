pkgname = "wolf3d-shareware"
pkgver = "1.4"
pkgrel = 1
hostmakedepends = ["dynamite"]
pkgdesc = "Wolfenstein 3D: Escape from Castle Wolfenstein, shareware"
license = "custom:wolf3d-shareware"
url = "https://www.gamers.org/pub/mirrors/ftp.3drealms.com/share"
# Apogee's shareware release as 3D Realms had it, from gamers.org's mirror
# of 3D Realms' files, as game-data-packager has it (data/wolf3d.yaml,
# 1wolf14.zip?3drealms): its sizes and checksums of 1wolf14.zip and of
# the game's files match
source = f"{url}/1wolf14.zip"
sha256 = "cb2a2ef7ecef14152c65ff93cc3b84fbd3e8eb0c5c1de41a6fc8cdef559451a8"
# vendor.doc: free to copy, upload and pass around without charge, with
# all of the files, unmodified
options = ["!check"]


def build(self):
    # the installer's archive of the game's files, id's own format
    self.mkdir("game")
    self.do("id-shr-extract", "../W3DSW14.SHR", wrksrc="game")


def install(self):
    for f in sorted((self.cwd / "game").iterdir()):
        self.install_file(f, "usr/share/games/wolf3d")
    self.install_file("FILE_ID.DIZ", "usr/share/games/wolf3d")
    self.install_license("game/vendor.doc")
