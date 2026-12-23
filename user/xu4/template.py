pkgname = "xu4"
pkgver = "1.4.3"
pkgrel = 6
_boron = "2.0.8"
_faun = "0.2.3"
archs = ["riscv64"]
build_style = "makefile"
make_build_args = ["-f", "skinkmax/Makefile"]
make_use_env = True
hostmakedepends = ["bash", "libvorbis-devel", "pkgconf", "zlib-ng-compat-devel"]
makedepends = [
    "jfaudiolib-devel",
    "libpng-devel",
    "libskinkmax-devel",
    "linux-headers",
    "zlib-ng-compat-devel",
]
depends = ["jfaudiolib>=0_git20261207-r7"]
pkgdesc = "Ultima IV: Quest of the Avatar engine (xu4) on Skink Max"
license = "GPL-3.0-or-later AND LGPL-3.0-only AND GPL-2.0-or-later"
url = "https://xu4.sourceforge.net"
source = [
    f"$(SOURCEFORGE_SITE)/xu4/1.4/xu4-{pkgver}.tar.gz",
    f"$(SOURCEFORGE_SITE)/urlan/Boron/boron-{_boron}.tar.gz",
    f"https://codeberg.org/WickedSmoke/faun/archive/v{_faun}.tar.gz",
    "http://markus.brenner.de/ultima/binary/u4-midi.zip",
    "!$(SOURCEFORGE_SITE)/xu4/Ultima%204%20VGA%20Upgrade/1.3/u4upgrad.zip",
]
source_paths = [".", "boron", "faun", "u4-midi", "."]
sha256 = [
    "25e72cd62f8710d1932d735c7801663a99fb4e4e695b16ad50d27ea7f455741b",
    "362fcb260380042db05c332c835640b9959241d153f7f15ae251f8f95d20cbc3",
    "cd8ce8501d48b35ecd31e2c78d840ec791bb07da027064a089ae3c54d955de10",
    "28fde1b6df8239371cf5f0e95263be8ff82f90aab058dadf80a7acdc180a7605",
    "400ac37311f3be74c1b2d7836561b2ead2b146f5162586865b0f4881225cca58",
]
# The Skink Max layer (files/, on libskinkmax) in place of GLV, OpenGL
# and Faun: the 320x200 picture drawn by the CPU onto the framebuffer,
# with the game browser and pause screen OpenGL drew (its MSDF text), the
# keyboard from the virtual terminal, pads from their event devices, the
# sound effects through ALSA and the music on the GUS or the OPL3, the
# Sound Options' Music Device (patch 03), by jfaudiolib, the shared
# library Duke Nukem 3D's also on. The music is the Apple II score in Markus
# Brenner's MIDI files, as xu4 1.0 played it; the module's Ogg and rFX
# effects are made WAV files at build time (skinkmax/sndconv.c, with
# Faun's rFX synthesiser). The game's own data isn't free: each player
# puts their copy, the folder or its zip (ultima4, ultima4.zip), in
# ~/.local/share/xu4
# upstream passes text as printf formats (death.cpp, codex.cpp ...)
hardening = ["!format"]
# no tests
options = ["!check"]

# the MIDI file of each of the module's tracks, by xu4 1.0's music.xml
_music = {
    "wanderer": 8,
    "townes": 9,
    "shrines": 4,
    "merchants": 5,
    "rule_britannia": 1,
    "fanfare": 7,
    "dungeons": 6,
    "combat": 3,
    "castles": 2,
}


def post_extract(self):
    self.cp(self.files_path / "skinkmax", "skinkmax", recursive=True)
    for f in [
        "gpu_skinkmax.cpp",
        "gpu_skinkmax.h",
        "screen_skinkmax.cpp",
        "sound_skinkmax.cpp",
    ]:
        self.cp(self.files_path / "src" / f, "src")
    # xu4 includes <boron/boron.h>
    inc = self.cwd / "boron/include"
    (inc / "boron").mkdir()
    for h in inc.glob("*.h"):
        self.cp(h, inc / "boron")


def pre_build(self):
    hcc = self.get_tool("CC", target="host")
    hcflags = self.get_cflags(target="host", shell=True)
    hldflags = self.get_ldflags(target="host", shell=True)
    # Boron for the build machine, to pack the modules
    self.cp("boron", ".host-boron", recursive=True)
    self.do(
        "bash",
        "./configure",
        "--no-execute",
        "--no-socket",
        "--static",
        "--thread",
        wrksrc=".host-boron",
    )
    self.do("make", "boron", wrksrc=".host-boron")
    # the effects converter
    self.do(
        "sh",
        "-c",
        f"{hcc} {hcflags} -Ifaun/support skinkmax/sndconv.c "
        "faun/support/sfx_gen.c faun/support/well512.c "
        f"{hldflags} -lvorbisfile -lvorbis -logg -lm -o .host-sndconv",
    )
    mus = self.cwd / "module/Ultima-IV/music/minstrel"
    mus.mkdir(parents=True, exist_ok=True)
    for name, n in _music.items():
        # the six parts' pans, spread over the middle, out to the sides:
        # three on each, as the Mockingboard's two chips play them
        mid = (self.cwd / f"u4-midi/U4song{n}.mid").read_bytes()
        for ch, pan in enumerate([104, 88, 72, 56, 40, 24]):
            old = bytes([0xB0 + ch, 10, pan])
            if mid.count(old) != 1:
                self.error(f"U4song{n}.mid: channel {ch}'s pan isn't there")
            mid = mid.replace(old, old[:2] + bytes([127 if pan > 64 else 0]))
        (mus / f"{name}.mid").write_bytes(mid)
    snd = self.cwd / "module/Ultima-IV/sound"
    for f in sorted(snd.iterdir()):
        if f.suffix in (".ogg", ".rfx"):
            self.do(
                "./.host-sndconv",
                f"module/Ultima-IV/sound/{f.name}",
                f"module/Ultima-IV/sound/{f.stem}.wav",
            )
            f.unlink()
    boron = "./.host-boron/boron"
    self.do(boron, "-s", "tools/pack-xu4.b", "module/Ultima-IV")
    self.do(boron, "-s", "tools/pack-xu4.b", "module/U4-Upgrade")
    self.do(
        boron,
        "-s",
        "tools/pack-xu4.b",
        "-f",
        "module/render",
        "-o",
        "render.pak",
    )


def install(self):
    self.install_bin("build-skinkmax/xu4")
    for f in ["Ultima-IV.mod", "U4-Upgrade.mod", "render.pak"]:
        self.install_file(f, "usr/share/xu4")
    self.install_file(self.sources_path / "u4upgrad.zip", "usr/share/xu4")
    self.install_file(self.files_path / "xu4.desktop", "usr/share/applications")
    self.install_file("icons/xu4.png", "usr/share/icons/hicolor/48x48/apps")
