pkgname = "cavestory"
pkgver = "2.6.5_git20261023"
pkgrel = 5
_commit = "decfe2406e5b640153d0b77d34fc2d5c486ea433"
archs = ["riscv64"]
build_style = "makefile"
make_build_args = ["-f", "skinkmax/Makefile"]
hostmakedepends = ["pkgconf"]
makedepends = [
    "libgus-devel",
    "libpng-devel",
    "libskinkmax-devel",
    "libskinkmax-sdl-devel",
    "linux-headers",
]
# the game's data, Cave Story, freeware
depends = ["cavestory-data", "libskinkmax>=1.1"]
pkgdesc = "Cave Story (NXEngine-evo), on Skink Max's framebuffer"
license = "GPL-3.0-or-later"
url = "https://github.com/nxengine/nxengine-evo"
source = f"{url}/archive/{_commit}.tar.gz"
sha256 = "c98453aed87ebe9f92098a2970728e11b65fbaca698857725c708664399d48c1"
# libskinkmax-sdl in place of SDL 2, with the game's own video, SDL_mixer
# and SDL_image (files/skinkmax/, on libskinkmax): the game's 320x240
# screen drawn in software and shown in the framebuffer's 320x240 mode,
# doubled by the hardware; the keyboard from the virtual terminal and pads
# from their event devices; its Organya music played on the Gravis
# Ultrasound (/dev/gus, through libgus), its instruments the card's
# voices, or, without one, mixed in software with its sound effects, which
# go to ALSA either way, at their own 22050 Hz if the card plays it.
# The data is cavestory-data's.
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


def post_extract(self):
    self.cp(self.files_path / "skinkmax", "skinkmax", recursive=True)


def install(self):
    self.install_bin("build-skinkmax/cavestory")
    self.install_files("data", "usr/share/games", name="cavestory")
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
