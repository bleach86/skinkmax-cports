# Skink Max's kernel: the long-term 6.18 release with our drivers
# (files/drivers, each beside its kind in the tree) and patches, every
# driver built in; based on main/linux-lts
pkgname = "linux-skinkmax"
pkgver = "6.18.68"
pkgrel = 7
archs = ["riscv64"]
build_style = "linux_kernel"
configure_args = ["FLAVOR=skinkmax", f"RELEASE={pkgrel}"]
make_dir = "build"
make_install_env = {"ZSTD_CLEVEL": "9"}
hostmakedepends = ["base-kernel-devel"]
depends = ["base-kernel"]
provides = ["linux"]
pkgdesc = f"Linux kernel {pkgver[0 : pkgver.rfind('.')]}.x for Skink Max"
license = "GPL-2.0-only"
url = "https://kernel.org"
source = f"https://cdn.kernel.org/pub/linux/kernel/v{pkgver[0]}.x/linux-{pkgver}.tar.xz"
sha256 = "9d7f704852de64d324b3583de3c639762895dfb4a00ef788a7109ac6591e340b"
# no meaningful checking to be done
options = [
    "!check",
    "!debug",
    "!strip",
    "!scanrundeps",
    "!scanshlibs",
    "!lto",
    "textrels",
    "execstack",
    "foreignelf",  # vdso32
]

if self.current_target == "custom:generate-configs":
    hostmakedepends += ["llvm-clang-cross", "ncurses-devel"]

# Our drivers: the file, its directory in the tree, its Kconfig symbol
# (the sounds in the order they come up: what plays is ALSA's first card)
_drivers = [
    ("skinkmax_sd", "drivers/mmc/host", "MMC_SKINKMAX"),
    ("skinkmax_input", "drivers/input/misc", "INPUT_SKINKMAX"),
    ("skinkmax_sound", "sound/drivers", "SND_SKINKMAX"),
    ("skinkmax_sb", "sound/drivers", "SND_SKINKMAX_SB"),
    ("skinkmax_opl3", "sound/drivers", "SND_SKINKMAX_OPL3"),
    ("skinkmax_gus", "sound/drivers", "SND_SKINKMAX_GUS"),
    ("skinkmax_rng", "drivers/char/hw_random", "HW_RANDOM_SKINKMAX"),
    ("skinkmax_fb", "drivers/video/fbdev", "FB_SKINKMAX"),
    ("skinkmax_eth", "drivers/net/ethernet", "SKINKMAX_ETH"),
    ("skinkmax_share", "net/9p", "NET_9P_SKINKMAX"),
]


def post_patch(self):
    for drv, ddir, sym in _drivers:
        self.cp(self.files_path / "drivers" / f"{drv}.c", ddir)
        with open(self.files_path / "drivers" / f"Kconfig.{drv}") as kc:
            with open(self.cwd / ddir / "Kconfig", "a") as f:
                f.write(kc.read())
        # on a line of its own: a Makefile can end in a continued one
        with open(self.cwd / ddir / "Makefile", "a") as f:
            f.write(f"\nobj-$(CONFIG_{sym}) += {drv}.o\n")
    self.cp(self.files_path / "drivers/skinkmax_sound.h", "sound/drivers")
    self.cp(self.files_path / "dma.h", "arch/riscv/include/asm")


def post_install(self):
    # no modules to build against, so no headers tree (Chimera's kernels
    # put it in their -devel package)
    self.uninstall("usr/src")
    for b in (self.destdir / "usr/lib/modules").glob("*/build"):
        self.rm(b)


@split("dbg", self.build_dbg)
def _(self):
    self.options = [
        "!scanrundeps",
        "!strip",
        "!scanshlibs",
        "foreignelf",
        "execstack",
        "textrels",
    ]
    return ["usr/lib/debug", "usr/lib/modules/*/apk-dist/boot/System.map-*"]
