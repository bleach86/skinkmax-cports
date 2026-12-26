pkgname = "libinput"
pkgver = "1.31.3_p1"
pkgrel = 0
build_style = "meson"
# Skink Max: Chimera's, without libwacom (-Dlibwacom=false). libwacom is
# the database of drawing tablets, and Chimera's depends on Python for
# its tool, so every game's mouse (libskinkmax, on libinput) pulled in
# Python; Skink Max has no way to connect a tablet. In user, 1.31.3_p1
# (apk's versions can't carry a name) above Chimera's 1.31.3, so that a
# plain upgrade puts it in Chimera's place
configure_args = [
    "-Ddocumentation=false",
    "-Dtests=true",
    "-Ddebug-gui=false",
    "-Dlibwacom=false",
]
hostmakedepends = ["meson", "pkgconf"]
makedepends = [
    "libevdev-devel",
    "mtdev-devel",
    "udev-devel",
]
checkdepends = ["check-devel", "python-pytest", "bash"]
pkgdesc = "Input abstraction library for Wayland and X"
license = "MIT"
url = "https://www.freedesktop.org/wiki/Software/libinput"
# GitLab's archive of the tag; its .tar.gz link serves this same bzip2 file
source = f"https://gitlab.freedesktop.org/libinput/libinput/-/archive/{pkgver[:-3]}/libinput-{pkgver[:-3]}.tar.bz2"
sha256 = "01414457befc3d1c68a328ebe01eacec8e7077a4ff08e181f5659daf9f50930e"


def post_install(self):
    self.install_license("COPYING")


@split("devel")
def _(self):
    self.depends += makedepends
    return self.default_devel()
