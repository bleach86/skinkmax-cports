pkgname = "cavestory"
pkgver = "2.6.5_git20261023"
pkgrel = 1
_commit = "decfe2406e5b640153d0b77d34fc2d5c486ea433"
archs = ["riscv64"]
build_style = "makefile"
make_build_args = ["-f", "skinkmax/Makefile"]
makedepends = ["alsa-lib-devel", "libpng-devel"]
# the game's data, Cave Story, freeware
depends = [f"cavestory-data={pkgver}-r{pkgrel}"]
pkgdesc = "Cave Story (NXEngine-evo), on Skink Max's framebuffer"
license = "GPL-3.0-or-later"
url = "https://github.com/nxengine/nxengine-evo"
source = f"{url}/archive/{_commit}.tar.gz"
sha256 = "c98453aed87ebe9f92098a2970728e11b65fbaca698857725c708664399d48c1"
# The Skink Max layer (patches/01-skinkmax.patch) in place of SDL 2,
# SDL_mixer and SDL_image: the game's 320x240 screen drawn in software and
# shown in the framebuffer's 320x240 mode, doubled by the hardware; the
# keyboard from the virtual terminal and pads from their event devices
# (opentyrian's code); its Organya music played on the Gravis Ultrasound
# (/dev/gus), its instruments the card's voices, or, without one, mixed in
# software with its sound effects, which go to ALSA at 48 kHz either way.
# Not Chimera's nxengine-evo, which is the SDL 2 build, for X: this one is
# cavestory, its data apart, in /usr/share/games/cavestory. Each player's
# settings and saves in ~/.local/share/nxengine, as upstream has them
tool_flags = {
    "CFLAGS": ["-O3", "-flto"],
    "CXXFLAGS": ["-O3", "-flto"],
    "LDFLAGS": ["-flto"],
}
# no tests
options = ["!check"]


def install(self):
    self.install_bin("build-skinkmax/cavestory")
    self.install_files("data", "usr/share/games", name="cavestory")
    self.install_file(
        "build-skinkmax/nxextract", "usr/lib/cavestory-data", mode=0o755
    )
    self.install_file(self.files_path / "README", "usr/share/cavestory-data")
    # upstream's menu entry and icon, as cavestory: nxengine-evo's own
    # package has them under upstream's name
    self.install_file(
        self.files_path / "cavestory.desktop", "usr/share/applications"
    )
    self.install_file(
        "platform/xdg/org.nxengine.nxengine_evo.png",
        "usr/share/icons/hicolor/256x256/apps",
        name="cavestory.png",
    )


@split("data")
def _(self):
    self.subdesc = "data, downloaded from its freeware release"
    self.license = "custom:none"
    # the trigger's; and nxextract, to take the data out of Doukutsu.exe
    self.depends = ["coreutils", "curl", "libarchive-progs"]
    # Cave Story 1.0, with Aeon Genesis's English translation, was
    # released as freeware, not clearly to redistribute, so the package
    # holds none of it: its trigger, run as the package's own README lands
    # in the directory it watches, downloads cavestoryen.zip from
    # cavestory.one, where cavestory.org has moved (NXEngine-evo's builds
    # use the same file), checks its SHA-256, takes the music and sounds
    # out of Doukutsu.exe with nxextract, and adds the data to
    # cavestory's. A failed download fails the install; "apk fix
    # cavestory-data" tries again. Removing the package can't remove the
    # files the trigger made
    self.triggers = ["/usr/share/cavestory-data"]

    return ["usr/lib/cavestory-data", "usr/share/cavestory-data"]
