pkgname = "lure-of-the-temptress"
pkgver = "1.1"
pkgrel = 0
# scummvm runs it; the trigger downloads it
depends = ["coreutils", "curl", "libarchive-progs", "scummvm"]
# Lure of the Temptress, freeware, as ScummVM's site distributes it
# (English). The package holds none of it: its trigger, run as the
# package's own README lands in the directory it watches, downloads
# lure-1.1.zip from that site, checks its SHA-256 and unpacks it into
# /usr/share/games/lure-of-the-temptress. A failed download fails the
# install; "apk fix lure-of-the-temptress" tries again. Removing the
# package can't remove the files the trigger made
triggers = ["/usr/share/lure-of-the-temptress"]
pkgdesc = "Lure of the Temptress, freeware, for ScummVM"
license = "custom:none"
url = "https://www.scummvm.org/games"
# no tests; the link for ScummVM points at the directory the trigger
# makes, which no package owns
options = ["!check", "brokenlinks"]


def install(self):
    self.install_file(
        self.files_path / "README", "usr/share/lure-of-the-temptress"
    )
    self.install_file(
        self.files_path / "lure-of-the-temptress.desktop",
        "usr/share/applications",
    )
    # ScummVM's launcher lists the games linked here
    self.install_dir("usr/share/games/scummvm")
    self.install_link(
        "usr/share/games/scummvm/lure-of-the-temptress",
        "../lure-of-the-temptress",
    )
