pkgname = "flight-of-the-amazon-queen"
pkgver = "1.0"
pkgrel = 0
# scummvm runs it; the trigger downloads it
depends = ["coreutils", "curl", "libarchive-progs", "scummvm"]
# Flight of the Amazon Queen, freeware, as ScummVM's site distributes it
# (CD version, with speech). The package holds none of it: its trigger,
# run as the package's own README lands in the directory it watches,
# downloads FOTAQ_Talkie-original.zip from that site, checks its SHA-256
# and unpacks it into /usr/share/games/flight-of-the-amazon-queen. A
# failed download fails the install; "apk fix
# flight-of-the-amazon-queen" tries again. Removing the package can't
# remove the files the trigger made
triggers = ["/usr/share/flight-of-the-amazon-queen"]
pkgdesc = "Flight of the Amazon Queen, freeware, for ScummVM"
license = "custom:none"
url = "https://www.scummvm.org/games"
# no tests; the link for ScummVM points at the directory the trigger
# makes, which no package owns
options = ["!check", "brokenlinks"]


def install(self):
    self.install_file(
        self.files_path / "README", "usr/share/flight-of-the-amazon-queen"
    )
    self.install_file(
        self.files_path / "flight-of-the-amazon-queen.desktop",
        "usr/share/applications",
    )
    # ScummVM's launcher lists the games linked here
    self.install_dir("usr/share/games/scummvm")
    self.install_link(
        "usr/share/games/scummvm/flight-of-the-amazon-queen",
        "../flight-of-the-amazon-queen",
    )
