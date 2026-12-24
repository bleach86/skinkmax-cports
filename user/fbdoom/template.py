pkgname = "fbdoom"
pkgver = "3.1.1"
pkgrel = 0
# Doom's port is doom now (Chocolate Doom, as heretic, hexen and strife):
# this brings it in where fbdoom was, fbdoom the command still, and doom
# brings fbdoom's saved games over (fbdoom_saves.c)
depends = ["doom"]
pkgdesc = "Transitional package for doom"
license = "custom:none"
url = "https://www.chocolate-doom.org"
# the command, doom's
broken_symlinks = ["usr/bin/fbdoom"]


def install(self):
    self.install_dir("usr/bin")
    self.install_link("usr/bin/fbdoom", "doom")
