pkgname = "scummvm"
pkgver = "2026.4.0"
pkgrel = 7
archs = ["riscv64"]
build_style = "configure"
# ScummVM's own configure, not autoconf's: the Skink Max backend
# (files/backends/platform/skinkmax/, on libskinkmax) in place of SDL, its
# engines as plugins.
# MT-32 emulation and the scalers are left out:
# the first is far beyond a 70 MHz CPU, the second only SDL's backend uses.
# So are the engines no game of which can run here: the 3D ones, and those
# whose games all need a screen bigger than the framebuffer's 640x480
_no_engines = [
    "alcachofa",  # 3D, 800x600
    "crab",  # 1280x720
    "gnap",  # 800x600
    "grim",  # 3D
    "hpl1",  # 3D
    "myst3",  # 3D
    "ngi",  # 800x600
    "stark",  # 3D
    "sword25",  # 800x600
    "tetraedge",  # 3D
    "twp",  # 3D, 1280x720
    "wme3d",  # Wintermute's 3D games
]
configure_args = [
    "--backend=skinkmax",
    "--prefix=/usr",
    "--libdir=/usr/lib",
    "--datadir=/usr/share/scummvm",
    "--mandir=/usr/share/man",
    "--docdir=/usr/share/doc/scummvm",
    "--enable-release",
    "--enable-plugins",
    "--default-dynamic",
    "--disable-mt32emu",
    "--disable-scalers",
    "--disable-hq-scalers",
    "--disable-tts",
    "--disable-engine=" + ",".join(_no_engines),
]
hostmakedepends = ["pkgconf"]
makedepends = [
    "faad2-devel",
    "flac-devel",
    "freetype-devel",
    "fribidi-devel",
    "giflib-devel",
    "libjpeg-turbo-devel",
    "libmikmod-devel",
    "libopl3-devel",
    "libpng-devel",
    "libskinkmax-devel",
    "libtheora-devel",
    "libvorbis-devel",
    "linux-headers",
    "zlib-ng-compat-devel",
]
depends = ["libskinkmax>=1.1"]
pkgdesc = "Engine for classic graphical adventure games on Skink Max"
license = "GPL-3.0-or-later"
url = "https://www.scummvm.org"
source = f"https://downloads.scummvm.org/frs/scummvm/{pkgver}/scummvm-{pkgver}.tar.xz"
sha256 = "cd660b34104da7f85ed0a11b7c6c2320c629bb87ee297935711ebc1e09731f12"
# its engines' arithmetic overflows as the games' original code did: the
# trap on signed overflow stops them (Sfinx at its title)
hardening = ["!int"]


def post_extract(self):
    self.cp(
        self.files_path / "backends/platform/skinkmax",
        "backends/platform/skinkmax",
        recursive=True,
    )


def init_configure(self):
    self.configure_args += [f"--host={self.profile.triplet}"]


def install(self):
    self.make.install()
    # the scalable icon in icons/hicolor stays; the XPM copy goes
    self.uninstall("usr/share/pixmaps")
    # Two data files only some games need, each over 15 MB, are packages
    # of their own, scummvm-cjk-fonts and scummvm-ultima-data, so that
    # this one stays under GitHub's 100 MB a file and its updates don't
    # fetch them again
    self.uninstall("usr/share/scummvm/fonts-cjk.dat")
    self.uninstall("usr/share/scummvm/ultima.dat")
