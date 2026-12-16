pkgname = "beneath-a-steel-sky"
pkgver = "1.2"
pkgrel = 0
# scummvm runs it; the trigger downloads it
depends = ["coreutils", "curl", "libarchive-progs", "scummvm"]
# Beneath a Steel Sky, freeware, as ScummVM's site distributes it (CD
# version, with speech). The package holds none of it: its trigger, run
# as the package's own README lands in the directory it watches,
# downloads bass-cd-1.2.zip from that site, checks its SHA-256 and
# unpacks it into /usr/share/games/beneath-a-steel-sky. A failed
# download fails the install; "apk fix beneath-a-steel-sky" tries again.
# Removing the package can't remove the files the trigger made
triggers = ["/usr/share/beneath-a-steel-sky"]
pkgdesc = "Beneath a Steel Sky, freeware, for ScummVM"
license = "custom:none"
url = "https://www.scummvm.org/games"
# no tests; the link for ScummVM points at the directory the trigger
# makes, which no package owns
options = ["!check", "brokenlinks"]


def install(self):
    self.install_file(
        self.files_path / "README", "usr/share/beneath-a-steel-sky"
    )
    self.install_file(
        self.files_path / "beneath-a-steel-sky.desktop",
        "usr/share/applications",
    )
    # ScummVM's launcher lists the games linked here
    self.install_dir("usr/share/games/scummvm")
    self.install_link(
        "usr/share/games/scummvm/beneath-a-steel-sky", "../beneath-a-steel-sky"
    )
