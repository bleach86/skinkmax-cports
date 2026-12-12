pkgname = "abuse-sfx"
pkgver = "0.8"
pkgrel = 0
# the trigger's
depends = ["coreutils", "curl", "libarchive-progs"]
# Abuse's sound effects and music are Bobby Prince's, not public domain
# with the rest of its data: he let them be copied unmodified (Debian's
# abuse-sfx), and the GitHub fork leaves them out (data/READMD.md) for
# the download from Zoy's Abuse page. So the package holds none of them:
# its trigger, run as the package's own README lands in the directory it
# watches, downloads abuse-0.8.tar.gz from abuse.zoy.org, checks its
# SHA-256 and unpacks data/sfx (with voice/) and data/music's HMI files,
# as data/CMakeLists.txt installs them, into /usr/share/games/abuse.
# A failed download fails the install; "apk fix abuse-sfx" tries again.
# Removing the package can't remove the files the trigger made
triggers = ["/usr/share/abuse-sfx"]
pkgdesc = "Abuse's sound effects and music, downloaded from its 0.8 release"
license = "custom:none"
url = "http://abuse.zoy.org/wiki/download"
# no tests
options = ["!check"]


def install(self):
    self.install_file(self.files_path / "README", "usr/share/abuse-sfx")
