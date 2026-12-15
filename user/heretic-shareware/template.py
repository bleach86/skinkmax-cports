pkgname = "heretic-shareware"
pkgver = "1.2"
pkgrel = 0
pkgdesc = "Heretic: Shadow of the Serpent Riders, the shareware episode"
license = "custom:heretic-shareware"
url = "https://www.gamers.org/pub/idgames/idstuff/heretic"
# id's shareware release, as game-data-packager has it (data/heretic.yaml):
# its SHA-256s, htic_v12.zip
# 5ffbb47e4a5750fef144c312973ee5782266b4a63474b77478103b6c1aaed39d and
# HERETIC1.WAD 3ab2f21828877e49e5eb3220785aaf8798050b7c4132003b5db7b8f3678bede4,
# match
source = f"{url}/htic_v12.zip"
sha256 = "5ffbb47e4a5750fef144c312973ee5782266b4a63474b77478103b6c1aaed39d"
# LICENSE.DOC: free to distribute electronically, all of the program's
# files as released, unchanged and compressed, without charge
options = ["!check"]


def build(self):
    # the installer, split in two, is a self-extracting zip
    with open(self.cwd / "htic_v12.exe", "wb") as out:
        for part in ["HTIC_V12.1", "HTIC_V12.2"]:
            with open(self.cwd / part, "rb") as f:
                out.write(f.read())
    self.mkdir("game")
    self.do("bsdtar", "xf", "htic_v12.exe", "-C", "game")


def install(self):
    for f in sorted((self.cwd / "game").iterdir()):
        self.install_file(f, "usr/share/games/heretic")
    # where Chocolate Heretic looks for it, as Debian's packages put it
    self.install_dir("usr/share/games/doom")
    self.install_link(
        "usr/share/games/doom/heretic1.wad", "../heretic/HERETIC1.WAD"
    )
    self.install_license("game/LICENSE.DOC")
