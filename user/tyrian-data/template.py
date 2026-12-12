pkgname = "tyrian-data"
pkgver = "2.1"
pkgrel = 0
# the trigger's
depends = ["coreutils", "curl", "libarchive-progs"]
# Tyrian 2.1 was released as freeware in 2004, to play and share with
# friends, not clearly to redistribute, so the package holds none of it:
# its trigger, run as the package's own README lands in the directory it
# watches, downloads tyrian21.zip from Camanis.net (game-data-packager's
# mirror, data/tyrian.yaml: its MD5, 2a3b206a6de25ed4b771af073f8ca904,
# matches), checks its SHA-256 and unpacks it into /usr/share/games/tyrian,
# all but the DOS programs. A failed download fails the install;
# "apk fix tyrian-data" tries again. Removing the package can't remove
# the files the trigger made
triggers = ["/usr/share/tyrian-data"]
pkgdesc = "Tyrian 2.1's data, downloaded from its freeware release"
license = "custom:none"
url = "https://camanis.net/tyrian"
# no tests
options = ["!check"]


def install(self):
    self.install_file(self.files_path / "README", "usr/share/tyrian-data")
