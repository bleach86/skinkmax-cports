pkgname = "dreamweb"
pkgver = "1.1"
pkgrel = 0
# scummvm runs it; the trigger downloads it
depends = ["coreutils", "curl", "libarchive-progs", "scummvm"]
# DreamWeb, freeware, as ScummVM's site distributes it (floppy version,
# English (UK)). The package holds none of it: its trigger, run as the
# package's own README lands in the directory it watches, downloads
# dreamweb-uk-1.1.zip from that site, checks its SHA-256 and unpacks it
# into /usr/share/games/dreamweb. A failed download fails the install;
# "apk fix dreamweb" tries again. Removing the package can't remove the
# files the trigger made
triggers = ["/usr/share/dreamweb"]
pkgdesc = "DreamWeb, freeware, for ScummVM"
license = "custom:none"
url = "https://www.scummvm.org/games"
# no tests; the link for ScummVM points at the directory the trigger
# makes, which no package owns
options = ["!check", "brokenlinks"]


def install(self):
    self.install_file(self.files_path / "README", "usr/share/dreamweb")
    self.install_file(
        self.files_path / "dreamweb.desktop", "usr/share/applications"
    )
    # ScummVM's launcher lists the games linked here
    self.install_dir("usr/share/games/scummvm")
    self.install_link("usr/share/games/scummvm/dreamweb", "../dreamweb")
