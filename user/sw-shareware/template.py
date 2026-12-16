pkgname = "sw-shareware"
pkgver = "1.2"
pkgrel = 0
# the trigger's
depends = ["coreutils", "curl", "libarchive-progs"]
# Shadow Warrior's shareware licence lets individuals pass the game on
# free of charge, all its files unchanged, but names no web or FTP sites,
# so the package holds none of it: its trigger, run as the package's own
# README lands in the directory it watches, downloads 3dsw12.zip, 3D
# Realms' release, from a mirror of its FTP site (as game-data-packager
# has it, etc/3drealms-mirrors), checks its SHA-256 and unpacks it into
# /usr/share/games/jfsw, all but the DOS programs. A failed download
# fails the install; "apk fix sw-shareware" tries again. Removing the
# package can't remove the files the trigger made
triggers = ["/usr/share/sw-shareware"]
pkgdesc = "Shadow Warrior shareware episode, downloaded from 3D Realms' release"
license = "custom:none"
url = "https://www.gamers.org/pub/mirrors/ftp.3drealms.com/share"
# no tests
options = ["!check"]


def install(self):
    self.install_file(self.files_path / "README", "usr/share/sw-shareware")
