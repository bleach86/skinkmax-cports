pkgname = "duke2-shareware"
pkgver = "1.0"
pkgrel = 0
pkgdesc = "Duke Nukem II shareware episode"
license = "custom:duke2-shareware"
url = "https://www.gamers.org/pub/mirrors/ftp.3drealms.com/share"
# Apogee's shareware release as 3D Realms had it, from gamers.org's mirror
# of 3D Realms' files: its NUKEM2.EXE's SHA-256 is the shareware one
# Duke2Reconstructed's README lists
source = f"{url}/4duke.zip"
sha256 = "c94479ace93a8923615ddebea96bcd18242a3a31f54cdcbc84e02ca0ab685829"
# VENDOR.DOC: free to copy, upload and pass around without charge, with
# all of the files, unmodified
options = ["!check"]


def build(self):
    # the installer's archive, itself a zip
    self.mkdir("game")
    self.do("bsdtar", "xf", "DN2SW10.SHR", "-C", "game")


def install(self):
    for f in sorted((self.cwd / "game").iterdir()):
        self.install_file(f, "usr/share/games/duke2")
    self.install_file("FILE_ID.DIZ", "usr/share/games/duke2")
    self.install_license("game/VENDOR.DOC")
