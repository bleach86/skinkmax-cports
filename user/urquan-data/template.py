pkgname = "urquan-data"
pkgver = "0.8.0"
pkgrel = 3
pkgdesc = "Ur-Quan Masters (Star Control II): its content"
license = "CC-BY-NC-SA-2.5"
url = "https://sc2.sourceforge.net"
source = (
    f"https://github.com/z-erica/sc2-uqm/archive/refs/tags/v{pkgver}.tar.gz"
)
sha256 = "bf65c4346ed316800e45f67805a14cf22bf96bb7585a5e42ad4999176b8301ed"
# The PC version's content, for urquan, in /usr/share/games/urquan: a
# package of its own, so that the game's updates don't fetch it again
# content alone: nothing to test
options = ["!check"]


def install(self):
    # COPYING holds the content's licence, CC BY-NC-SA 2.5
    self.install_license("sc2/COPYING")
    self.install_files("sc2/content", "usr/share/games", name="urquan")
    # the 3DO's music and speech: not yet
    self.uninstall("usr/share/games/urquan/addons")
