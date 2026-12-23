pkgname = "gusmidi"
pkgver = "1.0"
pkgrel = 0
build_style = "makefile"
make_use_env = True
makedepends = [
    "alsa-lib-devel",
    "libgus-devel",
    "linux-headers",
    "minizip-devel",
    "zlib-ng-compat-devel",
]
depends = ["timgm6mb-patches"]
pkgdesc = "General MIDI on Skink Max's GUS, as an ALSA sequencer port"
license = "GPL-2.0-only AND Zlib"
url = "https://github.com/bleach86/skinkmax-cports"
# zlib's, for its contrib/blast (Mark Adler): gusmidi-patches unpacks the
# UltraSound disks' imploded files with it
source = "https://zlib.net/fossils/zlib-1.3.1.tar.gz"
sha256 = "9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23"
# Skink Max's (files/): Linux 2.4's OSS GUS synth (gus_wave.c, gus_vol.c)
# and its sequencer's channels (sequencer.c), Hannu Savolainen's, with
# playmidi 2.4's patch loading (patchload.c, gmvoices.h) and MIDI
# emulation, Nathan Laredo's, in user space on libgus: the port, "GUS",
# plays TimGM6mb's patches, or a user's own in ~/ultrasnd; and
# gusmidi-patches, which puts Gravis's own there from its 4.11 install
# disks, as images or zipped
# The service's target is dinit-chimera's, on every system; cross builds
# can't install it in the sysroot to check it, as base-skinkmax has it
skip_dependencies = ["usr/lib/dinit.d/*"]
# no tests
options = ["!check"]


def post_extract(self):
    for f in [
        "Makefile",
        "gusmidi.h",
        "gusmidi.c",
        "gus_wave.c",
        "gus_vol.c",
        "gus_linearvol.h",
        "sequencer.c",
        "patchload.c",
        "gmvoices.h",
        "gusmidi-patches.c",
    ]:
        self.cp(self.files_path / f, f)


def install(self):
    self.install_bin("gusmidi")
    self.install_bin("gusmidi-patches")
    # zlib's, which blast is under
    self.install_license("LICENSE")
    self.install_service(self.files_path / "gusmidi", enable=True)
