pkgname = "kew"
pkgver = "4.4.5"
pkgrel = 8
build_style = "makefile"
# kew's Makefile sets CFLAGS itself but only appends to DEFINES. NDEBUG:
# miniaudio's asserts cost a fifth of FLAC decoding; kew has none of its own
make_env = {"DEFINES": "-DNDEBUG"}
make_build_args = ["ARCH=riscv64", "PREFIX=/usr", "USE_DBUS=0"]
make_install_args = ["ARCH=riscv64", "PREFIX=/usr", "USE_DBUS=0"]
make_use_env = True
hostmakedepends = ["gettext", "libcap-progs", "pkgconf"]
makedepends = [
    "alsa-lib-devel",
    "faad2-devel",
    "fftw-devel",
    "glib-devel",
    "libchipplay-devel",
    "libogg-devel",
    "libvorbis-devel",
    "opus-devel",
    "opusfile-devel",
    "taglib-devel",
]
pkgdesc = "Terminal music player"
license = "GPL-2.0-or-later"
url = "https://kewplayer.com"
source = f"https://codeberg.org/ravachol/kew/archive/v{pkgver}.tar.gz"
sha256 = "41b3615ed2fcbf52800f108df8b99aa9d54279ae970c00f09e7d228d795f183e"
# the WebM decoder's buffers, 315 KB, are on its threads' stacks
tool_flags = {"LDFLAGS": ["-Wl,-z,stack-size=0x200000"]}
# the sound threads go ahead of the display (patches/thread-priority.patch)
file_modes = {
    "usr/bin/kew": ("root", "root", 0o755),
}
file_xattrs = {
    "usr/bin/kew": {
        "security.capability": "cap_sys_nice+ep",
    },
}
# no tests
options = ["!check"]


def post_extract(self):
    # Skink Max's own: music its GUS and OPL3 play, as a decoder
    # (patches/skinkmax-chips.patch hooks it in), and recorded by its SB16 for
    # the spectrum
    for f in ["chip.c", "chip.h", "chip_record.c", "chip_record.h"]:
        self.cp(self.files_path / f, "src/sound")
    # and the song's details, where its cover would be
    # (patches/no-cover.patch hooks it in)
    for f in ["song_details.c", "song_details.h", "song_props.cpp"]:
        self.cp(self.files_path / f, "src/ui")
