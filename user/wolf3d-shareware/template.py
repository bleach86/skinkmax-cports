pkgname = "wolf3d-shareware"
pkgver = "1.4"
pkgrel = 0
pkgdesc = "Wolfenstein 3D: Escape from Castle Wolfenstein, shareware"
license = "custom:wolf3d-shareware"
url = "https://ftp.funet.fi/pub/msdos/games/apogee"
# Apogee's own shareware release, from funet's mirror of Apogee's files,
# as game-data-packager has it (data/wolf3d.yaml, etc/apogee-mirrors): its
# SHA-256s of 1wolf14.zip and of the game's files match
source = f"{url}/1wolf14.zip"
sha256 = "c3d355ed9f887a94239140070b15d4042ec68a4a456171c2853edc04727b1171"
# VENDOR.DOC: free to copy and pass around without charge, by any hobby,
# user or computer interest group or electronically; for money only as
# released, with all of its files
options = ["!check"]


def build(self):
    # the installer's archive of the game's files, itself a zip
    self.mkdir("game")
    self.do("bsdtar", "xf", "WOLF.1", "-C", "game")


def install(self):
    for f in sorted((self.cwd / "game").iterdir()):
        self.install_file(f, "usr/share/games/wolf3d")
    self.install_file("VENDOR.DOC", "usr/share/games/wolf3d")
    self.install_file("FILE_ID.DIZ", "usr/share/games/wolf3d")
    self.install_license("VENDOR.DOC")
