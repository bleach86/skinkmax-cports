pkgname = "hexen-demo"
pkgver = "1.0"
pkgrel = 0
# the trigger's
depends = ["coreutils", "curl", "libarchive-progs"]
# Hexen's demo is id's free download, with no licence in it to say it may
# be passed on, so the package holds none of it: its trigger, run as the
# package's own README lands in the directory it watches, downloads
# hexndemo.zip from idgames (its HEXEN.WAD's MD5,
# 876a5a44c7b68f04b3bb9bc7a5bd69d6, matches game-data-packager's
# data/hexen.yaml), checks its SHA-256 and unpacks it into
# /usr/share/games/hexen, all but the DOS programs. A failed download
# fails the install; "apk fix hexen-demo" tries again. Removing the
# package can't remove the files the trigger made
triggers = ["/usr/share/hexen-demo"]
pkgdesc = "Hexen's four-level demo, downloaded from id's release"
license = "custom:none"
url = "https://www.gamers.org/pub/idgames/idstuff/hexen"
# no tests; hexen.wad links to what the trigger downloads
options = ["!check", "brokenlinks"]


def install(self):
    self.install_file(self.files_path / "README", "usr/share/hexen-demo")
    # where Chocolate Hexen looks for it
    self.install_dir("usr/share/games/doom")
    self.install_link("usr/share/games/doom/hexen.wad", "../hexen/HEXEN.WAD")
