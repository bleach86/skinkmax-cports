pkgname = "libskinkmax-sdl"
pkgver = "1.1"
pkgrel = 1
build_style = "makefile"
make_use_env = True
hostmakedepends = ["pkgconf"]
makedepends = ["libskinkmax-devel", "linux-headers"]
depends = ["libskinkmax>=1.2"]
pkgdesc = "SDL 2 and SDL 3 calls, but the video, for Skink Max's ports"
license = "GPL-2.0-or-later AND Zlib"
url = "https://github.com/bleach86/skinkmax-cports"
# Skink Max's own (files/): SDL's keys, mouse, joysticks, events, sound
# and the rest but the video, on libskinkmax, for the ports from SDL;
# each game keeps its own surfaces, window and renderer (its
# SDL_video.h). SDL's scancode names, Linux keymap and keycodes are
# SDL's own (Zlib).
# no tests
options = ["!check"]


def post_extract(self):
    for f in [
        "Makefile",
        "LICENSE.SDL",
        "core.h",
        "core.c",
        "tables.c",
        "sdl2.c",
        "sdl3.c",
    ]:
        self.cp(self.files_path / f, f)
    self.cp(self.files_path / "include", "include", recursive=True)


def install(self):
    for v in ["2", "3"]:
        lib = f"libskinkmax-sdl{v}.so"
        self.install_file(f"{lib}.0", "usr/lib", mode=0o755)
        self.install_link(f"usr/lib/{lib}", f"{lib}.0")
        self.install_file(
            self.files_path / f"skinkmax-sdl{v}.pc", "usr/lib/pkgconfig"
        )
    for h in sorted((self.cwd / "include").glob("*.h")):
        self.install_file(h, "usr/include/skinkmax-sdl2")
    inc3 = "usr/include/skinkmax-sdl3/SDL3"
    for h in ["SDL.h", "SDL_main.h"]:
        self.install_file(f"include/SDL3/{h}", inc3)
    self.install_file("include/SDL_scancode.h", inc3)
    self.install_license("LICENSE.SDL")


@split("devel")
def _(self):
    return self.default_devel()
