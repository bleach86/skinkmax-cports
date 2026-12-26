pkgname = "frotz"
pkgver = "2.55"
pkgrel = 1
build_style = "makefile"
make_build_target = "frotz"
# no sound (SOUND_TYPE=none): only a few of Infocom's later games have
# sound effects, and libao brought PulseAudio's library, dbus and five
# audio libraries with it
make_build_args = ["PREFIX=/usr", "SOUND_TYPE=none"]
make_install_args = ["SOUND_TYPE=none"]
# its Makefile adds to CFLAGS (and, on Linux, _POSIX_C_SOURCE), so the
# flags come through the environment
make_use_env = True
hostmakedepends = ["pkgconf"]
makedepends = ["ncurses-devel"]
pkgdesc = "Interpreter for Infocom and other Z-machine games"
license = "GPL-2.0-or-later"
url = "https://gitlab.com/DavidGriffith/frotz"
source = f"{url}/-/archive/{pkgver}/frotz-{pkgver}.tar.gz"
sha256 = "a8c4c4d79a2aa9b39e0efbbd3e0803f1dc5ef36f75f2c2945e295d190575eb09"
# no test target: src/test's story files are run by hand
options = ["!check"]
