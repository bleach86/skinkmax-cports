pkgname = "drascula"
pkgver = "1.0"
pkgrel = 0
# scummvm runs it; the trigger downloads it
depends = ["coreutils", "curl", "libarchive-progs", "scummvm"]
# Drascula: The Vampire Strikes Back, freeware, as ScummVM's site
# distributes it (English, with its music in Ogg Vorbis). The package
# holds none of it: its trigger, run as the package's own README lands
# in the directory it watches, downloads drascula-1.0.zip and
# drascula-audio-2.0.zip from that site, checks their SHA-256 and
# unpacks them into /usr/share/games/drascula. A failed download fails
# the install; "apk fix drascula" tries again. Removing the package
# can't remove the files the trigger made
triggers = ["/usr/share/drascula"]
pkgdesc = "Drascula: The Vampire Strikes Back, freeware, for ScummVM"
license = "custom:none"
url = "https://www.scummvm.org/games"
# no tests; the link for ScummVM points at the directory the trigger
# makes, which no package owns
options = ["!check", "brokenlinks"]


def install(self):
    self.install_file(self.files_path / "README", "usr/share/drascula")
    self.install_file(
        self.files_path / "drascula.desktop", "usr/share/applications"
    )
    # ScummVM's launcher lists the games linked here
    self.install_dir("usr/share/games/scummvm")
    self.install_link("usr/share/games/scummvm/drascula", "../drascula")
