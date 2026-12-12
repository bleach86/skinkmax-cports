pkgname = "doom-wad-shareware"
pkgver = "1.9"
pkgrel = 0
pkgdesc = "Doom shareware episode, doom1.wad"
license = "custom:doom-shareware"
url = "https://doomwiki.org/wiki/DOOM1.WAD"
# Debian's doom-wad-shareware: its doom1.wad, the 1.9 shareware release
# (MD5 f0cefca49926d00903cf57551d901abe, as game-data-packager's
# data/doom.yaml has it), and its copyright file, with id's license and
# John Carmack's word that the shareware WAD is freely distributable
source = [
    "$(DEBIAN_SITE)/non-free/d/doom-wad-shareware/doom-wad-shareware_1.9.fixed.orig.tar.gz",
    "$(DEBIAN_SITE)/non-free/d/doom-wad-shareware/doom-wad-shareware_1.9.fixed-5.debian.tar.xz",
]
source_paths = [".", "debian-pkg"]
sha256 = [
    "e02c8b5e01be7373d4c53f82556118e2aaaf8f83fa2af5eee1efadf9c55c4eb1",
    "57ee8d82c6533475a7001297dca396a0645b96f37801c1cf0741e014c352b3b3",
]
# data, no tests
options = ["!check"]


def install(self):
    self.install_file("doom1.wad", "usr/share/games/doom")
    self.install_license("debian-pkg/copyright")
